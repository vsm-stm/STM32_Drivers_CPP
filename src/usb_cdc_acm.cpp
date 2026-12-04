#include "usb_cdc_acm.hpp"

SysInitStatus USB_CDC_ACM::SetUp(Descriptor device, RxBuffer* buffers, uint8_t* sizes, size_t count,
	const Descriptor* strings, uint8_t string_count)
{
	if (_rx_buffers || !buffers || !sizes || !count)
		return SysInitStatus::InitError;

	static constexpr uint8_t configuration[] = {
		9, 2, 67, 0, 2, 1, 0, 0x80, 50,                   // Configuration
		9, 4, ControlInterface, 0, 1, 0x02, 0x02, 0, 0,    // ACM control
		5, 0x24, 0x00, 0x10, 0x01,                        // CDC header, version 1.10
		5, 0x24, 0x01, 0, DataInterface,                   // Call management
		4, 0x24, 0x02, 0x02,                               // Line coding and serial state
		5, 0x24, 0x06, ControlInterface, DataInterface,     // Union
		7, 5, 0x80 | NotificationEndpoint, 3, 16, 0, 16,    // Interrupt IN
		9, 4, DataInterface, 0, 2, 0x0A, 0, 0, 0,          // CDC data
		7, 5, DataEndpoint, 2, PacketSize, 0, 0,            // Bulk OUT
		7, 5, 0x80 | DataEndpoint, 2, PacketSize, 0, 0,     // Bulk IN
	};
	static_assert(sizeof(configuration) == configuration[2]);
	_rx_buffers = buffers;
	_rx_sizes = sizes;
	_rx_count = count;
	_rx_read = _rx_write = 0;
	for (size_t i = 0; i < count; ++i)
		sizes[i] = FreeRxSlot;
	const auto status = USB_Device::SetUp({device, {configuration, sizeof(configuration)}, strings, string_count});
	if (status != SysInitStatus::InitOK)
		_rx_buffers = nullptr;
	return status;
}

SysStatus USB_CDC_ACM::DeInit()
{
	const auto status = USB_Device::DeInit();
	if (status == SysStatus::OK) {
		_control_lines = 0;
		_pending = Pending::None;
		_tx_next = nullptr;
		_rx_buffers = nullptr;
	}
	return status;
}

USB_CDC_ACM::RxPacket USB_CDC_ACM::GetRxPacket() const
{
	if (!_rx_buffers)
		return {};
	const auto size = _rx_sizes[_rx_read];
	if (size == FreeRxSlot)
		return {};
	__DMB();
	return {_rx_buffers[_rx_read].data, size};
}

void USB_CDC_ACM::ClearDataReceivedFlag()
{
	if (!GetDataReceivedFlag())
		return;
	const size_t released = _rx_read;
	_rx_read = NextRxIndex(released);
	__DMB();
	_rx_sizes[released] = FreeRxSlot;
	if (released == _rx_write)
		ArmNextReceive();
}

void USB_CDC_ACM::ArmNextReceive()
{
	if (_rx_sizes[_rx_write] == FreeRxSlot)
		USB_Device::Receive(DataEndpoint, _rx_buffers[_rx_write].data, PacketSize);
}

SysStatus USB_CDC_ACM::Send(const uint8_t* data, size_t size)
{
	if (!data || !size)
		return SysStatus::Error;
	if (_tx_next)
		return SysStatus::Busy;
	_tx_next = data;
	_tx_remaining = size;
	_tx_zlp = size % PacketSize == 0;
	const auto status = SendNextPacket();
	if (status != SysStatus::OK)
		_tx_next = nullptr;
	return status;
}

SysStatus USB_CDC_ACM::SendNextPacket()
{
	const size_t size = _tx_remaining < PacketSize ? _tx_remaining : PacketSize;
	const auto status = USB_Device::Send(DataEndpoint, size ? _tx_next : nullptr, size);
	if (status == SysStatus::OK) {
		_tx_next += size;
		_tx_remaining -= size;
		if (!size)
			_tx_zlp = false;
	}
	return status;
}

USB_CDC_ACM::LineCoding USB_CDC_ACM::GetLineCoding() const
{
	const uint32_t baud = uint32_t{_line_coding[0]} | (uint32_t{_line_coding[1]} << 8)
		| (uint32_t{_line_coding[2]} << 16) | (uint32_t{_line_coding[3]} << 24);
	return {baud, _line_coding[4], _line_coding[5], _line_coding[6]};
}

SysStatus USB_CDC_ACM::SendSerialState(uint16_t state)
{
	if (state & ~0x7FU)
		return SysStatus::Error;
	if (IsSending(NotificationEndpoint))
		return SysStatus::Busy;
	_notification[8] = static_cast<uint8_t>(state);
	return USB_Device::Send(NotificationEndpoint, _notification, sizeof(_notification));
}

bool USB_CDC_ACM::OnClassRequest(const SetupRequest& request)
{
	_pending = Pending::None;
	const auto [type, code, value, index, length] = request;
	if (index != ControlInterface)
		return false;

	switch (code) {
	case 0x20: // SET_LINE_CODING
		if (type != 0x21 || value || length != sizeof(_next_coding))
			return false;
		_pending = Pending::LineCoding;
		return ControlReceive(_next_coding, length);
	case 0x21: // GET_LINE_CODING
		if (type != 0xA1 || value || length != sizeof(_line_coding))
			return false;
		ControlReply(_line_coding, sizeof(_line_coding), length);
		return true;
	case 0x22: // SET_CONTROL_LINE_STATE
		if (type != 0x21 || length || (value & ~3U))
			return false;
		_next_control_lines = static_cast<uint8_t>(value);
		_pending = Pending::ControlLines;
		ControlAck();
		return true;
	default:
		return false;
	}
}

bool USB_CDC_ACM::OnClassOut()
{
	const uint8_t bits = _next_coding[6];
	return _pending == Pending::LineCoding && _next_coding[4] <= 2 && _next_coding[5] <= 4
		&& ((bits >= 5 && bits <= 8) || bits == 16);
}

void USB_CDC_ACM::OnClassStatus()
{
	const auto pending = _pending;
	_pending = Pending::None;
	if (pending == Pending::LineCoding) {
		for (size_t byte = 0; byte < sizeof(_line_coding); ++byte)
			_line_coding[byte] = _next_coding[byte];
		OnLineCodingChanged(GetLineCoding());
	} else if (pending == Pending::ControlLines) {
		_control_lines = _next_control_lines;
		OnControlLineStateChanged(_next_control_lines);
	}
}

void USB_CDC_ACM::OnConfigured(bool configured)
{
	_control_lines = 0;
	_pending = Pending::None;
	_tx_next = nullptr;
	if (configured)
		ArmNextReceive();
	OnConnectionChanged(configured);
}

void USB_CDC_ACM::OnOutReady()
{
	ArmNextReceive();
}

void USB_CDC_ACM::OnSent(uint8_t ep)
{
	if (ep != DataEndpoint || !_tx_next)
		return;
	if (_tx_remaining || _tx_zlp) {
		if (SendNextPacket() != SysStatus::OK)
			OnTransferError(ep, true);
		return;
	}
	_tx_next = nullptr;
	OnSent();
}

void USB_CDC_ACM::OnReceived(uint8_t ep, uint8_t size)
{
	if (ep != DataEndpoint)
		return;
	__DMB();
	_rx_sizes[_rx_write] = size;
	_rx_write = NextRxIndex(_rx_write);
	ArmNextReceive();
}

void USB_CDC_ACM::OnTransferError(uint8_t ep, bool in)
{
	if (ep != DataEndpoint)
		return;
	if (in)
		_tx_next = nullptr;
	else
		ArmNextReceive();
	OnTransferError(in);
}


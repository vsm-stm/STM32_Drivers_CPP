#include "usb_device.hpp"

namespace {
constexpr uint8_t ControlPacketSize = 64;

uint16_t Read16(const uint8_t* bytes)
{
	return bytes[0] | (uint16_t{bytes[1]} << 8);
}
}

bool USB_Device::ReadConfiguration()
{
	const auto [device, device_size] = _descriptors.device;
	const auto [config, size] = _descriptors.configuration;
	if (!device || device_size != 18 || device[0] != 18 || device[1] != 1
	 || device[7] != ControlPacketSize || device[17] != 1
	 || !config || size < 9 || config[0] != 9 || config[1] != 2
	 || Read16(config + 2) != size || !config[4] || !config[5] || (config[7] & 0xBF) != 0x80)
		return false;

	_interfaces = 0;
	uint8_t remaining = 0;
	for (uint16_t pos = 9; pos < size;) {
		const auto* descriptor = config + pos;
		const uint8_t length = descriptor[0];
		if (length < 2 || length > size - pos)
			return false;
		switch (descriptor[1]) {
		case 4: // Interface
			if (length < 9 || remaining || _interfaces == config[4]
			 || descriptor[2] != _interfaces || descriptor[3] != 0)
				return false;
			++_interfaces;
			remaining = descriptor[4];
			break;
		case 5: { // Endpoint
			if (length < 7 || !remaining || (descriptor[2] & 0x70))
				return false;
			const uint8_t ep = descriptor[2] & 0x0F;
			const uint8_t type = descriptor[3] & 3;
			const uint16_t packet_size = Read16(descriptor + 4);
			if (!ep || ep >= EndpointCount || (type != 2 && type != 3)
			 || !packet_size || packet_size > 64
			 || (type == 2 && packet_size != 8 && packet_size != 16
			                 && packet_size != 32 && packet_size != 64))
				return false;
			auto& endpoint = _endpoints[ep];
			const bool in = descriptor[2] & 0x80;
			auto& maximum = in ? endpoint.tx_size : endpoint.rx_size;
			if (maximum)
				return false;
			maximum = static_cast<uint8_t>(packet_size);
			(in ? endpoint.tx_type : endpoint.rx_type) = type;
			--remaining;
			break;
		}
		}
		pos += length;
	}
	return !remaining && _interfaces == config[4] && FitsEndpoints();
}

SysInitStatus USB_Device::SetUp(const Descriptors& descriptors)
{
	if (_owner)
		return SysInitStatus::InitError;

	for (auto& endpoint : _endpoints)
		endpoint = {};
	_descriptors = descriptors;
	if (!ReadConfiguration() || !HardwareInit())
		return SysInitStatus::InitError;

	const auto irq = IrqNumber();
	const bool was_enabled = NVIC_GetEnableIRQ(irq);
	NVIC_DisableIRQ(irq);
	const auto status = IRQ_Registry::Register(irq, this);
	if (status != SysInitStatus::InitOK) {
		HardwareStop();
		if (was_enabled)
			NVIC_EnableIRQ(irq);
		return status;
	}
	_owner = this;
	BusReset();
	NVIC_EnableIRQ(irq);
	HardwareConnect(true);
	return SysInitStatus::InitOK;
}

SysStatus USB_Device::DeInit()
{
	if (_owner != this)
		return SysStatus::NotInit;

	const auto irq = IrqNumber();
	const bool was_enabled = NVIC_GetEnableIRQ(irq);
	NVIC_DisableIRQ(irq);
	HardwareStop();
	IRQ_Registry::Unregister(irq, this);
	_owner = nullptr;
	_configured = false;
	if (was_enabled && IRQ_Registry::HasHandlers(irq))
		NVIC_EnableIRQ(irq);
	return SysStatus::OK;
}

SysStatus USB_Device::Send(uint8_t ep, const uint8_t* data, size_t size)
{
	if (!_configured)
		return SysStatus::NotInit;
	if (!ep || ep >= EndpointCount || !_endpoints[ep].tx_size
	 || size > _endpoints[ep].tx_size || (size && !data))
		return SysStatus::Error;
	auto& endpoint = _endpoints[ep];
	if (endpoint.tx_busy || endpoint.tx_halt || _suspended)
		return SysStatus::Busy;
#if defined(USB_OTG_FS)
	if (_reset_pending || (_control == Control::StatusIn && _action != ControlAction::None
	                     && _action != ControlAction::ClassRequest))
		return SysStatus::Busy;
#endif
	endpoint.tx_busy = true;
	if (!StartIn(ep, data, static_cast<uint8_t>(size))) {
		endpoint.tx_busy = false;
		return SysStatus::Busy;
	}
	return SysStatus::OK;
}

SysStatus USB_Device::Receive(uint8_t ep, uint8_t* data, size_t capacity)
{
	if (!_configured)
		return SysStatus::NotInit;
	if (!ep || ep >= EndpointCount || !data || !_endpoints[ep].rx_size
	 || capacity < _endpoints[ep].rx_size)
		return SysStatus::Error;
	auto& endpoint = _endpoints[ep];
	if (endpoint.rx || endpoint.rx_halt || _suspended)
		return SysStatus::Busy;
#if defined(USB_OTG_FS)
	if (_reset_pending || (_control == Control::StatusIn && _action != ControlAction::None
	                     && _action != ControlAction::ClassRequest))
		return SysStatus::Busy;
#endif
	endpoint.rx = data;
	ArmOut(ep);
	return SysStatus::OK;
}

void USB_Device::BusReset()
{
	const bool notify = _configured;
	_configured = false;
	_suspended = false;
	for (auto& endpoint : _endpoints) {
		endpoint.rx = nullptr;
		endpoint.tx_busy = endpoint.tx_halt = endpoint.rx_halt = false;
	}
	_address = 0;
	_control = Control::Setup;
	_action = ControlAction::None;
	ResetHardwareEndpoints();
	SetAddress(0);
	OpenControl();
	if (notify)
		OnConfigured(false);
}

void USB_Device::SetConfiguration(bool enabled)
{
	for (uint8_t ep = 1; ep < EndpointCount; ++ep) {
		auto& endpoint = _endpoints[ep];
		endpoint.rx = nullptr;
		endpoint.tx_busy = endpoint.tx_halt = endpoint.rx_halt = false;
	}
	ConfigureHardwareEndpoints(enabled);
	_configured = enabled;
	OnConfigured(enabled);
}

void USB_Device::SetSuspended(bool suspended)
{
	_suspended = suspended;
	if (!suspended && _configured)
		OnOutReady();
}

void USB_Device::ControlReply(const uint8_t* data, uint16_t size, uint16_t requested)
{
	_control = Control::DataIn;
	_control_data = data;
	_control_left = size < requested ? size : requested;
	_control_zlp = size < requested && (size % ControlPacketSize) == 0;
	if (requested)
		NextControlPacket();
	else
		ControlStatus(ControlAction::None, 0);
}

bool USB_Device::ControlReceive(uint8_t* data, uint16_t size)
{
	if (!data || !size || size > ControlPacketSize)
		return false;
	// Both backends arm EP0 OUT before dispatching SETUP.
	_endpoints[0].rx = data;
	_control_left = size;
	_control = Control::DataOut;
	return true;
}

void USB_Device::ControlAck()
{
	ControlStatus(ControlAction::ClassRequest, 0);
}

void USB_Device::NextControlPacket()
{
	if (_control_left || _control_zlp) {
		const uint8_t length = _control_left < ControlPacketSize ? _control_left : ControlPacketSize;
		if (!StartIn(0, _control_data, length)) {
			_control = Control::Setup;
			return StallControl();
		}
		_control_data += length;
		_control_left -= length;
		if (!length)
			_control_zlp = false;
	} else {
		_control = Control::StatusOut;
		ArmOut(0);
	}
}

void USB_Device::ControlStatus(ControlAction action, uint8_t argument)
{
	_control = Control::StatusIn;
	_action = action;
	_action_arg = argument;
#if defined(USB_OTG_FS)
	// OTG FS latches the new address for the status transaction in hardware.
	if (action == ControlAction::Address)
		SetAddress(argument);
	// A configuration or endpoint status change may return DMA buffers to the
	// application. Only acknowledge it after the ongoing FIFO copies finish.
	if (action != ControlAction::None && action != ControlAction::ClassRequest
	 && (_dma_tx_ep || _dma_rx_ep)) {
		_status_deferred = true;
		return;
	}
#endif
	if (!StartIn(0, nullptr, 0)) {
		_action = ControlAction::None;
		_control = Control::Setup;
		StallControl();
	}
}

void USB_Device::SetupPacket(const uint8_t* packet)
{
	_control = Control::Setup;
	_action = ControlAction::None;
	_endpoints[0].rx = nullptr;
#if defined(USB_OTG_FS)
	_status_deferred = false;
#endif
	const uint8_t type = packet[0], request = packet[1];
	const uint16_t value = Read16(packet + 2), index = Read16(packet + 4);
	const uint16_t length = Read16(packet + 6);
	if (const uint8_t request_type = type & 0x60) {
		if (request_type != 0x20 || !_configured || !OnClassRequest({type, request, value, index, length}))
			StallControl();
		return;
	}
	const auto* config = _descriptors.configuration.data;
	const bool endpoint_request = (type == 0x82 || type == 0x02) && !(index & 0xFF70);
	const uint8_t ep = index & 0x0F;
	const bool in = index & 0x80;
	const bool valid_ep = endpoint_request && ep < EndpointCount
		&& (ep == 0 || (_configured && (in ? _endpoints[ep].tx_size : _endpoints[ep].rx_size)));

	switch (request) {
	case 0: // GET_STATUS
		if (!value && length == 2) {
			_reply[0] = 0;
			_reply[1] = 0;
			if (type == 0x80 && !index)
				_reply[0] = (config[7] >> 6) & 1;
			else if (type == 0x82 && valid_ep) {
				if (ep)
					_reply[0] = in ? _endpoints[ep].tx_halt : _endpoints[ep].rx_halt;
			} else if (!(type == 0x81 && _configured && index < _interfaces))
				break;
			return ControlReply(_reply, 2, length);
		}
		break;
	case 1: // CLEAR_FEATURE(ENDPOINT_HALT)
	case 3: // SET_FEATURE(ENDPOINT_HALT)
		if (type == 0x02 && valid_ep && ep && !value && !length)
			return ControlStatus(request == 3 ? ControlAction::Halt : ControlAction::ClearHalt, index);
		break;
	case 5: // SET_ADDRESS
		if (!type && !_configured && !index && !length && value <= 127)
			return ControlStatus(ControlAction::Address, value);
		break;
	case 6: { // GET_DESCRIPTOR
		if (type != 0x80)
			break;
		Descriptor descriptor;
		const uint8_t number = value & 0xFF;
		switch (value >> 8) {
		case 1: if (!number && !index) descriptor = _descriptors.device; break;
		case 2: if (!number && !index) descriptor = _descriptors.configuration; break;
		case 3:
			if (_descriptors.strings && number < _descriptors.string_count) {
				const auto languages = _descriptors.strings[0];
				bool supported = number == 0 && index == 0;
				if (number && languages.data && languages.size >= 4
				 && languages.data[0] == languages.size && languages.data[1] == 3) {
					for (uint16_t pos = 2; pos + 1 < languages.size; pos += 2)
						if (Read16(languages.data + pos) == index)
							supported = true;
				}
				if (supported) {
					descriptor = _descriptors.strings[number];
					if (!descriptor.data || descriptor.size < 2 || (descriptor.size & 1)
					 || descriptor.data[0] != descriptor.size || descriptor.data[1] != 3)
						descriptor = {};
				}
			}
			break;
		}
		if (descriptor.data)
			return ControlReply(descriptor.data, descriptor.size, length);
		break;
	}
	case 8: // GET_CONFIGURATION
		if (type == 0x80 && _address && !value && !index && length == 1) {
			_reply[0] = _configured ? config[5] : 0;
			return ControlReply(_reply, 1, length);
		}
		break;
	case 9: // SET_CONFIGURATION
		if (!type && _address && !index && !length && (value == 0 || value == config[5]))
			return ControlStatus(ControlAction::Configuration, value);
		break;
	case 10: // GET_INTERFACE
		if (type == 0x81 && _configured && index < _interfaces && !value && length == 1) {
			_reply[0] = 0;
			return ControlReply(_reply, 1, length);
		}
		break;
	}
	StallControl();
}

void USB_Device::InComplete(uint8_t ep)
{
	if (ep) {
		if (_endpoints[ep].tx_busy) {
			_endpoints[ep].tx_busy = false;
			OnSent(ep);
		}
		return;
	}
	if (_control == Control::DataIn) {
		NextControlPacket();
		return;
	}
	if (_control != Control::StatusIn)
		return;

	_control = Control::Setup;
	switch (_action) {
	case ControlAction::Address:
		_address = _action_arg;
#if !defined(USB_OTG_FS)
		SetAddress(_address);
#endif
		break;
	case ControlAction::Configuration:
		SetConfiguration(_action_arg != 0);
		break;
	case ControlAction::Halt:
	case ControlAction::ClearHalt: {
		const bool in = _action_arg & 0x80;
		const uint8_t endpoint = _action_arg & 0x0F;
		auto& state = _endpoints[endpoint];
		const bool halt = _action == ControlAction::Halt;
		(in ? state.tx_halt : state.rx_halt) = halt;
		HaltEndpoint(endpoint, in, halt);
		if (halt && (in ? state.tx_busy : state.rx != nullptr))
			TransferError(endpoint, in);
		OnOutReady();
		break;
	}
	case ControlAction::ClassRequest:
		OnClassStatus();
		break;
	case ControlAction::None:
		break;
	}
	_action = ControlAction::None;
	ArmOut(0);
}

void USB_Device::OutComplete(uint8_t ep, uint8_t length)
{
	if (ep) {
		if (_endpoints[ep].rx) {
			_endpoints[ep].rx = nullptr;
			OnReceived(ep, length);
		}
	} else if (_control == Control::DataOut) {
		_endpoints[0].rx = nullptr;
		_control = Control::Setup;
		if (length == _control_left && OnClassOut())
			ControlAck();
		else
			StallControl();
	} else {
		if (_control != Control::StatusOut || length)
			StallControl();
		_control = Control::Setup;
		ArmOut(0);
	}
}

void USB_Device::TransferError(uint8_t ep, bool in)
{
	auto& endpoint = _endpoints[ep];
	if (in)
		endpoint.tx_busy = false;
	else
		endpoint.rx = nullptr;
	OnTransferError(ep, in);
}

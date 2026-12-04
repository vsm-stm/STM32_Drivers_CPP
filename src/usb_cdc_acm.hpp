#pragma once

#include "usb_device.hpp"

/// One full-speed CDC ACM function. USB_Device supplies the transport.
class USB_CDC_ACM : private USB_Device
{
public:
	using USB_Device::USB_Device;
	using USB_Device::Descriptor;
	using USB_Device::IsConfigured;
#if defined(USB_DRD_FS)
	using USB_Device::Process;
#endif

	static constexpr size_t PacketSize = 64;

#if defined(STM32F7)
	struct alignas(32) RxBuffer {
#else
	struct alignas(4) RxBuffer {
#endif
		uint8_t data[PacketSize];
	};

	struct RxPacket {
		const uint8_t* data = nullptr;
		uint8_t size = 0;
	};

	struct LineCoding {
		uint32_t baud;
		uint8_t stop_bits; // CDC encoding: 0 = 1, 1 = 1.5, 2 = 2.
		uint8_t parity;    // 0 = none, 1 = odd, 2 = even, 3 = mark, 4 = space.
		uint8_t data_bits;
	};

	/// Pass the device descriptor and storage for count packets and their sizes.
	/// Keep this storage alive until DeInit(). Receive starts on configuration.
	SysInitStatus SetUp(Descriptor device, RxBuffer* buffers, uint8_t* sizes, size_t count,
		const Descriptor* strings = nullptr, uint8_t string_count = 0);
	SysStatus DeInit();

	/// Send a caller-owned buffer. Keep it until OnSent(), transfer error,
	/// deconfiguration, or DeInit(). Serialize calls from main with USB/DMA IRQs.
	SysStatus Send(const uint8_t* data, size_t size);

	/// True while the oldest slot holds a packet, including a zero-length packet.
	bool GetDataReceivedFlag() const {
		return _rx_buffers && _rx_sizes[_rx_read] != FreeRxSlot;
	}
	/// Peek the oldest packet. The buffer remains valid until cleared or DeInit.
	RxPacket GetRxPacket() const;
	/// Release the oldest packet and resume a full ring. Serialize with USB/DMA IRQs.
	void ClearDataReceivedFlag();

	/// Read from a callback or serialize with USB IRQ when reading from main.
	LineCoding GetLineCoding() const;
	/// Bit 0 is DTR and bit 1 is RTS.
	uint8_t GetControlLineState() const { return _control_lines; }
	/// Publish the CDC SERIAL_STATE bitmap on the notification endpoint.
	SysStatus SendSerialState(uint16_t state);

protected:
	/// Callbacks execute in the USB/DMA IRQ or G0 Process().
	virtual void OnConnectionChanged(bool) {}
	virtual void OnLineCodingChanged(const LineCoding&) {}
	virtual void OnControlLineStateChanged(uint8_t) {}
	virtual void OnSent() {}
	virtual void OnTransferError(bool) {}

private:
	static constexpr uint8_t ControlInterface = 0;
	static constexpr uint8_t DataInterface = 1;
	static constexpr uint8_t DataEndpoint = 1;
	static constexpr uint8_t NotificationEndpoint = 2;
	static constexpr uint8_t FreeRxSlot = 0xFF;
	enum class Pending : uint8_t { None, LineCoding, ControlLines };

	uint8_t _line_coding[7]{0x00, 0xC2, 0x01, 0x00, 0, 0, 8}; // 115200, 8N1
	uint8_t _next_coding[7]{};
	uint8_t _next_control_lines = 0;
	volatile uint8_t _control_lines = 0;
	Pending _pending = Pending::None;
	uint8_t _notification[10]{0xA1, 0x20, 0, 0, ControlInterface, 0, 2, 0, 0, 0};
	const uint8_t* _tx_next = nullptr;
	size_t _tx_remaining = 0;
	bool _tx_zlp = false;
	RxBuffer* _rx_buffers = nullptr;
	volatile uint8_t* _rx_sizes = nullptr;
	size_t _rx_count = 0;
	size_t _rx_read = 0;
	size_t _rx_write = 0;

	SysStatus SendNextPacket();
	void ArmNextReceive();
	size_t NextRxIndex(size_t index) const { return ++index == _rx_count ? 0 : index; }
	bool OnClassRequest(const SetupRequest& request) final;
	bool OnClassOut() final;
	void OnClassStatus() final;
	void OnConfigured(bool configured) final;
	void OnOutReady() final;
	void OnSent(uint8_t ep) final;
	void OnReceived(uint8_t ep, uint8_t size) final;
	void OnTransferError(uint8_t ep, bool in) final;
};

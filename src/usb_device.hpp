#pragma once

#include "irq_registry.hpp"

#if defined(USB_OTG_FS)
#include "dma.hpp"
#elif !defined(USB) && !defined(USB_DRD_FS)
#error "USB Device FS is unavailable on the selected STM32"
#endif

/// USB Full Speed device transport. Descriptors and data buffers belong to the application.
class USB_Device : private IIRQHandler
{
public:
	struct Descriptor {
		const uint8_t* data = nullptr;
		uint16_t size = 0;
	};

	struct Descriptors {
		Descriptor device;
		Descriptor configuration;
		const Descriptor* strings = nullptr; // Entry 0 is the language ID descriptor.
		uint8_t string_count = 0;
	};

#if defined(USB_OTG_FS)
	/// Pass DMA2 stream base addresses to enable DMA for data endpoints on OTG FS.
	/// Zero selects FIFO access by the CPU for that direction.
	constexpr explicit USB_Device(uintptr_t dma_tx = 0, uintptr_t dma_rx = 0,
		System::CachePolicy cache = System::CachePolicy::Cacheable)
		: _dma_tx(dma_tx), _dma_rx(dma_rx), _cache(cache) {}
#else
	constexpr USB_Device() = default;
#endif
	USB_Device(const USB_Device&) = delete;
	USB_Device& operator=(const USB_Device&) = delete;

	/// The application supplies a running, accurate USB clock before SetUp().
	/// Keep descriptors alive until DeInit(). Repeated setup requires DeInit().
	SysInitStatus SetUp(const Descriptors& descriptors);
	SysStatus DeInit();

#if defined(USB_DRD_FS)
	/// Call every main-loop iteration to finish OUT/SETUP received by the IRQ.
	void Process();
#endif

	bool IsConfigured() const { return _configured; }

	/// Exchange one packet, up to wMaxPacketSize, with a configured endpoint.
	/// Pass the endpoint number without its direction bit. An empty IN packet
	/// may use a null buffer. OUT requires space for wMaxPacketSize bytes.
	/// Keep the buffer until the completion callback, bus reset or DeInit.
	/// Serialize calls from main with this instance's USB and DMA IRQs.
	SysStatus Send(uint8_t endpoint, const uint8_t* buffer, size_t size);
	SysStatus Receive(uint8_t endpoint, uint8_t* buffer, size_t capacity);

protected:
	/// Notifications run in IRQ context or in Process() on G0. Call SetUp/DeInit
	/// from the main loop outside these notifications. A bus reset cancels packets.
	virtual void OnConfigured(bool) {}
	virtual void OnSent(uint8_t) {}
	virtual void OnReceived(uint8_t, uint8_t) {}
	virtual void OnTransferError(uint8_t, bool) {}
	/// OUT can be armed again after resume or completion of an endpoint halt request.
	virtual void OnOutReady() {}

	struct SetupRequest {
		uint8_t type;
		uint8_t request;
		uint16_t value;
		uint16_t index;
		uint16_t length;
	};

	/// Handle class requests on EP0. False returns STALL to the host.
	/// A successful handler must start the reply, OUT packet or status stage.
	virtual bool OnClassRequest(const SetupRequest&) { return false; }
	/// Runs after an exact-length class OUT packet. False stalls its status stage.
	virtual bool OnClassOut() { return false; }
	/// Runs after the host acknowledges the class request's IN status packet.
	virtual void OnClassStatus() {}

	/// Keep the IN data valid through the end of the control transfer.
	void ControlReply(const uint8_t* data, uint16_t size, uint16_t requested);
	/// Arm one 1..64-byte control OUT packet. Keep the buffer until completion.
	bool ControlReceive(uint8_t* data, uint16_t size);
	void ControlAck();
	bool IsSending(uint8_t ep) const { return _endpoints[ep].tx_busy; }

private:
#if defined(USB_OTG_FS_MAX_IN_ENDPOINTS)
	static constexpr uint8_t EndpointCount = USB_OTG_FS_MAX_IN_ENDPOINTS;
#elif defined(USB_OTG_FS)
	static constexpr uint8_t EndpointCount = 6;
#else
	static constexpr uint8_t EndpointCount = 8;
#endif
	struct Endpoint {
		uint8_t* rx = nullptr;
		uint8_t tx_size = 0;
		uint8_t rx_size = 0;
		uint8_t tx_type = 0;
		uint8_t rx_type = 0;
		bool tx_busy = false;
		bool tx_halt = false;
		bool rx_halt = false;
	};
	enum class Control : uint8_t { Setup, DataIn, DataOut, StatusIn, StatusOut };
	enum class ControlAction : uint8_t { None, Address, Configuration, Halt, ClearHalt, ClassRequest };

	inline static USB_Device* _owner = nullptr;
	Descriptors _descriptors{};
	Endpoint _endpoints[EndpointCount]{};
	volatile bool _configured = false;
	bool _suspended = false;
	uint8_t _address = 0;
	uint8_t _interfaces = 0;
	Control _control = Control::Setup;
	ControlAction _action = ControlAction::None;
	uint8_t _action_arg = 0;
	uint8_t _reply[2]{};
	const uint8_t* _control_data = nullptr;
	uint16_t _control_left = 0;
	bool _control_zlp = false;

	bool ReadConfiguration();
	void BusReset();
	void SetConfiguration(bool enabled);
	void SetSuspended(bool suspended);
	void SetupPacket(const uint8_t* packet);
	uint8_t* ControlOutBuffer(uint16_t size) const {
		return _control == Control::DataOut && size == _control_left ? _endpoints[0].rx : nullptr;
	}
	void NextControlPacket();
	void ControlStatus(ControlAction action, uint8_t argument);
	void InComplete(uint8_t ep);
	void OutComplete(uint8_t ep, uint8_t size);
	void TransferError(uint8_t ep, bool in);

	static IRQn_Type IrqNumber();
	void HandleIRQ() override;
	bool HardwareInit();
	void HardwareConnect(bool connect);
	void HardwareStop();
	bool FitsEndpoints() const;
	void ResetHardwareEndpoints();
	void ConfigureHardwareEndpoints(bool enabled);
	void OpenControl();
	void SetAddress(uint8_t address);
	void StallControl();
	void HaltEndpoint(uint8_t endpoint, bool in, bool halt);
	void ArmOut(uint8_t ep);
	bool StartIn(uint8_t ep, const uint8_t* data, uint8_t length);

#if defined(USB_OTG_FS)
	class DmaIRQ : public IIRQHandler {
	public:
		constexpr DmaIRQ(USB_Device& device, bool in) : _device(device), _in(in) {}
		void HandleIRQ() override { _device.HandleDmaIRQ(_in); }
	private:
		USB_Device& _device;
		bool _in;
	};
	DMA_Sx _dma_tx, _dma_rx;
	const System::CachePolicy _cache;
	DmaIRQ _tx_irq{*this, true}, _rx_irq{*this, false};
	uint8_t _dma_tx_ep = 0, _dma_rx_ep = 0;
	uint8_t _rx_length[EndpointCount]{};
	uint8_t _setup_packet[8]{};
	bool _tx_ack = false, _reset_pending = false, _fault = false, _status_deferred = false;
	bool SetUpDma(DMA_Sx& dma, DmaIRQ& handler, bool in);
	void ReleaseDma(DMA_Sx& dma, DmaIRQ& handler);
	void HandleDmaIRQ(bool in);
	void ReceiveFifo();
	void HandleBusReset();
	void FailOtgTransfer(uint8_t ep, bool in);
#else
	uint16_t _tx_pma[EndpointCount]{}, _rx_pma[EndpointCount]{};
	void HandlePmaEndpoint(uint8_t ep, uint32_t events);
#if defined(USB_DRD_FS)
	static constexpr uint8_t NoPendingPmaRx = EndpointCount;
	volatile uint8_t _pma_rx_ep = NoPendingPmaRx;
	volatile uint32_t _pma_rx_start = 0;
#endif
#endif
};

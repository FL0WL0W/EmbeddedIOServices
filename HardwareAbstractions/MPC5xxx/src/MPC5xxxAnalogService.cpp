#include "MPC5xxxAnalogService.h"
#include "MPC5xxxSystemClockService.h"
#include <cstdint>

namespace
{
	constexpr uint32_t EndOfQueue = 0x80000000UL;
	constexpr uint32_t MessageTagShift = 20U;
	constexpr uint32_t LongSampleTimeShift = 18U;
	constexpr uint32_t ChannelNumberShift = 8U;
	constexpr uint32_t ADCControlRegisterAddress = 0x01U;
	constexpr uint32_t SixtyFourSampleCycles = 0x02U;

	constexpr uint16_t ADCEnable = 0x8000U;
	constexpr uint16_t ADCExternalMultiplexerEnable = 0x0800U;
	constexpr uint32_t TargetADCClockHz = 4000000U;
	constexpr uint16_t MaximumADCClockPrescaler = 0x001FU;

	constexpr uint16_t InvalidateFifo = 0x0200U;
	constexpr uint16_t SingleScanSoftwareTrigger = 0x0010U;
	constexpr uint16_t ContinuousSoftwareTrigger = 0x0090U;
	constexpr uint16_t CommandAndResultDMA = 0x0303U; // CFFE, CFFS, RFDE, RFDS
	constexpr uint16_t StartSingleScan = 0x0400U;

	constexpr uint32_t EndOfQueueFlag = 0x10000000UL;
	constexpr uint32_t ResultFifoNotEmpty = 0x00020000UL;
	// RFDF is write-one-to-clear when RFDS selects interrupt/software drain.
	// Popping the last RFIFO entry decrements RFCTR but does not clear RFDF.
	constexpr uint32_t ClearableFifoFlags = 0xF80A0000UL;

	constexpr float Maximum12BitResult = 4095.0F;
	constexpr uint16_t UncalibratedResultMask = 0x3FFCU;
	constexpr uint8_t UncalibratedResultShift = 2U;

	uint16_t ADCClockPrescaler()
	{
		if (!MPC5xxx::MPC5xxxSystemClockService::HasInstance()
			|| !MPC5xxx::MPC5xxxSystemClockService::Ready())
		{
			return MaximumADCClockPrescaler;
		}

		const uint32_t peripheralClockHz =
			MPC5xxx::MPC5xxxSystemClockService::PeripheralClockHz();
		if (peripheralClockHz == 0U)
			return MaximumADCClockPrescaler;

		// ADC clock = peripheral clock / (2 * (CLK_PS + 1)). Round up
		// so the selected ADC clock does not exceed the 4 MHz target.
		const uint32_t twiceTargetClockHz = 2U * TargetADCClockHz;
		uint32_t divider =
			(peripheralClockHz + twiceTargetClockHz - 1U)
			/ twiceTargetClockHz;
		if (divider == 0U)
			divider = 1U;
		if (divider > static_cast<uint32_t>(MaximumADCClockPrescaler) + 1U)
			divider = static_cast<uint32_t>(MaximumADCClockPrescaler) + 1U;

		return static_cast<uint16_t>(divider - 1U);
	}

	// Each request transfers one command or one result. Rewind the memory
	// side at the end of each scan without disabling requests or raising IRQs.
	void ConfigureRing(volatile EDMA_tag::tcd_t& tcd, uintptr_t source,
		uintptr_t destination, uint16_t count, bool commands)
	{
		const int16_t sourceStep = commands ? 4 : 0;
		const int16_t destinationStep = commands ? 0 : 2;
		tcd.SADDR = static_cast<uint32_t>(source);
		tcd.DADDR = static_cast<uint32_t>(destination);
		tcd.SMOD = 0;
		tcd.DMOD = 0;
		tcd.SSIZE = commands ? 2U : 1U;
		tcd.DSIZE = commands ? 2U : 1U;
		tcd.NBYTES = commands ? 4U : 2U;
		tcd.SOFF = sourceStep;
		tcd.DOFF = destinationStep;
		tcd.SLAST = -sourceStep * count;
		tcd.DLAST_SGA = -destinationStep * count;
		tcd.CITERE_LINK = 0;
		tcd.CITER = count;
		tcd.BITERE_LINK = 0;
		tcd.BITER = count;
		tcd.BWC = 0;
		tcd.MAJORLINKCH = 0;
		tcd.MAJORE_LINK = 0;
		tcd.E_SG = 0;
		tcd.D_REQ = 0;
		tcd.INT_HALF = 0;
		tcd.INT_MAJ = 0;
		tcd.START = 0;
	}

}

namespace MPC5xxx
{
	MPC5xxxAnalogService::MPC5xxxAnalogService(volatile EQADC_tag& module,
		float referenceVoltage)
		: _module(module),
		  _referenceVoltage(referenceVoltage > 0.0F ? referenceVoltage : 5.0F)
	{
	}

	MPC5xxxAnalogService::~MPC5xxxAnalogService()
	{
		if (_direct.count) StopScan(DirectFifo);
		if (_mux.count) StopScan(MuxFifo);
	}

	volatile EDMA_tag& MPC5xxxAnalogService::DMAController() const
	{
#if defined(MPC5566)
		return EDMA;
#elif defined(MPC5674F)
		return &_module == &EQADC_B ? EDMA_B : EDMA_A;
#endif
	}

	bool MPC5xxxAnalogService::StopScan(uint8_t fifo)
	{
		volatile EDMA_tag& dma = DMAController();
		const uint8_t tx = 2U * fifo;
		const uint8_t rx = tx + 1U;
		_module.CFCR[fifo].R = 0;
		const uint32_t busy = 3U << (30U - 2U * fifo);
		uint32_t remaining = WaitLimit;
		while (_module.CFSR.R & busy)
			if (!--remaining) return false;

		// MPC5566 RM 19.5.4: IDLE only stops command transfers. Leave the
		// original result DMA running until the ADC has retired its commands.
		const Scan& scan = fifo == DirectFifo ? _direct : _mux;
		if (scan.count)
		{
			// Queue one conversion on the same ADC into a separate result FIFO.
			const uint32_t command = (scan.commands[0] & ~(0xFU << MessageTagShift))
				| EndOfQueue | (SetupFifo << MessageTagShift);
			uint16_t unused;
			if (!ExecuteCommand(command, true, unused)) return false;
			while (_module.FISR[fifo].B.RFCTR)
				if (!--remaining) return false;
		}

		dma.CERQR.R = tx;
		dma.CERQR.R = rx;
		asm volatile("msync" ::: "memory");
		while (dma.TCD[tx].ACTIVE || dma.TCD[rx].ACTIVE)
			if (!--remaining) return false;

		_module.IDCR[fifo].R = 0;
		_module.CFTCR[fifo].R = 0;
		return true;
	}

	bool MPC5xxxAnalogService::StartScan(uint8_t fifo, Scan& scan)
	{
		if (!scan.count) return true;
		volatile EDMA_tag& dma = DMAController();
		const uint8_t tx = 2U * fifo;
		const uint8_t rx = tx + 1U;
		for (uint8_t channel = tx; channel <= rx; ++channel)
		{
			dma.CIRQR.R = channel;
			dma.CER.R = channel;
			dma.CDSBR.R = channel;
		}

		ConfigureRing(dma.TCD[tx], reinterpret_cast<uintptr_t>(scan.commands),
			reinterpret_cast<uintptr_t>(&_module.CFPR[fifo].R), scan.count, true);
		// The 16-bit result is the low halfword of the big-endian RFPR.
		ConfigureRing(dma.TCD[rx], reinterpret_cast<uintptr_t>(&_module.RFPR[fifo].R) + 2U,
			reinterpret_cast<uintptr_t>(scan.results), scan.count, false);

		_module.FISR[fifo].R = ClearableFifoFlags;
		_module.IDCR[fifo].R = CommandAndResultDMA;
		_module.CFCR[fifo].R = InvalidateFifo;
		asm volatile("msync" ::: "memory");
		dma.SERQR.R = rx;
		dma.SERQR.R = tx;
		asm volatile("mbar" ::: "memory");
		// Verify that the command DMA actually feeds this FIFO before
		// triggering it. A starved scan must not silently return stale data.
		uint32_t remaining = WaitLimit;
		while (!_module.FISR[fifo].B.CFCTR)
			if (!--remaining) return false;
		_module.CFCR[fifo].R = ContinuousSoftwareTrigger;
		remaining = WaitLimit;
		while (!(_module.FISR[fifo].R & EndOfQueueFlag))
			if (!--remaining) return false;
		return true;
	}

	bool MPC5xxxAnalogService::ResetPins()
	{
		if (_direct.count && !StopScan(DirectFifo)) return false;
		if (_mux.count && !StopScan(MuxFifo)) return false;
		_direct.count = 0;
		_mux.count = 0;
		for (auto& slot : _slots) slot = 0;
		_pinInitializationFailed = false;
		return true;
	}

	void MPC5xxxAnalogService::InitPin(EmbeddedIOServices::analogpin_t pin)
	{
		if (!IsValidPin(pin) || _slots[pin])
			return;

		if (!AddPin(pin)) _pinInitializationFailed = true;
	}

	bool MPC5xxxAnalogService::AddPin(EmbeddedIOServices::analogpin_t pin)
	{
		const bool mux = IsExternalMuxChannel(pin);
		Scan& scan = mux ? _mux : _direct;
		const uint8_t fifo = mux ? MuxFifo : DirectFifo;
		if (!scan.ready) return false;
		if (!StopScan(fifo))
		{
			scan.ready = false;
			return false;
		}

		const uint32_t command = (static_cast<uint32_t>(ConverterForPin(pin)) << 25U)
			| (static_cast<uint32_t>(pin) << ChannelNumberShift)
			| (mux ? SixtyFourSampleCycles << LongSampleTimeShift : 0U);

		uint16_t first;
		if (!ExecuteCommand(command | EndOfQueue | (SetupFifo << MessageTagShift), true, first))
		{
			scan.ready = StartScan(fifo, scan);
			return false;
		}

		// EOQ resets the transfer counter without stopping continuous mode.
		const uint8_t slot = scan.count++;
		if (slot)
		{
			scan.commands[slot - 1U] &= ~EndOfQueue;
			asm volatile("dcbf 0,%0" :: "r"(&scan.commands[slot - 1U]) : "memory");
		}
		scan.commands[slot] = EndOfQueue | command | (fifo << MessageTagShift);
		asm volatile("dcbi 0,%0; msync" :: "r"(&scan.results[slot]) : "memory");
		scan.results[slot] = first;
		asm volatile("dcbf 0,%0; dcbf 0,%1; msync" ::
			"r"(&scan.commands[slot]), "r"(&scan.results[slot]) : "memory");
		// Publish the new slot only once the expanded ring is running.
		if (!StartScan(fifo, scan))
		{
			if (!StopScan(fifo))
			{
				scan.ready = false;
				return false;
			}
			scan.count = slot;
			if (slot)
			{
				scan.commands[slot - 1U] |= EndOfQueue;
				asm volatile("dcbf 0,%0; msync" :: "r"(&scan.commands[slot - 1U]) : "memory");
			}
			scan.ready = StartScan(fifo, scan);
			return false;
		}
		_slots[pin] = slot + 1U;
		return true;
	}

	float MPC5xxxAnalogService::Read(EmbeddedIOServices::analogpin_t pin)
	{
		if (!IsValidPin(pin) || !_slots[pin])
			return 0.0F;

		const bool mux = IsExternalMuxChannel(pin);
		const Scan& scan = mux ? _mux : _direct;
		const uint8_t fifo = mux ? MuxFifo : DirectFifo;
		const volatile uint16_t *slot = &scan.results[_slots[pin] - 1U];
		asm volatile("dcbi 0,%0; msync" :: "r"(slot) : "memory");
		const uint16_t result = *slot;
		// NCF indicates a delay (e.g. a higher-priority conversion), which
		// preserves slot order. An RFIFO overflow loses a result and shifts
		// every following channel in the DMA ring.
		if (!scan.ready || _module.FISR[fifo].B.RFOF ||
			(DMAController().ERL.R & (3U << (2U * fifo))))
			return 0.0F;

		// With CAL clear, the eQADC returns its 12-bit conversion as a
		// right-justified 14-bit value with two zero low bits.
		const uint16_t conversion = static_cast<uint16_t>(
			(result & UncalibratedResultMask) >> UncalibratedResultShift);
		return (static_cast<float>(conversion) * _referenceVoltage)
			/ Maximum12BitResult;
	}

	void MPC5xxxAnalogService::Initialize()
	{
		const uint16_t baseControl = ADCEnable | ADCClockPrescaler();
		constexpr ADCConverter converters[] = {ADCConverter::ADC0, ADCConverter::ADC1};
		for (const auto converter : converters)
		{
			const bool mux = converter == ADCConverter::ADC1;
			Scan& scan = mux ? _mux : _direct;
			if (scan.ready)
				continue;

			PrepareFifo();
			const uint32_t commandHeader = EndOfQueue
				| (static_cast<uint32_t>(converter) << 25U)
				| ADCControlRegisterAddress;
			const uint16_t control = baseControl | (mux ? ADCExternalMultiplexerEnable : 0U);
			const uint32_t enableCommand = commandHeader | (static_cast<uint32_t>(control) << 8U);
			uint16_t unusedResult = 0U;
			scan.ready = ExecuteCommand(commandHeader, false, unusedResult)
				&& ExecuteCommand(enableCommand, false, unusedResult);
		}
	}

	bool MPC5xxxAnalogService::ExecuteCommand(uint32_t command,
		bool expectsResult, uint16_t& result)
	{
		// A previous failed conversion may have left a stale result behind.
		while (_module.FISR[SetupFifo].B.RFCTR != 0U)
			(void)_module.RFPR[SetupFifo].R;

		_module.FISR[SetupFifo].R = ClearableFifoFlags;
		_module.CFPR[SetupFifo].R = command;
		_module.CFCR[SetupFifo].R = SingleScanSoftwareTrigger | StartSingleScan;

		const uint32_t completionFlag = expectsResult
			? ResultFifoNotEmpty
			: EndOfQueueFlag;
		uint32_t remaining = WaitLimit;
		while ((_module.FISR[SetupFifo].R & completionFlag) == 0U && remaining != 0U)
			--remaining;

		if (remaining == 0U)
		{
			PrepareFifo();
			return false;
		}

		if (expectsResult)
			result = _module.RFPR[SetupFifo].B.RFPOP;

		_module.FISR[SetupFifo].R = ClearableFifoFlags;
		return true;
	}

	void MPC5xxxAnalogService::PrepareFifo()
	{
		_module.IDCR[SetupFifo].R = 0U;
		_module.CFCR[SetupFifo].R = 0U;
		_module.CFCR[SetupFifo].R = InvalidateFifo;

		while (_module.FISR[SetupFifo].B.RFCTR != 0U)
			(void)_module.RFPR[SetupFifo].R;

		_module.FISR[SetupFifo].R = ClearableFifoFlags;
	}

	MPC5xxxAnalogService::ADCConverter MPC5xxxAnalogService::ConverterForPin(
		EmbeddedIOServices::analogpin_t pin) const
	{
		return IsExternalMuxChannel(pin)
			? ADCConverter::ADC1
			: ADCConverter::ADC0;
	}

	bool MPC5xxxAnalogService::IsValidPin(
		EmbeddedIOServices::analogpin_t pin) const
	{
		if (pin == NullPin)
			return false;

		return pin < AnalogChannelCount || IsExternalMuxChannel(pin);
	}

	bool MPC5xxxAnalogService::IsExternalMuxChannel(
		EmbeddedIOServices::analogpin_t pin) const
	{
		return (pin >= 64U && pin <= 95U)
			|| (pin >= 224U && pin <= 255U);
	}
}

#include "IAnalogService.h"
#include "MPC5xxx.h"

#ifndef MPC5XXXANALOGSERVICE_H
#define MPC5XXXANALOGSERVICE_H

namespace MPC5xxx
{
	/**
	 * @brief Continuously scan initialized eQADC pins into DMA-backed result slots.
	 *
	 * Pins are eQADC channel numbers. Channels 0 through 39 are direct analog
	 * inputs. Channels 64 through 95 are external-multiplexer inputs on ANW,
	 * ANX, ANY, and ANZ. Devices with the additional ANR, ANS, ANT, and ANU
	 * inputs also provide external-multiplexer channels 224 through 255.
	 * Direct channels are converted by ADC0 and external-mux channels by ADC1.
	 * Reserve FIFO 3 for setup, FIFOs 4/5 and eDMA channels 8-11 for scans.
	 * InitPin extends a running scan and seeds the first value. Read never
	 * waits for a conversion. The application owns pad multiplexing.
	 */
	class MPC5xxxAnalogService : public EmbeddedIOServices::IAnalogService
	{
	public:
		MPC5xxxAnalogService(volatile EQADC_tag& module,
			float referenceVoltage = 5.0F);

		~MPC5xxxAnalogService();
		MPC5xxxAnalogService(const MPC5xxxAnalogService&) = delete;
		MPC5xxxAnalogService& operator=(const MPC5xxxAnalogService&) = delete;

		// Configure both converters after clock setup and before the first InitPin().
		void Initialize();
		// Optional cleanup when discarding a tune. InitPin works independently.
		bool ResetPins();
		bool PinInitializationFailed() const { return _pinInitializationFailed; }
		void InitPin(EmbeddedIOServices::analogpin_t pin) override;
		float Read(EmbeddedIOServices::analogpin_t pin) override;

	private:
		enum class ADCConverter : uint8_t
		{
			ADC0 = 0,
			ADC1 = 1
		};

		static constexpr EmbeddedIOServices::analogpin_t NullPin = 0xFFFFU;
		static constexpr EmbeddedIOServices::analogpin_t AnalogChannelCount = 40U;
		static constexpr uint8_t SetupFifo = 3U;
		static constexpr uint8_t DirectFifo = 4U;
		static constexpr uint8_t MuxFifo = 5U;
		static constexpr uint32_t WaitLimit = 100000U;

		// One ordered result stream per converter. Keep CPU-owned fields out
		// of the 32-byte cache lines that DMA writes.
		struct Scan
		{
			alignas(32) uint32_t commands[64]{};
			alignas(32) volatile uint16_t results[64]{};
			uint8_t count = 0;
			bool ready = false;
		};

		bool AddPin(EmbeddedIOServices::analogpin_t pin);
		bool StopScan(uint8_t fifo);
		bool StartScan(uint8_t fifo, Scan& scan);
		volatile EDMA_tag& DMAController() const;
		bool ExecuteCommand(uint32_t command, bool expectsResult, uint16_t& result);
		void PrepareFifo();
		ADCConverter ConverterForPin(EmbeddedIOServices::analogpin_t pin) const;
		bool IsValidPin(EmbeddedIOServices::analogpin_t pin) const;
		bool IsExternalMuxChannel(EmbeddedIOServices::analogpin_t pin) const;

		volatile EQADC_tag& _module;
		float _referenceVoltage;
		bool _pinInitializationFailed = false;
		Scan _direct;
		Scan _mux;
		uint8_t _slots[256]{}; // one-based, zero means uninitialized
	};
}

#endif

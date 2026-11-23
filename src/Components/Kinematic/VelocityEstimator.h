#ifndef _INERTIA_COMPONENTS_KINEMATIC_VELOCITY_ESTIMATOR_h
#define _INERTIA_COMPONENTS_KINEMATIC_VELOCITY_ESTIMATOR_h

#include <InertiaModel.h>
#include <IntegerSignal.h>

namespace Inertia
{
	namespace Components
	{
		namespace Kinematic
		{
			/// <summary>
			/// Estimates velocity from position data by calculating the rate of change over time, with optional low-pass filtering for noise reduction.
			/// </summary>
			/// <typeparam name="LowPassFilterFactor">The filtering strength factor for the low-pass filter applied to velocity estimates. Higher values provide more smoothing but increase latency. Defaults to 3.</typeparam>
			template<uint8_t LowPassFilterFactor = 3>
			class PeriodicVelocityEstimator
				: public Inertia::Components::Lifecycle::IPeriodicDriver
				, public Inertia::Components::DataSource::IDataSource<Inertia::Model::timestamped_velocity_t>
			{
			private:
				static constexpr uint32_t ONE_SECOND_MICROS = 1000000;
				static constexpr uint32_t SampleTimeoutMicros = 500000;

			private:
				Inertia::Components::DataSource::IDataSource<Inertia::Model::timestamped_position_t>* TranslationSource;

			public:
				Inertia::Model::ILogListener* LogListener = nullptr;
				uint8_t InstanceId = 0;

			private:
				IntegerSignal::Filters::LowPassI32<LowPassFilterFactor> VelocityFilterX{};
				IntegerSignal::Filters::LowPassI32<LowPassFilterFactor> VelocityFilterY{};

				Inertia::Model::timestamped_velocity_t LastVelocity{};
				bool HasVelocity = false;
				bool HasBaseline = false;
				bool Running = false;
				Inertia::Model::timestamped_position_t LastTranslation{};


			public:
				PeriodicVelocityEstimator(
					Inertia::Components::DataSource::IDataSource<Inertia::Model::timestamped_position_t>* translationSource)
					: Inertia::Components::Lifecycle::IPeriodicDriver()
					, Inertia::Components::DataSource::IDataSource<Inertia::Model::timestamped_velocity_t>()
					, TranslationSource(translationSource)
				{}

				bool Start() override
				{
					LastVelocity = {};
					HasVelocity = false;
					HasBaseline = false;
					Running = true;
					LastTranslation = {};

					VelocityFilterX.Clear();
					VelocityFilterY.Clear();

					return true;
				}

				void Stop() override
				{
					LastVelocity = {};
					HasVelocity = false;
					HasBaseline = false;
					Running = false;
					LastTranslation = {};
				}

				bool GetData(Inertia::Model::timestamped_velocity_t& out_data) override
				{
					if (!IsAvailable()) return false;
					out_data = LastVelocity;
					out_data.x = VelocityFilterX.Get();
					out_data.y = VelocityFilterY.Get();
					return true;
				}

				bool GetDataRaw(Inertia::Model::timestamped_velocity_t& out_data)
				{
					if (!IsAvailable()) return false;
					out_data = LastVelocity;
					return true;
				}

			public:
				void Step() override
				{
					Inertia::Model::timestamped_position_t translation{};
					if (!ReadSource(translation))
					{
						HasVelocity = HasBaseline = false;
						return;
					}
					const uint32_t deltaMicros = translation.timestamp - LastTranslation.timestamp;
					if (!HasBaseline || deltaMicros >= SampleTimeoutMicros)
					{
						LastTranslation = translation;
						HasBaseline = true;
						HasVelocity = false;
						return;
					}
					if (deltaMicros == 0) return;
					const int64_t translatedX = int64_t(translation.x) - LastTranslation.x;
					const int64_t translatedY = int64_t(translation.y) - LastTranslation.y;
					LastVelocity.timestamp = translation.timestamp;
					LastVelocity.x = static_cast<int32_t>(IntegerSignal::LimitValue<int64_t>(
						ONE_SECOND_MICROS * translatedX / deltaMicros, INT32_MIN, INT32_MAX));
					LastVelocity.y = static_cast<int32_t>(IntegerSignal::LimitValue<int64_t>(
						ONE_SECOND_MICROS * translatedY / deltaMicros, INT32_MIN, INT32_MAX));
					if (!HasVelocity)
					{
						VelocityFilterX.Clear();
						VelocityFilterY.Clear();
					}
					VelocityFilterX.Set(LastVelocity.x);
					VelocityFilterY.Set(LastVelocity.y);
					VelocityFilterX.Step();
					VelocityFilterY.Step();
					HasVelocity = true;
					LastTranslation = translation;
				}

			private:
				bool ReadSource(Inertia::Model::timestamped_position_t& source) const
				{
					return Running && TranslationSource != nullptr && TranslationSource->GetData(source)
						&& uint32_t(micros() - source.timestamp) < SampleTimeoutMicros;
				}

				bool IsAvailable()
				{
					Inertia::Model::timestamped_position_t source{};
					if (!ReadSource(source) || (HasVelocity && uint32_t(micros() - LastVelocity.timestamp) >= SampleTimeoutMicros))
					{
						HasVelocity = HasBaseline = false;
						return false;
					}
					return HasVelocity;
				}
			};
		}
	}
}

#endif
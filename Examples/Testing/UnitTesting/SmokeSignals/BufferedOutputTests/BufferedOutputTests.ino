#include <Arduino.h>
#ifndef _TASK_OO_CALLBACKS
#define _TASK_OO_CALLBACKS
#endif
#include <InertiaSmokeSignals.h>
#include <Components/SmokeSignals/OutputTask.h>
#include <Components/Odometry/Model.h>
#include <Components/CompactFieldStream/Schema.h>
#include <string.h>

using namespace Inertia::Components::SmokeSignals;
namespace Cfs = Inertia::Components::CompactFieldStream;

static uint16_t FailedLine = 0;
#define CHECK(condition) do { if (!(condition)) { FailedLine = __LINE__; return false; } } while (false)

struct MockBackend
{
	using ErrorType = uint8_t;

	StateEnum State = StateEnum::Idle;
	const uint8_t* Bytes = nullptr;
	uint16_t Size = 0;
	uint8_t Error = 0;
	bool Reject = false;
	unsigned Starts = 0;

	StartResultEnum Start(const uint8_t* bytes, const uint16_t size)
	{
		if (State == StateEnum::Active || State == StateEnum::Cancelling) return StartResultEnum::Busy;
		if (Reject) { Error = 7; return StartResultEnum::Rejected; }
		Bytes = bytes;
		Size = size;
		++Starts;
		Error = 0;
		State = StateEnum::Active;
		return StartResultEnum::Accepted;
	}

	void Update(uint32_t)
	{
		if (State == StateEnum::Cancelling) State = StateEnum::Cancelled;
	}

	void Cancel() { if (State == StateEnum::Active) State = StateEnum::Cancelling; }
	StateEnum GetState() const { return State; }
	ErrorType GetLastError() const { return Error; }
};

static bool RunBufferLifecycleChecks()
{
	MockBackend backend;
	BufferedOutput<MockBackend, 4> output(backend);

	CHECK(!output.HasPayload() && output.GetPayloadSize() == 0 && output.GetPayload().Data == nullptr);
	CHECK(output.Retry() == StartResultEnum::Rejected && output.GetBufferError() == BufferErrorEnum::NoPayload);
	CHECK(output.StartPayload(1) == StartResultEnum::Rejected && output.GetBufferError() == BufferErrorEnum::NoPayload);

	uint8_t source[] = { 42, 0xA5, 0x11, 0x22, 0x33 };
	CHECK(output.Start(nullptr, 1) == StartResultEnum::Rejected && output.GetBufferError() == BufferErrorEnum::InvalidPayload);
	CHECK(output.Start(source, 0) == StartResultEnum::Rejected && output.GetBufferError() == BufferErrorEnum::InvalidPayload);
	CHECK(output.Start(source, 5) == StartResultEnum::Rejected && output.GetBufferError() == BufferErrorEnum::BufferTooSmall);
	CHECK(!output.HasPayload() && backend.Starts == 0);

	CHECK(output.Start(source, 2) == StartResultEnum::Accepted && output.GetBufferError() == BufferErrorEnum::None);
	CHECK(output.HasPayload() && output.GetPayloadSize() == 2 && output.GetPayload().Data == backend.Bytes);
	CHECK(backend.Size == 2 && backend.Bytes[0] == 42 && backend.Bytes[1] == 0xA5 && backend.Starts == 1);

	source[0] = 99;
	CHECK(output.Start(source, 2) == StartResultEnum::Busy && backend.Bytes[0] == 42 && backend.Starts == 1);
	CHECK(output.BeginPayload() == nullptr && backend.Bytes[0] == 42);
	CHECK(output.StartPayload(2) == StartResultEnum::Busy);
	CHECK(output.Retry() == StartResultEnum::Busy);
	output.ClearPayload();
	CHECK(output.HasPayload() && output.GetPayloadSize() == 2);

	backend.State = StateEnum::Completed;
	output.Update(10);
	CHECK(output.GetState() == StateEnum::Completed);
	CHECK(output.Retry() == StartResultEnum::Accepted && backend.Bytes[0] == 42 && backend.Starts == 2);

	output.Cancel();
	CHECK(output.GetState() == StateEnum::Cancelling && output.Retry() == StartResultEnum::Busy);
	output.Update(11);
	CHECK(output.GetState() == StateEnum::Cancelled);

	const PayloadView view{ source, 2 };
	CHECK(output.Start(view) == StartResultEnum::Accepted && backend.Bytes[0] == 99 && backend.Starts == 3);
	backend.State = StateEnum::Failed;
	backend.Error = 8;
	output.Update(12);
	CHECK(output.GetState() == StateEnum::Failed && output.GetLastError() == 8);

	backend.Reject = true;
	CHECK(output.Retry() == StartResultEnum::Rejected && output.GetLastError() == 7 && output.GetBufferError() == BufferErrorEnum::None);
	backend.Reject = false;
	CHECK(output.Retry() == StartResultEnum::Accepted && backend.Bytes[0] == 99 && backend.Starts == 4);
	output.Cancel();
	output.Update(13);

	// Zero-copy write path: aborted BeginPayload clears previous staged payload.
	uint8_t* writable = output.BeginPayload();
	CHECK(writable != nullptr && !output.HasPayload());
	CHECK(output.Retry() == StartResultEnum::Rejected && output.GetBufferError() == BufferErrorEnum::NoPayload);
	writable[0] = 0x5A;
	CHECK(output.StartPayload(0) == StartResultEnum::Rejected && output.GetBufferError() == BufferErrorEnum::InvalidPayload);
	writable = output.BeginPayload();
	CHECK(writable != nullptr);
	CHECK(output.StartPayload(5) == StartResultEnum::Rejected && output.GetBufferError() == BufferErrorEnum::BufferTooSmall);
	writable = output.BeginPayload();
	CHECK(writable != nullptr);
	writable[0] = 0x5A;
	writable[1] = 0xC3;
	CHECK(output.StartPayload(2) == StartResultEnum::Accepted && backend.Size == 2 && backend.Bytes[0] == 0x5A && backend.Bytes[1] == 0xC3);
	CHECK(output.StartPayload(2) == StartResultEnum::Busy);
	output.Cancel();
	output.Update(14);
	CHECK(output.StartPayload(2) == StartResultEnum::Rejected && output.GetBufferError() == BufferErrorEnum::NoPayload);

	output.ClearPayload();
	CHECK(!output.HasPayload() && output.GetPayloadSize() == 0);
	return true;
}

struct OpticalDriver : Optical::IMonochromeDriver
{
	bool Acquired = false;
	bool BeginOpticalOutput() override { if (Acquired) return false; Acquired = true; return true; }
	bool WriteOpticalLevel(bool) override { return true; }
	bool EndOpticalOutput() override { Acquired = false; return true; }
};

static bool RunOpticalChecks()
{
	OpticalDriver driver;
	Optical::MonochromeOutput<2> backend(driver);
	BufferedOutput<Optical::MonochromeOutput<2>, 2> output(backend);
	const uint8_t payload[] = { 42, 0xA5 };

	CHECK(output.Start(payload, sizeof(payload)) == StartResultEnum::Accepted);
	for (uint32_t now = 0; now < 5000000UL && output.GetState() == StateEnum::Active; now += 1000UL)
		output.Update(now);
	CHECK(output.GetState() == StateEnum::Completed && !driver.Acquired);
	CHECK(output.Retry() == StartResultEnum::Accepted);
	output.Cancel();
	output.Update(0);
	CHECK(output.GetState() == StateEnum::Cancelled && !driver.Acquired);

	Optical::MonochromeOutput<1> smallBackend(driver);
	BufferedOutput<Optical::MonochromeOutput<1>, 2> limited(smallBackend);
	CHECK(limited.Start(payload, sizeof(payload)) == StartResultEnum::Rejected);
	CHECK(limited.GetBufferError() == BufferErrorEnum::None);
	CHECK(limited.GetLastError() == Optical::ErrorEnum::PayloadTooLarge);
	CHECK(!driver.Acquired);
	return true;
}

static bool RunScheduledBufferedChecks()
{
	TS::Scheduler scheduler;
	OpticalDriver driver;
	Optical::MonochromeOutput<4> optical(driver);
	OutputTask<Optical::MonochromeOutput<4>> task(scheduler, optical);
	BufferedOutput<OutputTask<Optical::MonochromeOutput<4>>, 4> buffered(task);

	const uint8_t payload[] = { 0x12, 0x34 };
	CHECK(buffered.Start(payload, sizeof(payload)) == StartResultEnum::Accepted && task.IsScheduled());
	const uint32_t started = micros();
	while (task.IsScheduled() && static_cast<uint32_t>(micros() - started) < 5000000UL)
		scheduler.execute();
	CHECK(!task.IsScheduled() && buffered.GetState() == StateEnum::Completed && !driver.Acquired);
	CHECK(buffered.Retry() == StartResultEnum::Accepted && task.IsScheduled());
	buffered.Cancel();
	const uint32_t cancelStarted = micros();
	while (task.IsScheduled() && static_cast<uint32_t>(micros() - cancelStarted) < 100000UL)
		scheduler.execute();
	CHECK(!task.IsScheduled() && buffered.GetState() == StateEnum::Cancelled && !driver.Acquired);
	return true;
}

using Odometer = Inertia::Components::Odometry::OdometryBaseStruct;

struct OdometerSubtreeCodec
{
	static Cfs::Schema::Result Write(Cfs::Encoder& encoder, const Odometer& value)
	{
		Cfs::ResultEnum result = encoder.BeginStructure(Cfs::Vocabulary::ConceptEnum::Odometer);
		if (result == Cfs::ResultEnum::Success)
			result = encoder.WriteUnsigned(Cfs::Vocabulary::NumericEnum::Counter, value.BootCounter);
		if (result == Cfs::ResultEnum::Success)
			result = encoder.WriteUnsigned(Cfs::Vocabulary::NumericEnum::DurationSeconds, value.UpTimeSeconds);
		if (result == Cfs::ResultEnum::Success)
			result = encoder.EndStructure();
		return Cfs::Schema::FromCodec(result);
	}

	static Cfs::Schema::Result Read(Cfs::Decoder& decoder, Odometer& value)
	{
		using Fields = Cfs::Schema::Fields<
			Cfs::Schema::Scalar<Odometer, uint64_t, &Odometer::BootCounter, static_cast<uint8_t>(Cfs::Vocabulary::NumericEnum::Counter)>,
			Cfs::Schema::Scalar<Odometer, uint64_t, &Odometer::UpTimeSeconds, static_cast<uint8_t>(Cfs::Vocabulary::NumericEnum::DurationSeconds)>>;

		Cfs::EntryStruct entry{};
		Cfs::Schema::Result result = Cfs::Schema::Detail::Expect<Cfs::EntryTypeEnum::Meta,
			static_cast<uint8_t>(Cfs::MetaEnum::StructureBeginId)>(decoder, entry);
		if (result.IsSuccess() && entry.Parameter != static_cast<uint64_t>(Cfs::Vocabulary::ConceptEnum::Odometer))
			return { Cfs::Schema::Status::UnexpectedEntry, Cfs::ResultEnum::Success };
		if (result.IsSuccess())
			result = Fields::Read(decoder, value);
		if (result.IsSuccess())
			result = Cfs::Schema::Detail::Expect<Cfs::EntryTypeEnum::Meta,
				static_cast<uint8_t>(Cfs::MetaEnum::StructureEnd)>(decoder, entry);
		return result;
	}
};

struct Telemetry
{
	Odometer OdometerValue;
	uint16_t Temperature;
};

using TelemetrySchema = Cfs::Schema::Object<Telemetry, 1,
	Cfs::Schema::Custom<Telemetry, Odometer, &Telemetry::OdometerValue, OdometerSubtreeCodec>,
	Cfs::Schema::Scalar<Telemetry, uint16_t, &Telemetry::Temperature, static_cast<uint8_t>(Cfs::Vocabulary::NumericEnum::TemperatureCentiKelvin)>>;

static bool RunCfsSchemaChecks()
{
	MockBackend backend;
	BufferedOutput<MockBackend, 32> output(backend);
	Telemetry value = { { { 2026, 12, 20 }, 42, 300 }, 29815 };
	const uint8_t expected[] = { 1, 3, 8, 43, 42, 64, 0xac, 2, 1, 124, 0xf7, 0xe8, 1 };

	uint8_t* buffer = output.BeginPayload();
	CHECK(buffer != nullptr);
	size_t encodedSize = 0;
	CHECK(TelemetrySchema::Encode(buffer, output.BufferCapacity, value, encodedSize).IsSuccess());
	CHECK(output.StartPayload(static_cast<uint16_t>(encodedSize)) == StartResultEnum::Accepted);
	CHECK(backend.Size == sizeof(expected) && memcmp(backend.Bytes, expected, sizeof(expected)) == 0);

	value.OdometerValue.BootCounter = 99;
	CHECK(output.BeginPayload() == nullptr && memcmp(backend.Bytes, expected, sizeof(expected)) == 0);

	Telemetry decoded = { { { 2001, 1, 1 }, 0, 0 }, 0 };
	CHECK(TelemetrySchema::DecodeInto(backend.Bytes, backend.Size, decoded).IsSuccess());
	CHECK(decoded.OdometerValue.BootCounter == 42 && decoded.OdometerValue.UpTimeSeconds == 300 && decoded.Temperature == 29815);
	CHECK(decoded.OdometerValue.OdometryStartDate.Year == 2001);

	backend.State = StateEnum::Completed;
	output.Update(0);
	CHECK(output.Retry() == StartResultEnum::Accepted && memcmp(backend.Bytes, expected, sizeof(expected)) == 0);
	output.Cancel();
	output.Update(0);

	backend.Reject = true;
	buffer = output.BeginPayload();
	CHECK(buffer != nullptr);
	CHECK(TelemetrySchema::Encode(buffer, output.BufferCapacity, value, encodedSize).IsSuccess());
	CHECK(output.StartPayload(static_cast<uint16_t>(encodedSize)) == StartResultEnum::Rejected && output.GetLastError() == 7);
	value.OdometerValue.BootCounter = 7;
	backend.Reject = false;
	CHECK(output.Retry() == StartResultEnum::Accepted && backend.Bytes[4] == 99);
	output.Cancel();
	output.Update(0);

	MockBackend smallBackend;
	BufferedOutput<MockBackend, 2> tooSmall(smallBackend);
	uint8_t* smallBuffer = tooSmall.BeginPayload();
	CHECK(smallBuffer != nullptr);
	const Cfs::Schema::Result smallResult = TelemetrySchema::Encode(smallBuffer, tooSmall.BufferCapacity, value, encodedSize);
	CHECK(smallResult.Code == Cfs::Schema::Status::CodecError && smallResult.CodecResult == Cfs::ResultEnum::BufferTooSmall);
	CHECK(smallBackend.Starts == 0 && tooSmall.Retry() == StartResultEnum::Rejected && smallBackend.Starts == 0);

	OpticalDriver driver;
	Optical::MonochromeOutput<32> optical(driver);
	BufferedOutput<Optical::MonochromeOutput<32>, 32> transmission(optical);
	buffer = transmission.BeginPayload();
	CHECK(buffer != nullptr);
	CHECK(TelemetrySchema::Encode(buffer, transmission.BufferCapacity, value, encodedSize).IsSuccess());
	CHECK(transmission.StartPayload(static_cast<uint16_t>(encodedSize)) == StartResultEnum::Accepted);
	for (uint32_t now = 0; now < 15000000UL && transmission.GetState() == StateEnum::Active; now += 1000UL)
		transmission.Update(now);
	CHECK(transmission.GetState() == StateEnum::Completed && !driver.Acquired);
	CHECK(transmission.Retry() == StartResultEnum::Accepted);
	transmission.Cancel();
	transmission.Update(0);
	CHECK(transmission.GetState() == StateEnum::Cancelled && !driver.Acquired);
	return true;
}

static bool RunCfsDynamicDocumentChecks()
{
	MockBackend backend;
	BufferedOutput<MockBackend, 32> output(backend);

	uint8_t* buffer = output.BeginPayload();
	CHECK(buffer != nullptr);

	Cfs::Encoder encoder(buffer, output.BufferCapacity);
	const char deviceName[] = "Hall";
	CHECK(encoder.WriteVersion(1) == Cfs::ResultEnum::Success);
	CHECK(encoder.BeginStructure(Cfs::Vocabulary::ConceptEnum::Device) == Cfs::ResultEnum::Success);
	CHECK(encoder.WriteText(deviceName, 4) == Cfs::ResultEnum::Success);
	CHECK(encoder.EndStructure() == Cfs::ResultEnum::Success);
	CHECK(encoder.BeginStructure(Cfs::Vocabulary::ConceptEnum::Error) == Cfs::ResultEnum::Success);
	CHECK(encoder.WriteUnsigned(Cfs::Vocabulary::NumericEnum::Code, 5) == Cfs::ResultEnum::Success);
	CHECK(encoder.EndStructure() == Cfs::ResultEnum::Success);
	CHECK(encoder.Finish() == Cfs::ResultEnum::Success);

	CHECK(output.StartPayload(static_cast<uint16_t>(encoder.GetSize())) == StartResultEnum::Accepted);

	Cfs::Decoder decoder(backend.Bytes, backend.Size);
	uint64_t version = 0;
	uint64_t errorCode = 0;
	Cfs::EntryStruct entry{};
	CHECK(decoder.ReadVersion(version) == Cfs::ResultEnum::Success && version == 1);
	CHECK((Cfs::Next<Cfs::EntryTypeEnum::Meta, static_cast<uint8_t>(Cfs::MetaEnum::StructureBeginId)>(decoder, entry))
		&& entry.Parameter == static_cast<uint64_t>(Cfs::Vocabulary::ConceptEnum::Device));
	CHECK((Cfs::Next<Cfs::EntryTypeEnum::Bytes, static_cast<uint8_t>(Cfs::Vocabulary::NumericEnum::Utf8)>(decoder, entry))
		&& entry.Size == 4 && memcmp(entry.Data, deviceName, 4) == 0);
	CHECK((Cfs::Next<Cfs::EntryTypeEnum::Meta, static_cast<uint8_t>(Cfs::MetaEnum::StructureEnd)>(decoder, entry)));
	CHECK((Cfs::Next<Cfs::EntryTypeEnum::Meta, static_cast<uint8_t>(Cfs::MetaEnum::StructureBeginId)>(decoder, entry))
		&& entry.Parameter == static_cast<uint64_t>(Cfs::Vocabulary::ConceptEnum::Error));
	CHECK((Cfs::Next<Cfs::EntryTypeEnum::Numeric, static_cast<uint8_t>(Cfs::Vocabulary::NumericEnum::Code)>(decoder, entry))
		&& Cfs::Decoder::ReadUnsigned(entry, errorCode) == Cfs::ResultEnum::Success && errorCode == 5);
	CHECK((Cfs::Next<Cfs::EntryTypeEnum::Meta, static_cast<uint8_t>(Cfs::MetaEnum::StructureEnd)>(decoder, entry)));
	CHECK(decoder.Next(entry) == Cfs::ResultEnum::End);

	output.Cancel();
	output.Update(0);
	return true;
}

void setup()
{
	Serial.begin(115200);
	if (RunBufferLifecycleChecks() && RunOpticalChecks() && RunScheduledBufferedChecks()
		&& RunCfsSchemaChecks() && RunCfsDynamicDocumentChecks())
	{
		Serial.println(F("RESULT: PASS"));
	}
	else
	{
		Serial.print(F("RESULT: FAIL line "));
		Serial.println(FailedLine);
	}
}

void loop() {}

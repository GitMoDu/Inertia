#include <Arduino.h>
#include <InertiaModel.h>
#include <string.h>

using namespace Inertia::Components::CompactFieldStream;
using namespace Inertia::Components::CompactFieldStream::Vocabulary;

struct MotorReport
{
	uint8_t index;
	uint16_t temperature;
	int16_t temperatureChange;
};
struct DeviceReport
{
	uint32_t boots;
	MotorReport motor;
};
struct Report
{
	DeviceReport device;
};

using ReportSchema = Schema::Object<
	Report, 1,
	Schema::Structure<
		Report, DeviceReport, &Report::device, static_cast<uint64_t>(ConceptEnum::Device),
		Schema::Scalar<DeviceReport, uint32_t, &DeviceReport::boots, static_cast<uint8_t>(NumericEnum::Counter)>,
		Schema::Structure<
			DeviceReport, MotorReport, &DeviceReport::motor, static_cast<uint64_t>(ConceptEnum::Motor),
			Schema::Scalar<MotorReport, uint8_t, &MotorReport::index, static_cast<uint8_t>(NumericEnum::Index)>,
			Schema::Scalar<MotorReport, uint16_t, &MotorReport::temperature,
						   static_cast<uint8_t>(NumericEnum::TemperatureCentiKelvin)>,
			Schema::Scalar<MotorReport, int16_t, &MotorReport::temperatureChange,
						   static_cast<uint8_t>(NumericEnum::TemperatureDifferenceCentiKelvin)>>>>;

static bool ManualEncode(Encoder &e, const Report &r)
{
	return e.WriteVersion(1) == ResultEnum::Success &&
		   e.WriteMeta(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Device)) == ResultEnum::Success &&
		   e.WriteUnsigned(static_cast<uint8_t>(NumericEnum::Counter), r.device.boots) == ResultEnum::Success &&
		   e.WriteMeta(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Motor)) == ResultEnum::Success &&
		   e.WriteUnsigned(static_cast<uint8_t>(NumericEnum::Index), r.device.motor.index) == ResultEnum::Success &&
		   e.WriteUnsigned(static_cast<uint8_t>(NumericEnum::TemperatureCentiKelvin), r.device.motor.temperature) ==
			   ResultEnum::Success &&
		   e.WriteSigned(static_cast<uint8_t>(NumericEnum::TemperatureDifferenceCentiKelvin),
						 r.device.motor.temperatureChange) == ResultEnum::Success &&
		   e.WriteMeta(MetaEnum::StructureEnd) == ResultEnum::Success &&
		   e.WriteMeta(MetaEnum::StructureEnd) == ResultEnum::Success && e.Finish() == ResultEnum::Success;
}

static bool ManualDecode(Decoder &d, Report &r)
{
	uint64_t version, boots, index, temperature;
	int64_t change;
	EntryStruct e{};
	if (d.ReadVersion(version) != ResultEnum::Success || version != 1 ||
		!Next<EntryTypeEnum::Meta, static_cast<uint8_t>(MetaEnum::StructureBeginId)>(d, e) ||
		e.Parameter != static_cast<uint64_t>(ConceptEnum::Device) ||
		!Next<EntryTypeEnum::Numeric, static_cast<uint8_t>(NumericEnum::Counter)>(d, e) ||
		Decoder::ReadUnsigned(e, boots) != ResultEnum::Success || boots > UINT32_MAX ||
		!Next<EntryTypeEnum::Meta, static_cast<uint8_t>(MetaEnum::StructureBeginId)>(d, e) ||
		e.Parameter != static_cast<uint64_t>(ConceptEnum::Motor) ||
		!Next<EntryTypeEnum::Numeric, static_cast<uint8_t>(NumericEnum::Index)>(d, e) ||
		Decoder::ReadUnsigned(e, index) != ResultEnum::Success || index > UINT8_MAX ||
		!Next<EntryTypeEnum::Numeric, static_cast<uint8_t>(NumericEnum::TemperatureCentiKelvin)>(d, e) ||
		Decoder::ReadUnsigned(e, temperature) != ResultEnum::Success || temperature > UINT16_MAX ||
		!Next<EntryTypeEnum::Numeric, static_cast<uint8_t>(NumericEnum::TemperatureDifferenceCentiKelvin)>(d, e) ||
		Decoder::ReadSigned(e, change) != ResultEnum::Success || change < INT16_MIN || change > INT16_MAX ||
		!Next<EntryTypeEnum::Meta, static_cast<uint8_t>(MetaEnum::StructureEnd)>(d, e) ||
		!Next<EntryTypeEnum::Meta, static_cast<uint8_t>(MetaEnum::StructureEnd)>(d, e) || d.Next(e) != ResultEnum::End)
		return false;
	r.device.boots = static_cast<uint32_t>(boots);
	r.device.motor = {static_cast<uint8_t>(index), static_cast<uint16_t>(temperature), static_cast<int16_t>(change)};
	return true;
}

static bool Equal(const Report &a, const Report &b)
{
	return a.device.boots == b.device.boots && a.device.motor.index == b.device.motor.index &&
		   a.device.motor.temperature == b.device.motor.temperature &&
		   a.device.motor.temperatureChange == b.device.motor.temperatureChange;
}

void setup()
{
	Serial.begin(115200);
	const Report source = {{42, {2, 29815, -125}}};
	const uint8_t expected[] = {1, 3, 1, 9, 42, 3, 9, 12, 2, 33, 0xf7, 0xe8, 1, 35, 0x83, 0x7f, 1, 1};
	FixedEncoder<40> manual, automatic;
	bool ok = ManualEncode(manual, source) && ReportSchema::Encode(automatic, source).IsSuccess();
	ok = ok && manual.GetSize() == sizeof(expected) && automatic.GetSize() == sizeof(expected) &&
		 memcmp(manual.GetData(), expected, sizeof(expected)) == 0 &&
		 memcmp(automatic.GetData(), expected, sizeof(expected)) == 0;
	Decoder manualDecoder(automatic.GetData(), automatic.GetSize()),
		automaticDecoder(manual.GetData(), manual.GetSize());
	Report manualResult{};
	Schema::ObjectDecoder<ReportSchema> reportDecoder;
	const Report &automaticResult = reportDecoder.Value;
	ok = ok && ManualDecode(manualDecoder, manualResult) &&
		 reportDecoder.Decode(automaticDecoder).IsSuccess() && Equal(source, manualResult) &&
		 Equal(source, automaticResult);
	Serial.println(ok ? F("Manual and automatic bytes and reports match") : F("Mismatch or codec error"));
	if (!ok)
		return;
	Serial.print(F("Encoded bytes: "));
	for (size_t i = 0; i < automatic.GetSize(); ++i)
	{
		if (i != 0)
			Serial.print(' ');
		if (automatic.GetData()[i] < 16)
			Serial.print('0');
		Serial.print(automatic.GetData()[i], HEX);
	}
	Serial.println();
	Serial.print(F("Decoded boots: "));
	Serial.println(automaticResult.device.boots);
	Serial.print(F("Motor index: "));
	Serial.println(automaticResult.device.motor.index);
	Serial.print(F("Temperature (centikelvin): "));
	Serial.println(automaticResult.device.motor.temperature);
	Serial.print(F("Temperature change (centikelvin): "));
	Serial.println(automaticResult.device.motor.temperatureChange);
}

void loop()
{
}

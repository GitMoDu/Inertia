#define SERIAL_BAUD_RATE 115200

#include <Arduino.h>
#include <InertiaModel.h>

using namespace Inertia::Components::Storage::SdCard;

bool Check(const __FlashStringHelper* name, const bool passed)
{
	Serial.print(name);
	Serial.print(F(": "));
	Serial.println(passed ? F("PASSED") : F("FAILED"));
	return passed;
}

void setup()
{
	Serial.begin(SERIAL_BAUD_RATE);
	while (!Serial)
		;
	delay(500);

	Serial.println(F("SD Card Model Unit Testing"));
	bool passed = true;
	passed &= Check(F("Sector size"), SECTOR_SIZE_BYTES == 512);
	passed &= Check(F("Zero-sector capacity"), GetCapacityBytes(0) == 0);
	passed &= Check(F("Single-sector capacity"), GetCapacityBytes(1) == 512);
	passed &= Check(F("MiB capacity"), GetCapacityBytes(2048) == 1024ULL * 1024ULL);
	passed &= Check(F("Capacity beyond 32-bit range"), GetCapacityBytes(5000000ULL) == 2560000000ULL);

	const SdCardInfoStruct info{};
	passed &= Check(F("Default card info"), info.CapacityBytes == 0
		&& info.SectorSizeBytes == SECTOR_SIZE_BYTES
		&& info.SectorCount == 0
		&& info.CardType == CardTypeEnum::Unknown
		&& info.Format == FileSystemFormatEnum::Unknown);

	Serial.println(passed ? F("SD card model tests PASSED.") : F("SD card model tests FAILED."));
}

void loop()
{}

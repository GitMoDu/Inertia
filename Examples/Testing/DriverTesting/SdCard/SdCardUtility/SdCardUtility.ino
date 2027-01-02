#include <Arduino.h>
#include <SPI.h>
#include <SdFat.h>
#include <InertiaModel.h>
#include <InertiaDriverWrappers.h>

#if !defined(SD_FAT_VERSION) || SD_FAT_VERSION < 20000 || SD_FAT_VERSION >= 30000
#error "SdFat v2 is required for the SD card utility. Install it using Arduino Library Manager."
#endif

using SdFileSystem = ::SdFs;
using SdCardFormat = Inertia::Components::Storage::SdCard::FileSystemFormatEnum;
using SdCardInfo = Inertia::Components::Storage::SdCard::SdCardInfoStruct;

static constexpr uint8_t ChipSelectPin = 10;
static constexpr uint8_t SpiClockMhz = 25;
static constexpr uint32_t ConfirmationTimeoutMillis = 30000;
static constexpr char TestFilePath[] = "/INERTIA.TST";
static constexpr uint8_t TestPattern[] = { 0x49, 0x4E, 0x45, 0x52, 0x54, 0x49, 0x41, 0x21 };

struct SdFatFormatPolicy
{
	bool Format(SdFileSystem& fileSystem, SPIClass& spi, const uint8_t chipSelectPin,
		const uint8_t spiClockMhz, const SdCardFormat format)
	{
		if (format != SdCardFormat::FatAuto
			|| !fileSystem.begin(SdSpiConfig(chipSelectPin, DEDICATED_SPI, SD_SCK_MHZ(spiClockMhz), &spi)))
			return false;

		FatFormatter formatter;
		uint8_t workBuffer[512];
		const bool formatted = formatter.format(fileSystem.card(), workBuffer);
		fileSystem.end();
		return formatted;
	}
};

SdFileSystem CardFileSystem;
SdFatFormatPolicy FormatPolicy;
using SdCardDriver = Inertia::Drivers::Storage::SdCard::SdFat::SdFatDriver<SdFileSystem, SPIClass, SdFatFormatPolicy>;
SdCardDriver CardDriver(CardFileSystem, SPI, FormatPolicy, ChipSelectPin, SpiClockMhz);

bool AwaitingFormatConfirmation = false;
uint32_t FormatConfirmationStartedAtMillis = 0;

const __FlashStringHelper* GetFormatName(const SdCardFormat format)
{
	switch (format)
	{
	case SdCardFormat::FatAuto:
		return F("FAT (auto)");
	case SdCardFormat::Fat16:
		return F("FAT16");
	case SdCardFormat::Fat32:
		return F("FAT32");
	case SdCardFormat::ExFat:
		return F("exFAT");
	default:
		return F("Unknown");
	}
}

const __FlashStringHelper* GetCardTypeName(const Inertia::Components::Storage::SdCard::CardTypeEnum type)
{
	using CardType = Inertia::Components::Storage::SdCard::CardTypeEnum;
	switch (type)
	{
	case CardType::SdV1:
		return F("SD v1");
	case CardType::SdV2:
		return F("SD v2");
	case CardType::SdHighCapacity:
		return F("SDHC/SDXC");
	default:
		return F("Unknown");
	}
}

void PrintUint64(const uint64_t value)
{
	char digits[20];
	size_t count = 0;
	uint64_t remaining = value;
	do
	{
		digits[count++] = static_cast<char>('0' + remaining % 10);
		remaining /= 10;
	} while (remaining > 0);
	while (count > 0)
		Serial.write(digits[--count]);
}

void PrintCardInfo()
{
	SdCardInfo info{};
	if (!CardDriver.GetInfo(info))
	{
		Serial.println(F("Unable to read SD card information."));
		return;
	}

	Serial.print(F("Card type: "));
	Serial.println(GetCardTypeName(info.CardType));
	Serial.print(F("Capacity bytes: "));
	PrintUint64(info.CapacityBytes);
	Serial.println();
	Serial.print(F("Capacity MiB: "));
	Serial.println(static_cast<unsigned long>(info.CapacityBytes / (1024ULL * 1024ULL)));
	Serial.print(F("Sectors: "));
	PrintUint64(info.SectorCount);
	Serial.println();
	Serial.print(F("Sector size: "));
	Serial.println(info.SectorSizeBytes);
	Serial.print(F("Filesystem format: "));
	Serial.println(GetFormatName(info.Format));
}

bool RunReadWriteTest()
{
	uint8_t readBack[sizeof(TestPattern)]{};
	size_t bytesWritten = 0;
	size_t bytesRead = 0;
	uint32_t started = micros();
	const bool writeSucceeded = CardDriver.WriteFile(TestFilePath, 0, TestPattern, sizeof(TestPattern), bytesWritten);
	const uint32_t writeDuration = micros() - started;
	Serial.print(F("Write duration us: "));
	Serial.print(writeDuration);
	Serial.print(F(" result: "));
	Serial.println(writeSucceeded ? F("PASS") : F("FAIL"));

	started = micros();
	const bool readSucceeded = CardDriver.ReadFile(TestFilePath, 0, readBack, sizeof(readBack), bytesRead);
	const uint32_t readDuration = micros() - started;
	Serial.print(F("Read duration us: "));
	Serial.print(readDuration);
	Serial.print(F(" result: "));
	Serial.println(readSucceeded ? F("PASS") : F("FAIL"));

	bool contentsMatch = readSucceeded && bytesWritten == sizeof(TestPattern) && bytesRead == sizeof(TestPattern);
	for (size_t i = 0; contentsMatch && i < sizeof(TestPattern); ++i)
		contentsMatch = readBack[i] == TestPattern[i];

	CardFileSystem.remove(TestFilePath);
	Serial.println(contentsMatch ? F("Read/write verification PASSED.") : F("Read/write verification FAILED."));
	return writeSucceeded && contentsMatch;
}

void RequestFormat()
{
	Serial.println(F("WARNING: Formatting permanently erases all data on the card."));
	Serial.println(F("This utility formats as FAT (FAT16/FAT32 chosen by card size). Send y within 30 seconds to confirm, or n to cancel."));
	AwaitingFormatConfirmation = true;
	FormatConfirmationStartedAtMillis = millis();
}

void ConfirmFormat()
{
	AwaitingFormatConfirmation = false;
	if (millis() - FormatConfirmationStartedAtMillis > ConfirmationTimeoutMillis)
	{
		Serial.println(F("Format confirmation expired; card was not changed."));
		return;
	}

	if (!CardDriver.Format(SdCardFormat::FatAuto))
	{
		Serial.println(F("FAT format failed."));
		return;
	}

	Serial.println(F("FAT format completed and remounted."));
	PrintCardInfo();
}

void setup()
{
	Serial.begin(115200);
	while (!Serial)
		;
	delay(500);

	Serial.println(F("SD Card Utility (SdFat over SPI)"));
	if (!CardDriver.Start())
	{
		Serial.println(F("Card startup failed. Check the card, wiring, and chip-select pin."));
		return;
	}

	PrintCardInfo();
	Serial.println(F("Commands: i = card info, t = read/write test, f = format, y = confirm, n = cancel."));
}

void loop()
{
	if (!Serial.available())
		return;

	const char command = static_cast<char>(Serial.read());
	if (command == '\r' || command == '\n')
		return;

	if (AwaitingFormatConfirmation)
	{
		if (command == 'y')
			ConfirmFormat();
		else if (command == 'n')
		{
			AwaitingFormatConfirmation = false;
			Serial.println(F("Format cancelled; card was not changed."));
		}
		return;
	}

	if (command == 'i')
		PrintCardInfo();
	else if (command == 't')
		RunReadWriteTest();
	else if (command == 'f')
		RequestFormat();
}

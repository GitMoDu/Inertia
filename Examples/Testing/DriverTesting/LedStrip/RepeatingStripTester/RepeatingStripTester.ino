#include <Arduino.h>
#include <string.h>
#include "Device.h"

constexpr uint8_t Channels = Device::Strip::FormatType::ChannelCount;
constexpr uint8_t Brightness = 10;
uint8_t Frame[Device::Strip::BufferLedCount * Channels]{};
Device::Strip::HardwareTransportType Transport{};
bool Repeating = true;
bool Failed = false;

void SetPixel(uint16_t index, uint8_t red, uint8_t green, uint8_t blue, uint8_t white)
{
	const size_t offset = size_t(index) * Channels;
	Frame[offset] = green;
	Frame[offset + 1] = red;
	Frame[offset + 2] = blue;
	Frame[offset + 3] = white;
}

bool Push()
{
	if (Transport.Push(Frame, sizeof(Frame))) return true;
	Serial.println(F("ERROR: frame push rejected; test halted."));
	Failed = true;
	pinMode(LED_BUILTIN, OUTPUT);
	digitalWrite(LED_BUILTIN, HIGH);
	return false;
}

bool SetMode(bool repeating)
{
	if (Repeating == repeating) return true;
	memset(Frame, 0, sizeof(Frame));
	if (!Push()) return false;
	Transport.SetRepeating(repeating);
	Repeating = repeating;
	return Push();
}

void Help()
{
	Serial.print(F("Repeating strip test, "));
	Serial.print(Device::Strip::LedCount);
	Serial.print(F(" SK6812 RGBW on D"));
	Serial.println(Device::Strip::OutputPin);
	Serial.println(F("0 black; 1 first pixels; 2 pattern edges; 3 tile pattern; 4 padding; h help"));
	Serial.println(F("Commands display a static frame until the next command."));
}

void Show(char command)
{
	if (command == 'h' || command == '?') { Help(); return; }
	if (command < '0' || command > '4')
	{
		if (command != '\r' && command != '\n') Serial.println(F("Unknown command; send h for help."));
		return;
	}

	if (!SetMode(command != '4')) return;
	memset(Frame, 0, sizeof(Frame));
	switch (command)
	{
	case '0':
		Serial.println(F("Black: all pixels off."));
		break;
	case '1':
		for (uint16_t index = 0; index < Device::Strip::BufferLedCount && index < 3; ++index)
		{
			if (index == 0) SetPixel(index, Brightness, 0, 0, 0);
			else if (index == 1) SetPixel(index, 0, Brightness, 0, 0);
			else SetPixel(index, 0, 0, Brightness, 0);
		}
		Serial.println(F("First pixels: red, green, blue where present; all others black."));
		break;
	case '2':
		SetPixel(Device::Strip::LedSkipCount, Brightness, 0, 0, 0);
		if (Device::Strip::PatternLedCount > 1)
			SetPixel(Device::Strip::BufferLedCount - 1, 0, 0, Brightness, 0);
		Serial.println(F("Pattern edges: red at the start and blue at the end."));
		break;
	case '3':
		for (uint16_t index = Device::Strip::LedSkipCount; index < Device::Strip::BufferLedCount; ++index)
		{
			const uint16_t patternIndex = index - Device::Strip::LedSkipCount;
			const uint8_t section = static_cast<uint8_t>(uint32_t(patternIndex) * 4
				/ Device::Strip::PatternLedCount);
			if (section == 0) SetPixel(index, Brightness, 0, 0, 0);
			else if (section == 1) SetPixel(index, 0, Brightness, 0, 0);
			else if (section == 2) SetPixel(index, 0, 0, Brightness, 0);
			else SetPixel(index, 0, 0, 0, Brightness);
		}
		Serial.println(F("Tiles: repeating red, green, blue and white pattern sections."));
		break;
	case '4':
		for (uint16_t index = 0; index < Device::Strip::BufferLedCount; ++index)
			if (index % 3 != 2) SetPixel(index, 0, 0, 0, Brightness);
		SetPixel(Device::Strip::BufferLedCount - 1, Brightness, 0, 0, 0);
		Serial.println(F("Padding: white pairs, red at the last compact pixel, remaining LEDs black."));
		break;
	}
	Push();
}

void setup()
{
	Serial.begin(115200);
	if (!Transport.Start())
	{
		Serial.println(F("ERROR: transport start rejected; test halted."));
		Failed = true;
		pinMode(LED_BUILTIN, OUTPUT);
		digitalWrite(LED_BUILTIN, HIGH);
		return;
	}
	Transport.SetRepeating(true);
	if (!Push()) return;
	Help();
}

void loop()
{
	if (!Failed && Serial.available() > 0) Show(static_cast<char>(Serial.read()));
}

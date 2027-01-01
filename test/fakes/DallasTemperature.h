#pragma once

// Replaces the DS18B20 library.

#ifndef _FakeDallasTemperature_
#define _FakeDallasTemperature_

#include "OneWire.h"

typedef uint8_t DeviceAddress[8];

class DallasTemperature
{
public:
	DallasTemperature(OneWire* bus) {}

	void begin() {}
	void setResolution(const uint8_t* address, uint8_t precision) {}

	void setWaitForConversion(bool isWaiting)
	{
		board.isDs18b20Waiting = isWaiting;
	}

	void requestTemperaturesByAddress(const uint8_t* address)
	{
		board.startDs18b20Conversion(address);
	}

	float getTempC(const uint8_t* address)
	{
		return board.readDs18b20(address);
	}
};

#endif

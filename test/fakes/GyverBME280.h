#pragma once

// Replaces the BME280 library.

#ifndef _FakeGyverBme280_
#define _FakeGyverBme280_

#include "Arduino.h"

class GyverBME280
{
private:
	uint8_t _address = 0;

public:
	bool begin(uint8_t address)
	{
		_address = address;
		return true;
	}

	float readTemperature()
	{
		board.bme280Reads++;
		return board.getBme280(_address).temperature;
	}

	float readHumidity()
	{
		return board.getBme280(_address).humidity;
	}

	float readPressure()
	{
		return board.getBme280(_address).pressure;
	}
};

#endif

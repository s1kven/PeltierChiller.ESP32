#pragma once

// Replaces the I2C library. The simulated board records what is written to the bus.

#ifndef _FakeWire_
#define _FakeWire_

#include "Arduino.h"

class SimulatedWire
{
private:
	I2cMessage _message;

public:
	void beginTransmission(uint16_t address)
	{
		_message.address = address;
		_message.bytes.clear();
	}

	void write(uint8_t value)
	{
		_message.bytes.push_back(value);
	}

	void endTransmission()
	{
		board.i2cMessages.push_back(_message);
	}
};

extern SimulatedWire Wire;

#endif

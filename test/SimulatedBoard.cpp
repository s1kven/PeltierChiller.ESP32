#include <Arduino.h>
#include <Wire.h>
#include <algorithm>
#include "SimulatedBoard.h"

SimulatedBoard board;
SimulatedSerial Serial;
SimulatedEsp ESP;
SimulatedWire Wire;

void SimulatedBoard::addTime(uint32_t milliseconds)
{
	_time += milliseconds;
}

void SimulatedBoard::setLevel(uint8_t pin, int level)
{
	_inputLevels[pin] = level;
}

void SimulatedBoard::setAnalog(uint8_t pin, uint16_t value)
{
	_analogValues[pin] = value;
}

void SimulatedBoard::setMilliVolts(uint8_t pin, uint32_t milliVolts)
{
	_milliVolts[pin] = milliVolts;
}

void SimulatedBoard::setDs18b20(const Ds18b20Address& address, float temperature)
{
	if (_ds18b20Sensors.count(address) == 0)
	{
		// The sensor contains 85 °C until its first conversion.
		_ds18b20Sensors[address].converted = 85;
		_ds18b20Sensors[address].readable = 85;
	}
	_ds18b20Sensors[address].temperature = temperature;
}

void SimulatedBoard::setBme280(uint8_t address, float temperature, float humidity, float pressure)
{
	Bme280Values values = { temperature, humidity, pressure };
	_bme280Sensors[address] = values;
}

void SimulatedBoard::sendFallingEdges(uint8_t pin, uint16_t count)
{
	InterruptHandler interruptHandler = _interruptHandlers.at(pin);
	for (uint16_t i = 0; i < count; i++)
	{
		interruptHandler.handler(interruptHandler.argument);
	}
}

// -1 means that the firmware does not use the pin as an output.
int SimulatedBoard::getLevel(uint8_t pin)
{
	return _outputLevels.count(pin) ? _outputLevels[pin] : -1;
}

int SimulatedBoard::getPwm(uint8_t pin)
{
	return _pwmValues.count(pin) ? _pwmValues[pin] : -1;
}

uint32_t SimulatedBoard::getTime()
{
	return _time;
}

// An output stays LOW until the firmware writes to it, and keeps its level if it is set up again.
void SimulatedBoard::setPinMode(uint8_t pin, bool isOutput, bool isPullUp)
{
	_pullUps[pin] = isPullUp;
	if (isOutput && _outputLevels.count(pin) == 0)
	{
		_outputLevels[pin] = LOW;
	}
}

void SimulatedBoard::writeLevel(uint8_t pin, int level)
{
	_outputLevels[pin] = level;
}

int SimulatedBoard::readLevel(uint8_t pin)
{
	if (_inputLevels.count(pin))
	{
		return _inputLevels[pin];
	}
	return _pullUps[pin] ? HIGH : LOW;
}

void SimulatedBoard::writePwm(uint8_t pin, int value)
{
	_pwmValues[pin] = value;
}

uint16_t SimulatedBoard::readAnalog(uint8_t pin)
{
	analogReads++;
	return _analogValues[pin];
}

uint32_t SimulatedBoard::readMilliVolts(uint8_t pin)
{
	return _milliVolts[pin];
}

void SimulatedBoard::setInterruptHandler(uint8_t pin, void (*handler)(void*), void* argument)
{
	InterruptHandler interruptHandler = { handler, argument };
	_interruptHandlers[pin] = interruptHandler;
}

// One step of a save: the file has either the old or the new content. Returns false if the card fails.
bool SimulatedBoard::changeFile(const std::string& path, const std::string& content)
{
	if (cardStepsBeforeFailure == 0)
	{
		if (!isCardFailurePermanent)
		{
			cardStepsBeforeFailure = -1;
		}
		return false;
	}
	if (cardStepsBeforeFailure > 0)
	{
		cardStepsBeforeFailure--;
	}
	cardSteps++;
	files[path] = content;
	return true;
}

SimulatedBoard::Ds18b20& SimulatedBoard::findDs18b20(const uint8_t* address)
{
	Ds18b20Address key;
	std::copy(address, address + key.size(), key.begin());
	return _ds18b20Sensors.at(key);
}

// Without waiting, the result can be read only after the next request.
void SimulatedBoard::startDs18b20Conversion(const uint8_t* address)
{
	Ds18b20& sensor = findDs18b20(address);
	sensor.readable = isDs18b20Waiting ? sensor.temperature : sensor.converted;
	sensor.converted = sensor.temperature;
	ds18b20Reads++;
}

float SimulatedBoard::readDs18b20(const uint8_t* address)
{
	return findDs18b20(address).readable;
}

const Bme280Values& SimulatedBoard::getBme280(uint8_t address)
{
	return _bme280Sensors.at(address);
}

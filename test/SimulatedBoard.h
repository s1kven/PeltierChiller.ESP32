#pragma once

#ifndef _SimulatedBoard_
#define _SimulatedBoard_

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

struct I2cMessage
{
	uint16_t address;
	std::vector<uint8_t> bytes;
};

struct Bme280Values
{
	float temperature;
	float humidity;
	float pressure;
};

typedef std::array<uint8_t, 8> Ds18b20Address;

// Everything outside the firmware: time, pins, buses, serial port and SD card.
// Tests set the inputs and read the outputs. Nothing changes by itself.
class SimulatedBoard
{
private:
	struct InterruptHandler
	{
		void (*handler)(void*);
		void* argument;
	};

	struct Ds18b20
	{
		float temperature;
		float converted;
		float readable;
	};

	uint32_t _time = 0;
	std::map<uint8_t, bool> _pullUps;
	std::map<uint8_t, int> _inputLevels;
	std::map<uint8_t, int> _outputLevels;
	std::map<uint8_t, int> _pwmValues;
	std::map<uint8_t, uint16_t> _analogValues;
	std::map<uint8_t, uint32_t> _milliVolts;
	std::map<uint8_t, InterruptHandler> _interruptHandlers;
	std::map<Ds18b20Address, Ds18b20> _ds18b20Sensors;
	std::map<uint8_t, Bme280Values> _bme280Sensors;

	Ds18b20& findDs18b20(const uint8_t* address);

public:
	// For tests: inputs
	void addTime(uint32_t milliseconds);
	void setLevel(uint8_t pin, int level);
	void setAnalog(uint8_t pin, uint16_t value);
	void setMilliVolts(uint8_t pin, uint32_t milliVolts);
	void setDs18b20(const Ds18b20Address& address, float temperature);
	void setBme280(uint8_t address, float temperature, float humidity, float pressure);
	void sendFallingEdges(uint8_t pin, uint16_t count);

	// For tests: outputs
	int getLevel(uint8_t pin);
	int getPwm(uint8_t pin);
	std::vector<I2cMessage> i2cMessages;
	uint32_t ds18b20Reads = 0;
	uint32_t bme280Reads = 0;
	uint32_t analogReads = 0;
	bool isRestarted = false;

	// Serial port
	std::string serialInput;
	std::string serialOutput;

	// SD card. Saving a file takes several steps, and the card can fail at any of them.
	std::map<std::string, std::string> files;
	bool isCardFull = false;
	bool isCardUnreadable = false;       // It stops answering in the middle of a file.
	int cardStepsBeforeFailure = -1;     // -1 means that no step fails.
	bool isCardFailurePermanent = false; // If false, only one step fails.
	uint32_t cardSteps = 0;
	bool changeFile(const std::string& path, const std::string& content);

	// For the replaced libraries
	bool isDs18b20Waiting = true;
	uint32_t getTime();
	void setPinMode(uint8_t pin, bool isOutput, bool isPullUp);
	void writeLevel(uint8_t pin, int level);
	int readLevel(uint8_t pin);
	void writePwm(uint8_t pin, int value);
	uint16_t readAnalog(uint8_t pin);
	uint32_t readMilliVolts(uint8_t pin);
	void setInterruptHandler(uint8_t pin, void (*handler)(void*), void* argument);
	void startDs18b20Conversion(const uint8_t* address);
	float readDs18b20(const uint8_t* address);
	const Bme280Values& getBme280(uint8_t address);
};

extern SimulatedBoard board;

#endif

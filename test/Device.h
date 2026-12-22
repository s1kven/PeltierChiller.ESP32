#pragma once

#ifndef _Device_
#define _Device_

#include <ArduinoJson.h>
#include <string>
#include "BaseConfiguration.h"
#include "SimulatedBoard.h"

// The firmware running on the simulated board. main.cpp is not part of the tests, so this class
// does what its tasks do.
class Device
{
private:
	uint32_t _timeSincePwmUpdate = 0;

	void createServices();
	void deleteServices();
	void clearPidValues();
	void setDefaultInputs();

	DynamicJsonDocument readReply(const std::string& reply);

public:
	// Call it in setUp(): a new device that is switched off. The room is 25 °C with 50 % humidity,
	// the cold circuit 21 °C, the hot circuit 29 °C, and the PC is off.
	void reset();

	// Switches the device on with this file on the SD card. Fails the test if it is not valid.
	void powerOn(DynamicJsonDocument& configuration);

	// Switches the device on without a configuration.
	void powerOnWithoutConfiguration();

	// Reads the configuration from the SD card like at startup and returns the reported result.
	// It does not apply the configuration.
	DynamicJsonDocument readConfigurationFromCard();

	// Lets time pass on the device.
	void run(uint32_t milliseconds);

	// Sends a request to the serial port and returns the reply. The reply is null if there is none.
	DynamicJsonDocument send(const std::string& request);
	DynamicJsonDocument send(uint8_t requestType);
	DynamicJsonDocument send(uint8_t requestType, DynamicJsonDocument& configuration);

	// Sends one status message with this response type (1 or 2) and returns it. Let time pass between
	// two messages of type 2, because the speed is measured from one to the next.
	DynamicJsonDocument getStatus(uint8_t responseType);

	void setRoomTemperature(float temperature);
	void setPcVoltage(float volts);
	void pressPowerButton(uint32_t milliseconds);

	bool isChillerOn();
	bool isPowerSignalOn();
	int getPotentiometerValue();
	std::string getFile();
};

extern Device device;

#endif

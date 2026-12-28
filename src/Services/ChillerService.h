#pragma once

#ifndef _ChillerService_
#define _ChillerService_ 

#include <Wire.h>
#include <LinkedList.h>
#include "TemperatureService.h"
#include "Models/Enums/ChillerState.cpp"
#include "Communication/Models/Configurations/PinsConfiguration.h"
#include "Communication/Models/Configurations/TimersConfiguration.h"
#include "Communication/Models/Configurations/ChillerConfiguration.h"
#include "Communication/Models/Configurations/Configuration.h"
#include "Models/Button.h"
#include "Models/Enums/ChillerType.cpp"

extern Services::TemperatureService* _temperatureService;

namespace Services
{
	class ChillerService
	{
	private:
		Models::Enums::ChillerType _chillerType;
		float _setTemperature;
		uint8_t _pcVoltagePin;
		float _vin = 0;
		float _voltmeterThreshold;
		uint32_t _voltmeterR1;
		uint32_t _voltmeterR2;
		bool _isDelayEnablingPc;

		uint32_t _sensorsRequestDelay;
		uint32_t _buttonMinPressTime;
		uint32_t _computePidDelay;

		uint16_t _potentiometerAddress;
		uint16_t _maxPotentiometerValue;
		uint16_t _minPotentiometerValue;
		float _kp;
		float _ki;
		float _kd;
		float _dt;
		float _pidRatio;
		float _minIntegral;
		float _maxIntegral;

		uint8_t _powerButtonPin;
		uint8_t _chillerPsSignalPin;
		uint8_t _chillerSignalPin;
		uint8_t _powerSignalPin;

		Communication::Models::Configurations::Configuration* _configuration;
		Models::Enums::ChillerState _state;
		Models::Button* _powerButton;

		bool _powerSignalFlag = false;
		uint32_t _powerSignalTimer = 0;
		uint32_t _oldPowerSignalTimer = 0;

		uint32_t _chillerLoadTimer = 0;
		int16_t _varResistorValue;
		uint8_t _chillerLoadPercentage = 0;
		bool _isWaitingForSensors = false;
		uint32_t _sensorsWaitTimer = 0;
		uint32_t _startWaitTimer = 0;
		// A shorter time above the threshold is a disturbance.
		const uint32_t _minPcOnTime = 1000;
		bool _isPcOnBeforeStart = false;
		uint32_t _pcOnTimer = 0;
		float _integral = 0;
		float _prevErr = 0;

		void initConfiguration(); 
		void handlePcVoltage();
		void manageChillerLoad();
		void setChillerLoad(int16_t varResistorValue);
		float getTargetTemperature();
		bool areSensorsMeasured();
		bool isTargetTemperatureReached();
		int computePID(float _currentT, float _targetT, float _kp, float _ki, float _kd, float _dt);
		void handleChillerState(float pcVoltage);
		void handlePowerButton();
		void setPotentiometerValue(uint16_t address, uint16_t value);

	protected:

	public:

		ChillerService(Communication::Models::Configurations::Configuration* configuration);

		void manageChiller();
		uint8_t getChillerLoadPercentage();
		void clear();
	};
}
#endif
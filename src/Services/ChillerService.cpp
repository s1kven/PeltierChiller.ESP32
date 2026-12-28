#include "ChillerService.h"

Services::ChillerService::ChillerService(Communication::Models::Configurations::Configuration* configuration)
{
	_state = Models::Enums::ChillerState::off;
	_configuration = configuration;

	initConfiguration();

	_varResistorValue = _maxPotentiometerValue;

	pinMode(_powerButtonPin, INPUT_PULLUP);
	pinMode(_chillerPsSignalPin, OUTPUT);
	pinMode(_chillerSignalPin, OUTPUT);
	pinMode(_powerSignalPin, OUTPUT);

	_powerButton = new Models::Button(_powerButtonPin, "POWER");
	_powerButton->setLastPressTime(0);
}

void Services::ChillerService::manageChiller()
{
	handlePcVoltage();
	handlePowerButton();
	manageChillerLoad();
	_temperatureService->requestSensors(_sensorsRequestDelay);
	handleChillerState(_vin);
}

uint8_t Services::ChillerService::getChillerLoadPercentage()
{
	return _chillerLoadPercentage;
}

void Services::ChillerService::clear()
{
	delete _powerButton;
}

void Services::ChillerService::initConfiguration()
{
	_chillerType = _configuration->getChillerType();
	_setTemperature = _configuration->getTargetCircuitTemperature();

	Communication::Models::Configurations::PinsConfiguration* pinsConfiguration = _configuration->getPinsConfiguration();
	_powerButtonPin = pinsConfiguration->getPowerButton();
	_chillerPsSignalPin = pinsConfiguration->getChillerPsSignal();
	_chillerSignalPin = pinsConfiguration->getChillerSignal();
	_powerSignalPin = pinsConfiguration->getPowerSignal();
	_pcVoltagePin = pinsConfiguration->getPcVoltage();

	_voltmeterThreshold = _configuration->getVoltmeterThreshold();
	_voltmeterR1 = _configuration->getVoltmeterR1();
	_voltmeterR2 = _configuration->getVoltmeterR2();
	_isDelayEnablingPc = _configuration->getIsDelayEnablingPc();

	Communication::Models::Configurations::TimersConfiguration* timersConfiguration = _configuration->getTimersConfiguration();
	_sensorsRequestDelay = timersConfiguration->getTemperatureSensorsRequestDelay();
	_buttonMinPressTime = timersConfiguration->getButtonMinPressTime();

	Communication::Models::Configurations::ChillerConfiguration* chillerConfiguration = _configuration->getChillerConfiguration();
	_computePidDelay = chillerConfiguration->getComputePidDelay();
	_potentiometerAddress = chillerConfiguration->getPotentiometerAddress();
	_maxPotentiometerValue = chillerConfiguration->getMaxPotentiometerValue();
	_minPotentiometerValue = chillerConfiguration->getMinPotentiometerValue();
	_kp = chillerConfiguration->getKp();
	_ki = chillerConfiguration->getKi();
	_kd = chillerConfiguration->getKd();
	_dt = chillerConfiguration->getDt();
	_pidRatio = chillerConfiguration->getPidRatio();
	_minIntegral = chillerConfiguration->getMinIntegral();
	_maxIntegral = chillerConfiguration->getMaxIntegral();
}

void Services::ChillerService::handlePcVoltage()
{    
	_vin = ((float)analogReadMilliVolts(_pcVoltagePin) / 1000.0) / (float(_voltmeterR2) / (float(_voltmeterR1) + float(_voltmeterR2)));
}

void Services::ChillerService::handlePowerButton()
{
	bool wasPressed = _powerButton->getState();
	bool isPressed = !digitalRead(_powerButton->getSignalPin());
	uint32_t time = millis();
	_powerButton->setState(isPressed);

	if (isPressed)
	{
		if (!wasPressed && !_powerButton->getFlag())
		{
			_powerButton->setLastPressTime(time);
		}
		// Anything shorter is contact bounce or interference. The time until the release is not used
		// for this check, because reading the sensors can delay the next round by more than 100 ms.
		if (time - _powerButton->getLastPressTime() >= _buttonMinPressTime)
		{
			_powerButton->setFlag(true);
		}
	}
	else if (_powerButton->getFlag())
	{
		if (wasPressed)
		{
			_powerButton->setLastTime(time);
		}
		else
		{
			// Released in two rounds in a row, so it is not a disturbance while the button is held.
			_powerButton->setFlag(false);
			_powerButton->setLastPressMillis(_powerButton->getLastTime() - _powerButton->getLastPressTime());
		}
	}
}

void Services::ChillerService::setPotentiometerValue(uint16_t address, uint16_t value)
{
	Wire.beginTransmission(address);
	Wire.write(byte(0x00));
	Wire.write(value);
	Wire.endTransmission();
}

void Services::ChillerService::manageChillerLoad()
{
	if (millis() - _chillerLoadTimer >= _computePidDelay)
	{
		if (_state == Models::Enums::ChillerState::enabling)
		{
			// _chillerLoadTimer stays as it is, so the first calculation after this state is not delayed.
			setChillerLoad(_maxPotentiometerValue);
		}
		else if (areSensorsMeasured())
		{
			float coldT = _temperatureService->getTemperatureForSpecificTarget(Models::Enums::TemperatureSensorTarget::coldCircuit);
			setChillerLoad(computePID(coldT, getTargetTemperature(),
				_kp, _ki, _kd, _dt) + _pidRatio);
			_chillerLoadTimer = millis();
			_isWaitingForSensors = false;
		}
		else if (!_isWaitingForSensors)
		{
			_isWaitingForSensors = true;
			_sensorsWaitTimer = millis();
		}
		else if (millis() - _sensorsWaitTimer >= _computePidDelay)
		{
			// Without control, too much cooling can cause condensation.
			setChillerLoad(_minPotentiometerValue);
			_sensorsWaitTimer = millis();
		}
	}
}

void Services::ChillerService::setChillerLoad(int16_t varResistorValue)
{
	_varResistorValue = varResistorValue;
	if (_varResistorValue > _maxPotentiometerValue)
	{
		_varResistorValue = _maxPotentiometerValue;
	}
	else if (_varResistorValue < _minPotentiometerValue)
	{
		_varResistorValue = _minPotentiometerValue;
	}
	_chillerLoadPercentage = ((float)_varResistorValue / (float)_maxPotentiometerValue) * 100.0;
	setPotentiometerValue(_potentiometerAddress, _varResistorValue);
}

float Services::ChillerService::getTargetTemperature()
{
	switch (_chillerType)
	{
	case ChillerType::deltaTemperature:
		return _temperatureService->
			getTemperatureForSpecificTarget(Models::Enums::TemperatureSensorTarget::room) + _setTemperature;
	case ChillerType::dewPointTemperature:
		return _temperatureService->
			getDewPointTemperature(Models::Enums::TemperatureSensorTarget::room) + _setTemperature;
	default:
		return _setTemperature;
	}
}

// The cold circuit and target temperatures mean nothing while this is false.
bool Services::ChillerService::areSensorsMeasured()
{
	bool isRoomNeeded = _chillerType == ChillerType::deltaTemperature || _chillerType == ChillerType::dewPointTemperature;
	// There is no dew point when the humidity reading failed and is 0.
	return _temperatureService->isMeasured(Models::Enums::TemperatureSensorTarget::coldCircuit) &&
		(!isRoomNeeded || _temperatureService->isMeasured(Models::Enums::TemperatureSensorTarget::room)) &&
		!isnan(getTargetTemperature());
}

bool Services::ChillerService::isTargetTemperatureReached()
{
	return areSensorsMeasured() &&
		_temperatureService->getTemperatureForSpecificTarget(Models::Enums::TemperatureSensorTarget::coldCircuit) <=
		getTargetTemperature();
}

int Services::ChillerService::computePID(float _currentT, float _targetT, float _kp, float _ki, float _kd, float _dt)
{
	float errT = _targetT - _currentT;
	_integral += errT * _dt;
	if (_integral > _maxIntegral)
	{
		_integral = _maxIntegral;
	}
	else if (_integral < _minIntegral)
	{
		_integral = _minIntegral;
	}
	float D = (errT - _prevErr) / _dt;
	_prevErr = errT;
	return (errT * _kp + _integral * _ki + D * _kd);
}

void Services::ChillerService::handleChillerState(float pcVoltage)
{
	if (pcVoltage < _voltmeterThreshold && _state != Models::Enums::ChillerState::enabling)
	{
		_state = Models::Enums::ChillerState::off;
	}
	else if (pcVoltage > _voltmeterThreshold &&
		_state != Models::Enums::ChillerState::enabling && _state != Models::Enums::ChillerState::disabling)
	{
		_state = Models::Enums::ChillerState::temperatureMaintaining;
	}

	switch (_state)
	{
	case Models::Enums::ChillerState::off:
		if (_powerButton->getLastPressMillis() > 0)
		{
			_state = Models::Enums::ChillerState::enabling;
			_startWaitTimer = millis();
			_isPcOnBeforeStart = false;
		}
		else
		{
			digitalWrite(_chillerPsSignalPin, LOW);
			digitalWrite(_chillerSignalPin, LOW);
		}
		break;

	case Models::Enums::ChillerState::enabling:
	{
		digitalWrite(_chillerPsSignalPin, HIGH);
		digitalWrite(_chillerSignalPin, HIGH);
		// A press that is being passed on is always finished, whatever the temperature does.
		bool isPressStarted = _powerSignalTimer != _oldPowerSignalTimer;
		// The PC was turned on in another way, so the waiting press would turn it off.
		bool isPcOnBeforeStart = _isDelayEnablingPc && !isPressStarted && pcVoltage > _voltmeterThreshold;
		if (isPcOnBeforeStart && !_isPcOnBeforeStart)
		{
			_pcOnTimer = millis();
		}
		_isPcOnBeforeStart = isPcOnBeforeStart;
		if (isPcOnBeforeStart && millis() - _pcOnTimer >= _minPcOnTime)
		{
			_powerButton->setLastPressMillis(0);
			_state = Models::Enums::ChillerState::temperatureMaintaining;
			break;
		}
		if (!_isDelayEnablingPc || isPressStarted || areSensorsMeasured())
		{
			_startWaitTimer = millis();
		}
		// A DS18B20 has its first measurement only at the second reading.
		else if (millis() - _startWaitTimer >= _computePidDelay + 2 * _sensorsRequestDelay)
		{
			// Without heat from the PC, cooling without a measurement can cause condensation.
			setChillerLoad(_minPotentiometerValue);
			_powerButton->setLastPressMillis(0);
			_state = Models::Enums::ChillerState::off;
			break;
		}
		if (_powerButton->getLastPressMillis() > 0 && !isPcOnBeforeStart &&
			(!_isDelayEnablingPc || isPressStarted || isTargetTemperatureReached()))
		{
			digitalWrite(_powerSignalPin, HIGH);
			if (_powerSignalTimer == _oldPowerSignalTimer)
			{
				_powerSignalTimer = millis();
			}
			if (_powerSignalFlag)
			{
				digitalWrite(_powerSignalPin, LOW);
				_powerSignalTimer = millis();
				_oldPowerSignalTimer = _powerSignalTimer;
				_powerButton->setLastPressMillis(0);
				_powerSignalFlag = false;
				_state = Models::Enums::ChillerState::temperatureMaintaining;
			}
			else if (millis() - _powerButton->getLastPressMillis() >= _powerSignalTimer)
			{
				_powerSignalFlag = true;
			}
		}
		break;
	}

	case Models::Enums::ChillerState::temperatureMaintaining:

		digitalWrite(_chillerPsSignalPin, HIGH);
		digitalWrite(_chillerSignalPin, HIGH);
		if (_powerButton->getLastPressMillis() != 0)
		{
			_state = Models::Enums::ChillerState::disabling;
		}
		break;
	case Models::Enums::ChillerState::disabling:

		if (_powerButton->getLastPressMillis() > 0)
		{
			digitalWrite(_powerSignalPin, HIGH);
			if (_powerSignalTimer == _oldPowerSignalTimer)
			{
				_powerSignalTimer = millis();
			}
			if (_powerSignalFlag)
			{
				_powerSignalTimer = millis();
				_oldPowerSignalTimer = _powerSignalTimer;
				_powerButton->setLastPressMillis(0);
				_powerSignalFlag = false;
			}
			else if (millis() - _powerButton->getLastPressMillis() >= _powerSignalTimer)
			{
				_powerSignalFlag = true;
			}
		}
		else
		{
			digitalWrite(_powerSignalPin, LOW);
		}
		break;

	default:
		break;
	}
}
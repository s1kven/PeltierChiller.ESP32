#pragma once

#ifndef _TemperatureService_
#define _TemperatureService_ 

#include <LinkedList.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include "Models/TemperatureSensors/BaseSensor.h"
#include "Models/TemperatureSensors/DS18B20.h"
#include "Models/TemperatureSensors/BME280.h"
#include "Models/TemperatureSensors/NTC.h"
#include "Communication/Models/Configurations/TemperatureSensors/TemperatureSensorsConfiguration.h"

namespace Services
{
	class TemperatureService
	{
	private:

		float const a = 17.27;
		float const b = 237.7;
		uint8_t _temperaturePrecision;

		OneWire* _oneWire;
		DallasTemperature* _dallasSensors;
		uint8_t _dallasTemperatureSensorsPin;
		LinkedList<Models::TemperatureSensors::BaseSensor*>* _temperatureSensors;
		uint32_t _sensorsRequestTimer = 0;
		bool _areSensorsRead = false;

		Communication::Models::Configurations::TemperatureSensors::TemperatureSensorsConfiguration* _configuration;

		void dallasInit();
		void initConfiguration();
		bool isSensorMeasured(Models::TemperatureSensors::BaseSensor* sensor);

	public:

		TemperatureService(Communication::Models::Configurations::TemperatureSensors::TemperatureSensorsConfiguration* configuration);
		float getTemperatureForSpecificTarget(Models::Enums::TemperatureSensorTarget);
		float getHumidityForSpecificTarget(Models::Enums::TemperatureSensorTarget);
		float getPressureForSpecificTarget(Models::Enums::TemperatureSensorTarget);
		float getDewPointTemperature(Models::Enums::TemperatureSensorTarget);
		// False until every sensor of the target has a measured value, and while one is not connected.
		// The temperature of the target means nothing then.
		bool isMeasured(Models::Enums::TemperatureSensorTarget);
		float getSensorTemperature(uint8_t);
		String getSensorTarget(uint8_t);
		const char* getTemperatureSensorTargetName(Models::Enums::TemperatureSensorTarget);
		void requestSensors(uint16_t _sensorsRequestDelay);
		LinkedList<Models::TemperatureSensors::BaseSensor*>* getTemperatureSensors();

		void clear();
	};
}
#endif
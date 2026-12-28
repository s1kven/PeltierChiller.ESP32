#pragma once

#ifndef _ConfigurationService_
#define _ConfigurationService_ 

#include "Communication/Models/Configurations/Configuration.h"
#include "FileService.h"
#include "JsonService.h"
#include "Models/Enums/ChillerType.cpp"
#include "Models/Enums/TemperatureSensorTarget.cpp"
#include "Communication/Models/Configurations/TemperatureSensors/Bme280Configuration.h"
#include "Communication/Models/Configurations/TemperatureSensors/Ds18b20Configuration.h"
#include "Communication/Models/Configurations/TemperatureSensors/NtcConfiguration.h"
#include "Communication/Models/Responses/Response.h"
#include "Communication/Enums/ResponseType.cpp"
#include "ChillerService.h"
#include "PwmService.h"
#include "TemperatureService.h"
#include "WifiService.h"
#include "TimeService.h"
#include "LogService.h"

namespace Services
{
	class JsonService;
}

extern Services::JsonService* _jsonService;
extern Services::FileService* _fileService;
extern uint16_t _communicationDelay;
extern Services::TemperatureService* _temperatureService;
extern Services::ChillerService* _chillerService;
extern Services::PwmService* _pwmService;
extern Services::WifiService* _wifiService;
extern Services::TimeService* _timeService;
extern Services::LogService* _logService;
extern uint64_t _initMillis;

namespace Services
{
	class ConfigurationService
	{
	private:
	
		const char* _configPath = "/Configuration.json";
		// The previous configuration during a save. The name needs only one directory entry on the card,
		// so a power loss cannot leave a part of it.
		const char* _backupPath = "/CONFIG.BAK";

		bool _isChangeConfiguration = false;
		bool _isInit = false;
		bool _isMainConfigInit = false;

		String _emptySensorsListError = "Failed to configure chiller. Empty temperature sensors list! Add at least one sensor to cold circuit.";
		String _noColdCircuitSensorsError = "Failed to configure chiller. No temperature sensor was found for the cold circuit.";
		String _noRoomSensorsError = "Failed to configure chiller. No temperature sensor was found for the room. To use delta temperature chiller type (ChillerType: 2), you need to connect at least one room sensor.";
		String _noBmeSensorsError = "Failed to configure chiller. No BME280 temperature sensor was found for the room. To use dew point chiller type (ChillerType: 3), you need to connect at least one room BME280 sensor.";

		Communication::Models::Configurations::Configuration* _currentConfiguration;
		Communication::Models::Configurations::Configuration* _currentTempConfiguration;

		String readStoredConfiguration();
		Communication::Models::Responses::Response* validateConfiguration(Communication::Models::Configurations::Configuration* configuration, String content);
		bool isSensorsAvailable(Communication::Models::Configurations::Configuration* configuration, Models::Enums::TemperatureSensorTarget target);
		bool anyBmeTargetToRoom(Communication::Models::Configurations::TemperatureSensors::Bme280ListConfiguration* bme280ListConfiguration);
		void initConfiguration(Communication::Models::Configurations::Configuration* configuration);
		void clearConfiguration(Communication::Models::Configurations::Configuration* configuration);

	public:

		ConfigurationService();

		// If it returns false, the card still has the previous configuration.
		bool saveConfiguration(const String& content);

		Communication::Models::Responses::Response* readConfigurationFromSd();

		Communication::Models::Configurations::Configuration* getSdConfiguration();
		Communication::Models::Configurations::Configuration* getConfiguration();

		void changeConfiguration(Communication::Models::Configurations::Configuration* newConfiguration);
		void resetTempConfiguration();

		void initConfiguration();
		void initTempConfiguration();

		bool isChangeConfiguration();
		bool isInit();
		bool isMainConfigInit();
	};
}
#endif
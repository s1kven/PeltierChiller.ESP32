#include <Arduino.h>
#include <unity.h>
#include "Communication/Models/Responses/ResponsesData/GetPwmItemsData.h"
#include "Communication/Models/Responses/ResponsesData/GetTemperatureSensorsData.h"
#include "Communication/Services/SerialCommunicationService.h"
#include "Device.h"
#include "Services/ConfigurationService.h"
#include "Services/RequestService.h"

// The global variables of main.cpp
uint16_t _communicationDelay;
uint64_t _initMillis = 0;
Services::TemperatureService* _temperatureService;
Services::ChillerService* _chillerService;
Services::JsonService* _jsonService;
Communication::Services::CommunicationService* _communicationService;
Services::FileService* _fileService;
Services::ConfigurationService* _configurationService;
Services::PwmService* _pwmService;
Services::RequestService* _requestService;
Services::WifiService* _wifiService;
Services::TimeService* _timeService;
Services::LogService* _logService;

Device device;

static const uint32_t CHILLER_TASK_DELAY = 10;
static const char* CONFIGURATION_FILE = "/Configuration.json";

void Device::createServices()
{
	_communicationService = new Communication::Services::SerialCommunicationService(460800);
	_communicationService->init();
	_requestService = new Services::RequestService();
	_fileService = new Services::FileService();
	_jsonService = new Services::JsonService();
	_configurationService = new Services::ConfigurationService();
}

void Device::deleteServices()
{
	if (_temperatureService != nullptr)
	{
		_temperatureService->clear();
		_pwmService->clear();
		_chillerService->clear();
	}
	delete _temperatureService;
	delete _pwmService;
	delete _chillerService;
	delete _wifiService;
	delete _timeService;
	delete _logService;
	_temperatureService = nullptr;
	_pwmService = nullptr;
	_chillerService = nullptr;
	_wifiService = nullptr;
	_timeService = nullptr;
	_logService = nullptr;

	delete static_cast<Communication::Services::SerialCommunicationService*>(_communicationService);
	delete _requestService;
	delete _fileService;
	delete _jsonService;
	delete _configurationService;
	_communicationService = nullptr;
	_requestService = nullptr;
	_fileService = nullptr;
	_jsonService = nullptr;
	_configurationService = nullptr;
}

// ChillerService::computePID keeps the integral and the previous error in static variables, so
// they survive a new start. Two calculations with an integral limit of 0 and no error clear
// them. Remove this when bug #11 is fixed.
void Device::clearPidValues()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["ChillerSettings"]["MinIntegral"] = 0;
	configuration["Data"]["ChillerSettings"]["MaxIntegral"] = 0;
	powerOn(configuration);
	run(12000);
}

void Device::setDefaultInputs()
{
	board = SimulatedBoard();
	setRoomTemperature(25);
	board.setDs18b20(COLD_SENSOR, 21);
	board.setDs18b20(HOT_SENSOR, 29);
	setPcVoltage(0);
}

void Device::reset()
{
	setDefaultInputs();
	clearPidValues();
	setDefaultInputs();
}

void Device::powerOnWithoutConfiguration()
{
	deleteServices();
	createServices();
	_timeSincePwmUpdate = 0;
}

DynamicJsonDocument Device::readConfigurationFromCard()
{
	board.serialOutput.clear();
	_communicationService->sendResponse(_configurationService->readConfigurationFromSd());
	return readReply(board.serialOutput);
}

void Device::powerOn(DynamicJsonDocument& configuration)
{
	powerOnWithoutConfiguration();

	String content;
	serializeJson(configuration, content);
	board.files[CONFIGURATION_FILE] = content.c_str();

	DynamicJsonDocument result = readConfigurationFromCard();
	TEST_ASSERT_TRUE_MESSAGE(result["Success"], "The configuration of the test is not valid");
	_configurationService->initConfiguration();
}

void Device::run(uint32_t milliseconds)
{
	for (uint32_t time = 0; time < milliseconds; time += CHILLER_TASK_DELAY)
	{
		board.addTime(CHILLER_TASK_DELAY);
		_chillerService->manageChiller();

		_timeSincePwmUpdate += CHILLER_TASK_DELAY;
		if (_timeSincePwmUpdate >= _pwmService->getUpdatePwmDelay())
		{
			_timeSincePwmUpdate = 0;
			_pwmService->handlePwms(_chillerService->getChillerLoadPercentage());
		}
	}
}

DynamicJsonDocument Device::readReply(const std::string& reply)
{
	DynamicJsonDocument document(32768);
	if (!reply.empty())
	{
		TEST_ASSERT_TRUE_MESSAGE(deserializeJson(document, reply.c_str()) == DeserializationError::Ok,
			"The device did not send valid JSON");
	}
	return document;
}

DynamicJsonDocument Device::send(const std::string& request)
{
	board.serialOutput.clear();
	board.serialInput = request;
	_requestService->handleRequest(_communicationService->readRequest());
	return readReply(board.serialOutput);
}

DynamicJsonDocument Device::send(uint8_t requestType)
{
	return send("{ \"RequestType\": " + std::to_string(requestType) + " }");
}

DynamicJsonDocument Device::send(uint8_t requestType, DynamicJsonDocument& configuration)
{
	DynamicJsonDocument request = configuration;
	request["RequestType"] = requestType;
	String content;
	serializeJson(request, content);
	return send(content.c_str());
}

DynamicJsonDocument Device::getStatus(uint8_t responseType)
{
	using namespace Communication::Models::Responses;

	Communication::Enums::ResponseType type = static_cast<Communication::Enums::ResponseType>(responseType);
	ResponsesData::BaseResponseData* data;
	if (type == Communication::Enums::ResponseType::temperatureSensors)
	{
		data = new ResponsesData::GetTemperatureSensorsData(_temperatureService->getTemperatureSensors());
	}
	else
	{
		data = new ResponsesData::GetPwmItemsData(_pwmService->getPwmItems());
	}
	board.serialOutput.clear();
	_communicationService->sendResponse(new Response(type, data));
	return readReply(board.serialOutput);
}

void Device::setRoomTemperature(float temperature)
{
	board.setDs18b20(ROOM_SENSOR, temperature);
	board.setBme280(BME280_ADDRESS, temperature, 50, 101325);
}

// The voltage before the divider of the base configuration
void Device::setPcVoltage(float volts)
{
	board.setMilliVolts(PC_VOLTAGE_PIN, lround(volts * 1000 * 150 / 1150));
}

void Device::pressPowerButton(uint32_t milliseconds)
{
	board.setLevel(POWER_BUTTON_PIN, LOW);
	run(milliseconds);
	board.setLevel(POWER_BUTTON_PIN, HIGH);
	run(CHILLER_TASK_DELAY);
}

bool Device::isChillerOn()
{
	int level = board.getLevel(CHILLER_PIN);
	TEST_ASSERT_EQUAL_MESSAGE(level, board.getLevel(CHILLER_PS_PIN),
		"ChillerSignal and ChillerPsSignal are different");
	return level == HIGH;
}

bool Device::isPowerSignalOn()
{
	return board.getLevel(POWER_SIGNAL_PIN) == HIGH;
}

// The last value written to register 0 of the potentiometer
int Device::getPotentiometerValue()
{
	TEST_ASSERT_FALSE_MESSAGE(board.i2cMessages.empty(), "Nothing was written to the potentiometer");
	const I2cMessage& message = board.i2cMessages.back();
	TEST_ASSERT_EQUAL(POTENTIOMETER_ADDRESS, message.address);
	TEST_ASSERT_EQUAL(2, message.bytes.size());
	TEST_ASSERT_EQUAL(0, message.bytes[0]);
	return message.bytes[1];
}

std::string Device::getFile()
{
	return board.files[CONFIGURATION_FILE];
}

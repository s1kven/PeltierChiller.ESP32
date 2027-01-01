// Tests for openspec/specs/configuration/spec.md

#include <Arduino.h>
#include <fstream>
#include <sstream>
#include <unity.h>
#include "Device.h"
#include "JsonComparison.h"

void setUp()
{
	device.reset();
}

void tearDown()
{
}

static void writeFile(DynamicJsonDocument& configuration)
{
	String content;
	serializeJson(configuration, content);
	board.files["/Configuration.json"] = content.c_str();
}

static DynamicJsonDocument readFile()
{
	DynamicJsonDocument file(32768);
	deserializeJson(file, device.getFile().c_str());
	return file;
}

static DynamicJsonDocument getFixedTemperatureConfiguration()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["ChillerType"] = 1;
	configuration["Data"]["TargetTemperature"] = 21;
	return configuration;
}

// Requirement: Configuration file

void configurationFile_isRead()
{
	board.setDs18b20(COLD_SENSOR, 15);
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["ChillerType"] = 1;
	configuration["Data"]["TargetTemperature"] = 15;
	configuration["Data"]["ChillerSettings"]["PidRatio"] = 77;
	device.powerOn(configuration);
	device.run(6000);
	TEST_ASSERT_EQUAL(77, device.getPotentiometerValue());
}

void configurationFile_differentRequestType()
{
	device.powerOnWithoutConfiguration();
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["RequestType"] = 53;
	writeFile(configuration);

	DynamicJsonDocument result = device.readConfigurationFromCard();

	TEST_ASSERT_EQUAL(100, result["ResponseType"].as<int>());
	TEST_ASSERT_FALSE(result["Success"].as<bool>());
}

// The example that users copy to their SD card: every key must be known to the firmware.
void configurationFile_exampleIsReadCompletely()
{
	std::ifstream file("Configuration.json");
	TEST_ASSERT_TRUE_MESSAGE(file.is_open(), "Run the tests from the root folder of the project");
	std::stringstream content;
	content << file.rdbuf();
	DynamicJsonDocument example(32768);
	TEST_ASSERT_TRUE(deserializeJson(example, content.str().c_str()) == DeserializationError::Ok);

	device.powerOn(example);
	DynamicJsonDocument reply = device.send(21);

	assertContainsJson(example["Data"], reply["Data"]);
}

// Requirement: Missing and unknown keys

void missingKeys_sensorTypeIsNotUsed()
{
	DynamicJsonDocument configuration = getFixedTemperatureConfiguration();
	JsonObject sensors = configuration["Data"]["TemperatureSensors"];
	sensors.remove("BME280");
	device.powerOn(configuration);
	device.run(6000);
	TEST_ASSERT_EQUAL(45, device.getPotentiometerValue());
	TEST_ASSERT_EQUAL(3, device.getStatus(1)["Data"]["TemperatureSensors"].size());

	device.reset();
	board.setBme280(BME280_ADDRESS, 21, 50, 101325);
	configuration = getFixedTemperatureConfiguration();
	sensors = configuration["Data"]["TemperatureSensors"];
	sensors.remove("DS18B20");
	sensors["BME280"]["Items"][0]["Target"] = 3;
	device.powerOn(configuration);
	device.run(6000);
	TEST_ASSERT_EQUAL(45, device.getPotentiometerValue());
	TEST_ASSERT_EQUAL(1, device.getStatus(1)["Data"]["TemperatureSensors"].size());
}

void missingKeys_boolean()
{
	board.setDs18b20(COLD_SENSOR, 25);
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"].remove("StartupPcAfterFeatTargetTemperature");
	device.powerOn(configuration);
	device.run(6000);

	device.pressPowerButton(1000);
	device.run(100);

	TEST_ASSERT_TRUE(device.isPowerSignalOn());
}

void missingKeys_fileIsRewritten()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	device.powerOn(configuration);

	configuration["Data"].remove("VoltmeterThreshold");
	configuration["Data"].remove("StartupPcAfterFeatTargetTemperature");
	configuration["Data"]["Wifi"].remove("Password");
	configuration["Data"]["Unknown"] = 5;
	configuration["Data"]["Timers"]["Unknown"] = "text";
	device.send(51, configuration);

	DynamicJsonDocument file = readFile();
	JsonObject data = file["Data"];
	TEST_ASSERT_TRUE(data.containsKey("VoltmeterThreshold"));
	TEST_ASSERT_EQUAL_FLOAT(0, data["VoltmeterThreshold"]);
	TEST_ASSERT_TRUE(data["StartupPcAfterFeatTargetTemperature"].is<bool>());
	TEST_ASSERT_FALSE(data["StartupPcAfterFeatTargetTemperature"].as<bool>());
	TEST_ASSERT_EQUAL_STRING("null", data["Wifi"]["Password"]);
	TEST_ASSERT_FALSE(data.containsKey("Unknown"));
	TEST_ASSERT_FALSE(data["Timers"].containsKey("Unknown"));
}

// Requirement: Validation

static void assertRejected(DynamicJsonDocument& configuration, const char* error)
{
	device.powerOnWithoutConfiguration();
	writeFile(configuration);
	DynamicJsonDocument result = device.readConfigurationFromCard();
	TEST_ASSERT_FALSE(result["Success"].as<bool>());
	std::string message = result["ErrorMessage"].as<const char*>();
	TEST_ASSERT_EQUAL_STRING(error, message.substr(0, strlen(error)).c_str());
}

static void setTarget(DynamicJsonDocument& configuration, const char* type, uint8_t index, uint8_t target)
{
	configuration["Data"]["TemperatureSensors"][type]["Items"][index]["Target"] = target;
}

void validation_noSensors()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"].remove("TemperatureSensors");
	assertRejected(configuration, "Failed to configure chiller. Empty temperature sensors list!");
}

void validation_noColdCircuitSensor()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	setTarget(configuration, "DS18B20", 1, 2);
	assertRejected(configuration,
		"Failed to configure chiller. No temperature sensor was found for the cold circuit.");
}

void validation_roomDifferenceWithoutRoomSensor()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["ChillerType"] = 2;
	setTarget(configuration, "DS18B20", 0, 2);
	setTarget(configuration, "BME280", 0, 2);
	assertRejected(configuration,
		"Failed to configure chiller. No temperature sensor was found for the room.");
}

void validation_dewPointWithoutRoomBme280()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["ChillerType"] = 3;
	setTarget(configuration, "BME280", 0, 2);
	assertRejected(configuration,
		"Failed to configure chiller. No BME280 temperature sensor was found for the room.");
}

void validation_onlyNeededSensorsAreChecked()
{
	// A fixed temperature needs only the cold circuit sensor.
	DynamicJsonDocument configuration = getFixedTemperatureConfiguration();
	setTarget(configuration, "DS18B20", 0, 0);
	setTarget(configuration, "BME280", 0, 0);
	device.powerOn(configuration);
	device.run(6000);
	TEST_ASSERT_EQUAL(45, device.getPotentiometerValue());
}

// Requirement: Start with a temporary configuration

void startWithTemporaryConfiguration_replacesMissingFile()
{
	device.powerOnWithoutConfiguration();
	DynamicJsonDocument configuration = getBaseConfiguration();

	TEST_ASSERT_TRUE(device.send(53, configuration)["Success"].as<bool>());
	device.setPcVoltage(12);
	device.run(100);

	TEST_ASSERT_TRUE(device.isChillerOn());
	TEST_ASSERT_FALSE(device.send(51, configuration)["Success"].as<bool>());
	TEST_ASSERT_FALSE(device.send(54)["Success"].as<bool>());
}

// Requirement: Applying a configuration

void applyingConfiguration_pcIsRunning()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	device.powerOn(configuration);
	device.setPcVoltage(12);
	device.run(6000);
	TEST_ASSERT_TRUE(device.isChillerOn());

	device.send(53, configuration);
	TEST_ASSERT_TRUE(device.isChillerOn());
	TEST_ASSERT_EQUAL(0, board.getPwm(FAN_PWM_PIN));
	for (int i = 0; i < 100; i++)
	{
		device.run(10);
		TEST_ASSERT_TRUE(device.isChillerOn());
	}
}

void applyingConfiguration_pcStartIsPending()
{
	board.setDs18b20(COLD_SENSOR, 25);
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["StartupPcAfterFeatTargetTemperature"] = true;
	device.powerOn(configuration);
	device.run(6000);
	device.pressPowerButton(1000);
	device.run(1000);
	TEST_ASSERT_TRUE(device.isChillerOn());

	device.send(53, configuration);
	device.run(100);
	TEST_ASSERT_FALSE(device.isChillerOn());

	board.setDs18b20(COLD_SENSOR, 20);
	device.run(20000);
	TEST_ASSERT_FALSE(device.isChillerOn());
	TEST_ASSERT_FALSE(device.isPowerSignalOn());
}

int main()
{
	UNITY_BEGIN();
	RUN_TEST(configurationFile_isRead);
	RUN_TEST(configurationFile_differentRequestType);
	RUN_TEST(configurationFile_exampleIsReadCompletely);
	RUN_TEST(missingKeys_sensorTypeIsNotUsed);
	RUN_TEST(missingKeys_boolean);
	RUN_TEST(missingKeys_fileIsRewritten);
	RUN_TEST(validation_noSensors);
	RUN_TEST(validation_noColdCircuitSensor);
	RUN_TEST(validation_roomDifferenceWithoutRoomSensor);
	RUN_TEST(validation_dewPointWithoutRoomBme280);
	RUN_TEST(validation_onlyNeededSensorsAreChecked);
	RUN_TEST(startWithTemporaryConfiguration_replacesMissingFile);
	RUN_TEST(applyingConfiguration_pcIsRunning);
	RUN_TEST(applyingConfiguration_pcStartIsPending);
	return UNITY_END();
}

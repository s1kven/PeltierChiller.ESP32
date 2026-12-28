// Tests for openspec/specs/configuration/spec.md

#include <Arduino.h>
#include <fstream>
#include <sstream>
#include <unity.h>
#include "Device.h"
#include "JsonComparison.h"
#include "Services/ConfigurationService.h"

extern Services::ConfigurationService* _configurationService;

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

// Requirement: Saving keeps the previous configuration

static const char* BACKUP_FILE = "/CONFIG.BAK";
static const float PREVIOUS = -4;
static const float NEW = -8;
static const float NEXT = -6;

// More than a save needs
static const int CARD_STEPS = 8;

// The target temperature shows which configuration is used.
static DynamicJsonDocument getConfiguration(float targetTemperature)
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["TargetTemperature"] = targetTemperature;
	return configuration;
}

static void powerOnWithPreviousConfiguration()
{
	board = SimulatedBoard();
	DynamicJsonDocument configuration = getConfiguration(PREVIOUS);
	device.powerOn(configuration);
}

static bool save(float targetTemperature)
{
	DynamicJsonDocument configuration = getConfiguration(targetTemperature);
	return device.send(51, configuration)["Success"];
}

static void repairCard()
{
	board.isCardFull = false;
	board.isCardUnreadable = false;
	board.cardStepsBeforeFailure = -1;
}

// Starts the device with the files on the card and returns the target temperature it uses.
static float restart()
{
	repairCard();
	device.powerOnWithoutConfiguration();
	uint32_t cardSteps = board.cardSteps;
	DynamicJsonDocument report = device.readConfigurationFromCard();
	TEST_ASSERT_TRUE_MESSAGE(report["Success"], "The device does not start");
	TEST_ASSERT_EQUAL_MESSAGE(cardSteps, board.cardSteps, "The start has changed the card");
	_configurationService->initConfiguration();
	return device.send(21)["Data"]["TargetTemperature"];
}

static void saveWithPowerLoss(float targetTemperature, int stepsBeforePowerLoss)
{
	board.cardStepsBeforeFailure = stepsBeforePowerLoss;
	board.isCardFailurePermanent = true;
	save(targetTemperature);
}

static float getStoredTargetTemperature()
{
	DynamicJsonDocument reply = device.send(20);
	TEST_ASSERT_TRUE_MESSAGE(reply["Success"], "Request 20 does not return a configuration");
	return reply["Data"]["TargetTemperature"];
}

void savingKeepsThePreviousConfiguration_successfulSave()
{
	powerOnWithPreviousConfiguration();
	for (float targetTemperature : { NEW, NEXT })
	{
		TEST_ASSERT_TRUE(save(targetTemperature));

		TEST_ASSERT_EQUAL_FLOAT(targetTemperature, readFile()["Data"]["TargetTemperature"]);
		TEST_ASSERT_LESS_OR_EQUAL(1, board.files[BACKUP_FILE].length());
		TEST_ASSERT_EQUAL_FLOAT(targetTemperature, getStoredTargetTemperature());
		TEST_ASSERT_EQUAL_FLOAT(targetTemperature, restart());
	}
}

void savingKeepsThePreviousConfiguration_saveFails()
{
	for (bool isPermanent : { false, true })
	{
		int failedSaves = 0;
		for (int steps = 0; steps < CARD_STEPS; steps++)
		{
			powerOnWithPreviousConfiguration();
			board.cardStepsBeforeFailure = steps;
			board.isCardFailurePermanent = isPermanent;

			bool isSaved = save(NEW);

			failedSaves += isSaved ? 0 : 1;
			float expected = isSaved ? NEW : PREVIOUS;
			TEST_ASSERT_EQUAL_FLOAT(expected, getStoredTargetTemperature());
			TEST_ASSERT_EQUAL_FLOAT(PREVIOUS, device.send(21)["Data"]["TargetTemperature"]);
			TEST_ASSERT_EQUAL_FLOAT(expected, restart());
		}
		TEST_ASSERT_GREATER_THAN(0, failedSaves);
	}
}

void savingKeepsThePreviousConfiguration_cardIsFull()
{
	powerOnWithPreviousConfiguration();
	board.isCardFull = true;

	TEST_ASSERT_FALSE(save(NEW));

	TEST_ASSERT_EQUAL_FLOAT(PREVIOUS, getStoredTargetTemperature());
	TEST_ASSERT_EQUAL_FLOAT(PREVIOUS, restart());
}

void savingKeepsThePreviousConfiguration_cardCannotBeRead()
{
	powerOnWithPreviousConfiguration();
	board.isCardUnreadable = true;

	TEST_ASSERT_FALSE(save(NEW));

	TEST_ASSERT_EQUAL_FLOAT(PREVIOUS, restart());
}

void savingKeepsThePreviousConfiguration_powerIsLost()
{
	bool isPreviousUsed = false;
	bool isNewUsed = false;
	for (int steps = 0; steps < CARD_STEPS; steps++)
	{
		powerOnWithPreviousConfiguration();
		saveWithPowerLoss(NEW, steps);

		float used = restart();

		TEST_ASSERT_TRUE(used == PREVIOUS || used == NEW);
		TEST_ASSERT_FALSE_MESSAGE(isNewUsed && used == PREVIOUS, "More steps, but an older configuration");
		isPreviousUsed |= used == PREVIOUS;
		isNewUsed |= used == NEW;
		TEST_ASSERT_EQUAL_FLOAT(used, getStoredTargetTemperature());
	}
	TEST_ASSERT_TRUE(isPreviousUsed);
	TEST_ASSERT_TRUE(isNewUsed);
}

void savingKeepsThePreviousConfiguration_nextSave()
{
	for (int steps = 0; steps < CARD_STEPS; steps++)
	{
		// With and without a restart after the failed save
		for (bool isRestarted : { false, true })
		{
			powerOnWithPreviousConfiguration();
			saveWithPowerLoss(NEW, steps);
			repairCard();
			if (isRestarted)
			{
				restart();
			}

			TEST_ASSERT_TRUE(save(NEXT));

			TEST_ASSERT_EQUAL_FLOAT(NEXT, readFile()["Data"]["TargetTemperature"]);
			TEST_ASSERT_EQUAL_FLOAT(NEXT, restart());
		}
	}
}

void savingKeepsThePreviousConfiguration_powerIsLostAgain()
{
	for (int steps = 0; steps < CARD_STEPS; steps++)
	{
		for (int nextSteps = 0; nextSteps < CARD_STEPS; nextSteps++)
		{
			powerOnWithPreviousConfiguration();
			saveWithPowerLoss(NEW, steps);
			float used = restart();
			saveWithPowerLoss(NEXT, nextSteps);

			float usedNext = restart();

			TEST_ASSERT_TRUE(usedNext == used || usedNext == NEXT);
		}
	}
}

// Requirement: Reading after an unfinished save

// The number of steps after which the device needs the backup, or a number after which the backup
// and the new configuration are both complete
static int findSteps(bool isFileComplete)
{
	for (int steps = 0; steps < CARD_STEPS; steps++)
	{
		powerOnWithPreviousConfiguration();
		saveWithPowerLoss(NEW, steps);
		bool isBackupComplete = board.files[BACKUP_FILE].length() > 1;
		float stored = readFile()["Data"]["TargetTemperature"];
		if (isBackupComplete && stored == (isFileComplete ? NEW : 0))
		{
			return steps;
		}
	}
	TEST_FAIL_MESSAGE("A save never reaches this state");
	return 0;
}

void readingAfterAnUnfinishedSave_deviceStarts()
{
	findSteps(false);

	TEST_ASSERT_EQUAL_FLOAT(PREVIOUS, restart());

	TEST_ASSERT_TRUE(device.send(54)["Success"].as<bool>());
	TEST_ASSERT_TRUE(save(NEXT));
}

static void assertBackupIsNotUsed()
{
	DynamicJsonDocument reply = device.send(20);
	TEST_ASSERT_FALSE(reply["Success"].as<bool>());
	TEST_ASSERT_TRUE(reply["Data"].isNull());
}

void readingAfterAnUnfinishedSave_fileWasBrokenByHand()
{
	DynamicJsonDocument wrongType = getConfiguration(NEW);
	wrongType["RequestType"] = 53;
	for (bool isFileComplete : { false, true })
	{
		findSteps(isFileComplete);
		repairCard();
		device.powerOnWithoutConfiguration();
		for (const char* text : { "text", "{}", "{\"RequestType\":1,\"Data\":{" })
		{
			board.files["/Configuration.json"] = text;
			assertBackupIsNotUsed();
		}

		writeFile(wrongType);
		assertBackupIsNotUsed();
		TEST_ASSERT_FALSE(device.readConfigurationFromCard()["Success"].as<bool>());
	}
}

void readingAfterAnUnfinishedSave_fileWasReplacedByHand()
{
	findSteps(false);
	DynamicJsonDocument configuration = getConfiguration(NEXT);
	writeFile(configuration);
	TEST_ASSERT_EQUAL_FLOAT(NEXT, restart());
}

void readingAfterAnUnfinishedSave_fileWasDeletedByHand()
{
	findSteps(true);
	repairCard();
	device.powerOnWithoutConfiguration();
	board.files.erase("/Configuration.json");
	assertBackupIsNotUsed();
}

void readingAfterAnUnfinishedSave_cardStopsAnswering()
{
	powerOnWithPreviousConfiguration();
	TEST_ASSERT_TRUE(save(NEW));

	board.isCardUnreadable = true;
	assertBackupIsNotUsed();

	board.isCardUnreadable = false;
	TEST_ASSERT_EQUAL_FLOAT(NEW, getStoredTargetTemperature());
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
	RUN_TEST(savingKeepsThePreviousConfiguration_successfulSave);
	RUN_TEST(savingKeepsThePreviousConfiguration_saveFails);
	RUN_TEST(savingKeepsThePreviousConfiguration_cardIsFull);
	RUN_TEST(savingKeepsThePreviousConfiguration_cardCannotBeRead);
	RUN_TEST(savingKeepsThePreviousConfiguration_powerIsLost);
	RUN_TEST(savingKeepsThePreviousConfiguration_nextSave);
	RUN_TEST(savingKeepsThePreviousConfiguration_powerIsLostAgain);
	RUN_TEST(readingAfterAnUnfinishedSave_deviceStarts);
	RUN_TEST(readingAfterAnUnfinishedSave_fileWasBrokenByHand);
	RUN_TEST(readingAfterAnUnfinishedSave_fileWasReplacedByHand);
	RUN_TEST(readingAfterAnUnfinishedSave_fileWasDeletedByHand);
	RUN_TEST(readingAfterAnUnfinishedSave_cardStopsAnswering);
	RUN_TEST(startWithTemporaryConfiguration_replacesMissingFile);
	RUN_TEST(applyingConfiguration_pcIsRunning);
	RUN_TEST(applyingConfiguration_pcStartIsPending);
	return UNITY_END();
}

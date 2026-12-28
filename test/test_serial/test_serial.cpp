// Tests for openspec/specs/serial-protocol/spec.md

#include <Arduino.h>
#include <unity.h>
#include <vector>
#include "Device.h"
#include "JsonComparison.h"
#include "Services/ConfigurationService.h"

extern Services::ConfigurationService* _configurationService;

static const char* NOT_READY_ERROR =
	"The request could not be applied due to a failure during initialization of the main configuration.";
static const char* NO_SD_CONFIGURATION_ERROR =
	"Failed to read configuration from SD. The file is missing, is not valid JSON or has a wrong RequestType.";
static const char* NO_MAIN_CONFIGURATION_ERROR = "No main configuration has been loaded from SD.";

void setUp()
{
	device.reset();
}

void tearDown()
{
}

static void assertReply(const DynamicJsonDocument& reply, uint8_t responseType, bool isSuccess)
{
	TEST_ASSERT_EQUAL(responseType, reply["ResponseType"].as<int>());
	TEST_ASSERT_EQUAL(isSuccess, reply["Success"].as<bool>());
}

// The first calculations after a new configuration can be wrong (bug #11) and would stay visible
// in the integral, so Ki is 0 here.
static DynamicJsonDocument getMainConfiguration()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["ChillerSettings"]["Ki"] = 0;
	return configuration;
}

static DynamicJsonDocument getChangedConfiguration(float targetTemperature)
{
	DynamicJsonDocument configuration = getMainConfiguration();
	configuration["Data"]["TargetTemperature"] = targetTemperature;
	return configuration;
}

static void powerOnWithMainConfiguration()
{
	DynamicJsonDocument configuration = getMainConfiguration();
	device.powerOn(configuration);
	device.run(6000);
}

// It is rejected, because it has no sensors. The target temperature shows whether it is used.
static DynamicJsonDocument getInvalidConfiguration()
{
	DynamicJsonDocument configuration = getChangedConfiguration(-8);
	configuration["Data"].remove("TemperatureSensors");
	return configuration;
}

static void writeFile(const DynamicJsonDocument& configuration)
{
	std::string content;
	serializeJson(configuration, content);
	board.files["/Configuration.json"] = content;
}

static float getTargetTemperature(uint8_t requestType)
{
	return device.send(requestType)["Data"]["TargetTemperature"];
}

// The target temperature that the control uses. The room has 25 °C. At the target the
// potentiometer value is 45, and a difference of 1 °C changes it by 50.
static void assertControlUsesTarget(float targetTemperature)
{
	board.setDs18b20(COLD_SENSOR, 25 + targetTemperature);
	device.run(20000);
	TEST_ASSERT_EQUAL(45, device.getPotentiometerValue());
}

// Requirement: Serial transport

void serialTransport_responseIsOneLine()
{
	powerOnWithMainConfiguration();
	device.send(21);
	size_t length = board.serialOutput.length();
	TEST_ASSERT_EQUAL(length - 2, board.serialOutput.find("\r\n"));
	TEST_ASSERT_EQUAL(length - 1, board.serialOutput.find('\n'));
}

// Requirement: Request envelope

void requestEnvelope_requestWithoutData()
{
	powerOnWithMainConfiguration();
	assertReply(device.send("{ \"RequestType\": 20 }"), 20, true);
}

// Requirement: Response envelope

void responseEnvelope_successWithoutData()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument reply = device.send(54);
	assertReply(reply, 54, true);
	TEST_ASSERT_EQUAL(4, reply.size());
	TEST_ASSERT_TRUE(reply.containsKey("Data"));
	TEST_ASSERT_TRUE(reply["Data"].isNull());
	TEST_ASSERT_TRUE(reply.containsKey("ErrorMessage"));
	TEST_ASSERT_TRUE(reply["ErrorMessage"].isNull());
}

void responseEnvelope_failure()
{
	device.powerOnWithoutConfiguration();
	DynamicJsonDocument reply = device.send(54);
	assertReply(reply, 101, false);
	TEST_ASSERT_TRUE(reply.containsKey("Data"));
	TEST_ASSERT_TRUE(reply["Data"].isNull());
	TEST_ASSERT_EQUAL_STRING(NOT_READY_ERROR, reply["ErrorMessage"]);
}

// Requirement: Requests before configuration is ready

void beforeConfigurationIsReady_dependentCommands()
{
	device.powerOnWithoutConfiguration();
	board.files["/Configuration.json"] = "old content";
	DynamicJsonDocument configuration = getBaseConfiguration();
	const uint8_t commands[] = { 51, 52, 54 };
	for (uint8_t command : commands)
	{
		DynamicJsonDocument reply = device.send(command, configuration);
		assertReply(reply, 101, false);
		TEST_ASSERT_EQUAL_STRING(NOT_READY_ERROR, reply["ErrorMessage"]);
	}
	TEST_ASSERT_EQUAL_STRING("old content", device.getFile().c_str());
}

void beforeConfigurationIsReady_independentRequests()
{
	device.powerOnWithoutConfiguration();
	device.send(50);
	TEST_ASSERT_TRUE(board.isRestarted);

	device.powerOnWithoutConfiguration();
	DynamicJsonDocument configuration = getBaseConfiguration();
	assertReply(device.send(53, configuration), 53, true);
}

// Requirement: Periodic status

void periodicStatus_temperatureSensors()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument status = device.getStatus(1);
	assertReply(status, 1, true);
	JsonArray sensors = status["Data"]["TemperatureSensors"];
	TEST_ASSERT_EQUAL(4, sensors.size());
	for (JsonObject sensor : sensors)
	{
		bool isBme280 = sensor["Type"] == 2;
		TEST_ASSERT_TRUE(sensor["Target"].is<int>());
		TEST_ASSERT_TRUE(sensor["Temperature"].is<float>());
		TEST_ASSERT_TRUE(sensor["Name"].is<const char*>());
		TEST_ASSERT_EQUAL(isBme280, sensor.containsKey("Pressure"));
		TEST_ASSERT_EQUAL(isBme280, sensor.containsKey("Humidity"));
	}
}

void periodicStatus_pwms()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument status = device.getStatus(2);
	assertReply(status, 2, true);
	JsonArray pwms = status["Data"]["Pwms"];
	TEST_ASSERT_EQUAL(1, pwms.size());
	TEST_ASSERT_EQUAL(1, pwms[0]["ControlType"].as<int>());
	TEST_ASSERT_EQUAL_STRING("Radiator fans", pwms[0]["Name"]);
	TEST_ASSERT_TRUE(pwms[0]["RPM"].is<int>());
}

// Requirement: Read the SD card configuration

void readSdConfiguration_fileDiffersFromTheRunningConfiguration()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument changed = getChangedConfiguration(-8);
	device.send(51, changed);

	DynamicJsonDocument reply = device.send(20);

	assertReply(reply, 20, true);
	assertContainsJson(changed["Data"], reply["Data"]);
	TEST_ASSERT_EQUAL_FLOAT(-4, getTargetTemperature(21));
}

// A missing file, invalid JSON and wrong request types
static std::vector<std::string> getFilesWithoutConfiguration()
{
	DynamicJsonDocument configuration = getMainConfiguration();
	std::string cutOff;
	serializeJson(configuration, cutOff);
	cutOff.resize(cutOff.length() / 2);

	configuration["RequestType"] = 53;
	std::string wrongType;
	serializeJson(configuration, wrongType);

	return { "", "text", cutOff, wrongType, "{\"RequestType\":20}", "{\"RequestType\":99}", "{}" };
}

static void assertNoConfiguration(uint8_t requestType, const char* error)
{
	DynamicJsonDocument reply = device.send(requestType);
	assertReply(reply, requestType, false);
	TEST_ASSERT_TRUE(reply.containsKey("Data"));
	TEST_ASSERT_TRUE(reply["Data"].isNull());
	TEST_ASSERT_EQUAL_STRING(error, reply["ErrorMessage"]);
	TEST_ASSERT_FALSE(board.isRestarted);
}

void readSdConfiguration_noConfigurationAtStartup()
{
	for (const std::string& file : getFilesWithoutConfiguration())
	{
		device.powerOnWithoutConfiguration();
		board.files["/Configuration.json"] = file;
		assertNoConfiguration(20, NO_SD_CONFIGURATION_ERROR);
	}
}

void readSdConfiguration_noConfigurationWhileTheDeviceIsRunning()
{
	powerOnWithMainConfiguration();
	std::string validFile = device.getFile();
	for (const std::string& file : getFilesWithoutConfiguration())
	{
		board.files["/Configuration.json"] = file;
		assertNoConfiguration(20, NO_SD_CONFIGURATION_ERROR);
	}
	TEST_ASSERT_EQUAL_FLOAT(-4, getTargetTemperature(21));
	assertControlUsesTarget(-4);

	board.files["/Configuration.json"] = validFile;
	assertReply(device.send(20), 20, true);
}

void readSdConfiguration_fileFailsValidation()
{
	device.powerOnWithoutConfiguration();
	DynamicJsonDocument invalid = getInvalidConfiguration();
	writeFile(invalid);
	assertReply(device.readConfigurationFromCard(), 100, false);

	DynamicJsonDocument reply = device.send(20);

	assertReply(reply, 20, true);
	assertContainsJson(invalid["Data"], reply["Data"]);
}

// Requirement: Read the main configuration

void readMainConfiguration_normalOperation()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument expected = getMainConfiguration();
	DynamicJsonDocument reply = device.send(21);
	assertReply(reply, 21, true);
	assertContainsJson(expected["Data"], reply["Data"]);
}

void readMainConfiguration_temporaryConfigurationIsActive()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument temporary = getChangedConfiguration(-8);
	device.send(53, temporary);
	TEST_ASSERT_EQUAL_FLOAT(-4, getTargetTemperature(21));
}

void readMainConfiguration_invalidConfigurationWasRejected()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument expected = getMainConfiguration();
	DynamicJsonDocument invalid = getInvalidConfiguration();
	assertReply(device.send(52, invalid), 52, false);

	DynamicJsonDocument reply = device.send(21);

	assertReply(reply, 21, true);
	assertContainsJson(expected["Data"], reply["Data"]);
}

void readMainConfiguration_nothingWasRead()
{
	device.powerOnWithoutConfiguration();
	assertNoConfiguration(21, NO_MAIN_CONFIGURATION_ERROR);
}

void readMainConfiguration_fileHasAWrongRequestType()
{
	device.powerOnWithoutConfiguration();
	DynamicJsonDocument configuration = getMainConfiguration();
	configuration["RequestType"] = 53;
	writeFile(configuration);
	assertReply(device.readConfigurationFromCard(), 100, false);

	assertNoConfiguration(21, NO_MAIN_CONFIGURATION_ERROR);
}

void readMainConfiguration_fileWasRejected()
{
	device.powerOnWithoutConfiguration();
	DynamicJsonDocument invalid = getInvalidConfiguration();
	writeFile(invalid);
	for (int i = 0; i < 2; i++)
	{
		assertReply(device.readConfigurationFromCard(), 100, false);
		assertNoConfiguration(21, NO_MAIN_CONFIGURATION_ERROR);
	}
}

void readMainConfiguration_onlyATemporaryConfiguration()
{
	device.powerOnWithoutConfiguration();
	DynamicJsonDocument temporary = getChangedConfiguration(-8);
	assertReply(device.send(53, temporary), 53, true);

	assertNoConfiguration(21, NO_MAIN_CONFIGURATION_ERROR);

	assertControlUsesTarget(-8);
}

// Requirement: Soft reset

void softReset_restart()
{
	powerOnWithMainConfiguration();
	device.send(50);
	TEST_ASSERT_TRUE(board.isRestarted);
	TEST_ASSERT_EQUAL_STRING("", board.serialOutput.c_str());
}

// Requirement: Update the stored configuration

void updateStoredConfiguration_fileIsWritten()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument changed = getChangedConfiguration(-8);

	assertReply(device.send(51, changed), 51, true);

	DynamicJsonDocument file(32768);
	deserializeJson(file, device.getFile().c_str());
	TEST_ASSERT_EQUAL(1, file["RequestType"].as<int>());
	assertContainsJson(changed["Data"], file["Data"]);
	device.run(5000);
	TEST_ASSERT_EQUAL_MESSAGE(45, device.getPotentiometerValue(), "The running configuration has changed");
}

void updateStoredConfiguration_isNotValidated()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument invalid = getBaseConfiguration();
	invalid["Data"].remove("TemperatureSensors");
	assertReply(device.send(51, invalid), 51, true);
}

void updateStoredConfiguration_writeFails()
{
	powerOnWithMainConfiguration();
	board.isCardFull = true;
	DynamicJsonDocument changed = getChangedConfiguration(-8);

	DynamicJsonDocument reply = device.send(51, changed);

	assertReply(reply, 51, false);
	std::string message = reply["ErrorMessage"].as<const char*>();
	std::string start = "Failed write configuration to SD.";
	TEST_ASSERT_EQUAL_STRING(start.c_str(), message.substr(0, start.length()).c_str());
	DynamicJsonDocument configuration(32768);
	deserializeJson(configuration, message.substr(start.length()).c_str());
	assertContainsJson(changed["Data"], configuration["Data"]);
}

// Requirement: Update and apply the stored configuration

void updateAndApply_validConfiguration()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument changed = getChangedConfiguration(-8);

	assertReply(device.send(52, changed), 52, true);

	TEST_ASSERT_EQUAL_FLOAT(-8, getTargetTemperature(21));
	TEST_ASSERT_EQUAL_FLOAT(-8, getTargetTemperature(20));
	assertControlUsesTarget(-8);
}

void updateAndApply_invalidConfiguration()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument invalid = getBaseConfiguration();
	invalid["Data"].remove("TemperatureSensors");

	assertReply(device.send(52, invalid), 52, false);

	DynamicJsonDocument file(32768);
	deserializeJson(file, device.getFile().c_str());
	TEST_ASSERT_EQUAL(0, file["Data"]["TemperatureSensors"]["DS18B20"]["Items"].size());
	device.run(10000);
	TEST_ASSERT_EQUAL(45, device.getPotentiometerValue());
}

void updateAndApply_invalidConfigurationWhileATemporaryOneIsActive()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument temporary = getChangedConfiguration(-6);
	device.send(53, temporary);
	DynamicJsonDocument invalid = getInvalidConfiguration();

	assertReply(device.send(52, invalid), 52, false);

	assertControlUsesTarget(-6);
}

void updateAndApply_validConfigurationAfterAnInvalidOne()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument invalid = getInvalidConfiguration();
	assertReply(device.send(52, invalid), 52, false);
	assertReply(device.send(52, invalid), 52, false);
	DynamicJsonDocument changed = getChangedConfiguration(-6);

	assertReply(device.send(52, changed), 52, true);

	TEST_ASSERT_EQUAL_FLOAT(-6, getTargetTemperature(21));
	assertControlUsesTarget(-6);
}

// Requirements: Update the stored configuration, and Update and apply it. The write fails.

static void assertFailedSaveKeepsThePreviousConfiguration(uint8_t command)
{
	// A save has fewer steps. If a step after the last one fails, the save is successful.
	int failedSaves = 0;
	for (int steps = 0; steps < 8; steps++)
	{
		device.reset();
		powerOnWithMainConfiguration();
		board.cardStepsBeforeFailure = steps;
		DynamicJsonDocument changed = getChangedConfiguration(-8);

		DynamicJsonDocument reply = device.send(command, changed);

		TEST_ASSERT_EQUAL(command, reply["ResponseType"].as<int>());
		if (reply["Success"])
		{
			TEST_ASSERT_EQUAL_FLOAT(-8, getTargetTemperature(20));
			continue;
		}
		failedSaves++;
		std::string message = reply["ErrorMessage"].as<const char*>();
		std::string start = "Failed write configuration to SD.";
		TEST_ASSERT_EQUAL_STRING(start.c_str(), message.substr(0, start.length()).c_str());
		TEST_ASSERT_EQUAL_FLOAT(-4, getTargetTemperature(20));
		TEST_ASSERT_EQUAL_FLOAT(-4, getTargetTemperature(21));
		assertControlUsesTarget(-4);

		device.powerOnWithoutConfiguration();
		assertReply(device.readConfigurationFromCard(), 100, true);
		TEST_ASSERT_EQUAL_FLOAT(-4, getTargetTemperature(21));
	}
	TEST_ASSERT_GREATER_THAN(0, failedSaves);
}

void updateStoredConfiguration_failedWriteKeepsThePreviousOne()
{
	assertFailedSaveKeepsThePreviousConfiguration(51);
}

void updateAndApply_failedWriteKeepsThePreviousOne()
{
	assertFailedSaveKeepsThePreviousConfiguration(52);
}

// Requirement: Apply a temporary configuration

void temporaryConfiguration_isApplied()
{
	powerOnWithMainConfiguration();
	std::string file = device.getFile();
	DynamicJsonDocument temporary = getChangedConfiguration(-8);

	assertReply(device.send(53, temporary), 53, true);

	assertControlUsesTarget(-8);
	TEST_ASSERT_EQUAL_STRING(file.c_str(), device.getFile().c_str());
}

void temporaryConfiguration_isNotValidated()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument temporary = getBaseConfiguration();
	temporary["Data"].remove("TemperatureSensors");
	assertReply(device.send(53, temporary), 53, true);
}

// The task in main.cpp starts the device with a temporary configuration when isInit() is true after
// the file was read again. The configuration spec allows this only for a missing or malformed file.
void temporaryConfiguration_doesNotStartTheDeviceWhileTheFileIsRejected()
{
	device.powerOnWithoutConfiguration();
	DynamicJsonDocument invalid = getInvalidConfiguration();
	writeFile(invalid);
	assertReply(device.readConfigurationFromCard(), 100, false);
	DynamicJsonDocument temporary = getMainConfiguration();
	assertReply(device.send(53, temporary), 53, true);

	assertReply(device.readConfigurationFromCard(), 100, false);

	TEST_ASSERT_FALSE(_configurationService->isInit());
}

// Requirement: Return to the main configuration

void returnToMainConfiguration_temporaryConfigurationIsActive()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument temporary = getChangedConfiguration(-8);
	device.send(53, temporary);
	device.run(6000);

	assertReply(device.send(54), 54, true);

	assertControlUsesTarget(-4);
}

void returnToMainConfiguration_storedFileIsNotApplied()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument changed = getChangedConfiguration(-8);
	device.send(51, changed);

	assertReply(device.send(54), 54, true);

	TEST_ASSERT_EQUAL_FLOAT(-4, getTargetTemperature(21));
	assertControlUsesTarget(-4);
}

void returnToMainConfiguration_invalidConfigurationWasRejected()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument invalid = getInvalidConfiguration();
	assertReply(device.send(52, invalid), 52, false);

	assertReply(device.send(54), 54, true);

	TEST_ASSERT_EQUAL(4, device.getStatus(1)["Data"]["TemperatureSensors"].size());
	assertControlUsesTarget(-4);
}

// Requirement: Configuration type is reserved for the SD card file

void configurationType_sentOverSerial()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument changed = getChangedConfiguration(-8);
	device.send(1, changed);
	TEST_ASSERT_EQUAL_STRING("", board.serialOutput.c_str());
	TEST_ASSERT_EQUAL_FLOAT(-4, getTargetTemperature(21));
	device.run(5000);
	TEST_ASSERT_EQUAL(45, device.getPotentiometerValue());
}

int main()
{
	UNITY_BEGIN();
	RUN_TEST(serialTransport_responseIsOneLine);
	RUN_TEST(requestEnvelope_requestWithoutData);
	RUN_TEST(responseEnvelope_successWithoutData);
	RUN_TEST(responseEnvelope_failure);
	RUN_TEST(beforeConfigurationIsReady_dependentCommands);
	RUN_TEST(beforeConfigurationIsReady_independentRequests);
	RUN_TEST(periodicStatus_temperatureSensors);
	RUN_TEST(periodicStatus_pwms);
	RUN_TEST(readSdConfiguration_fileDiffersFromTheRunningConfiguration);
	RUN_TEST(readSdConfiguration_noConfigurationAtStartup);
	RUN_TEST(readSdConfiguration_noConfigurationWhileTheDeviceIsRunning);
	RUN_TEST(readSdConfiguration_fileFailsValidation);
	RUN_TEST(readMainConfiguration_normalOperation);
	RUN_TEST(readMainConfiguration_temporaryConfigurationIsActive);
	RUN_TEST(readMainConfiguration_invalidConfigurationWasRejected);
	RUN_TEST(readMainConfiguration_nothingWasRead);
	RUN_TEST(readMainConfiguration_fileHasAWrongRequestType);
	RUN_TEST(readMainConfiguration_fileWasRejected);
	RUN_TEST(readMainConfiguration_onlyATemporaryConfiguration);
	RUN_TEST(softReset_restart);
	RUN_TEST(updateStoredConfiguration_fileIsWritten);
	RUN_TEST(updateStoredConfiguration_isNotValidated);
	RUN_TEST(updateStoredConfiguration_writeFails);
	RUN_TEST(updateAndApply_validConfiguration);
	RUN_TEST(updateAndApply_invalidConfiguration);
	RUN_TEST(updateAndApply_invalidConfigurationWhileATemporaryOneIsActive);
	RUN_TEST(updateAndApply_validConfigurationAfterAnInvalidOne);
	RUN_TEST(updateStoredConfiguration_failedWriteKeepsThePreviousOne);
	RUN_TEST(updateAndApply_failedWriteKeepsThePreviousOne);
	RUN_TEST(temporaryConfiguration_isApplied);
	RUN_TEST(temporaryConfiguration_isNotValidated);
	RUN_TEST(temporaryConfiguration_doesNotStartTheDeviceWhileTheFileIsRejected);
	RUN_TEST(returnToMainConfiguration_temporaryConfigurationIsActive);
	RUN_TEST(returnToMainConfiguration_storedFileIsNotApplied);
	RUN_TEST(returnToMainConfiguration_invalidConfigurationWasRejected);
	RUN_TEST(configurationType_sentOverSerial);
	return UNITY_END();
}

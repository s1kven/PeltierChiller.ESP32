// Tests for openspec/specs/serial-protocol/spec.md

#include <Arduino.h>
#include <unity.h>
#include "Device.h"
#include "JsonComparison.h"

static const char* NOT_READY_ERROR =
	"The request could not be applied due to a failure during initialization of the main configuration.";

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

// Requirement: Invalid requests

static void assertStateIsNotChanged(const std::string& file)
{
	TEST_ASSERT_EQUAL_STRING(file.c_str(), device.getFile().c_str());
	TEST_ASSERT_EQUAL_FLOAT(-4, getTargetTemperature(21));
	assertControlUsesTarget(-4);
}

void invalidRequests_malformedJson()
{
	powerOnWithMainConfiguration();
	std::string file = device.getFile();

	DynamicJsonDocument reply = device.send("{\"RequestType\":");

	assertReply(reply, 101, false);
	TEST_ASSERT_TRUE(reply["Data"].isNull());
	TEST_ASSERT_EQUAL_STRING("IncompleteInput{\"RequestType\":", reply["ErrorMessage"]);
	assertStateIsNotChanged(file);
}

// A configuration that did not arrive completely
void invalidRequests_longMalformedJson()
{
	powerOnWithMainConfiguration();
	DynamicJsonDocument configuration = getChangedConfiguration(-8);
	configuration["RequestType"] = 53;
	std::string request;
	serializeJson(configuration, request);
	request.pop_back();
	TEST_ASSERT_GREATER_THAN(1000, request.length());

	DynamicJsonDocument reply = device.send(request);

	assertReply(reply, 101, false);
	TEST_ASSERT_EQUAL_STRING(("IncompleteInput" + request).c_str(), reply["ErrorMessage"]);
}

void invalidRequests_unknownRequestType()
{
	powerOnWithMainConfiguration();
	std::string file = device.getFile();
	const char* requests[] = {
		"{\"RequestType\":99}",
		"{\"RequestType\":300}",
		"{\"RequestType\":\"text\"}",
		"{\"Data\":{\"TargetTemperature\":-8}}",
		"{}"
	};
	for (const char* request : requests)
	{
		DynamicJsonDocument reply = device.send(request);
		assertReply(reply, 101, false);
		TEST_ASSERT_TRUE(reply["Data"].isNull());
		const char* message = reply["ErrorMessage"];
		TEST_ASSERT_NOT_NULL_MESSAGE(message, request);
		TEST_ASSERT_NOT_NULL_MESSAGE(strstr(message, request), message);
	}
	assertStateIsNotChanged(file);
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

// Requirement: Startup configuration report

void startupReport_malformedConfiguration()
{
	device.powerOnWithoutConfiguration();
	board.files["/Configuration.json"] = "{\"RequestType\":1,\"Data\":{\"ChillerType\":1,\"TargetTemperature\":";
	DynamicJsonDocument report = device.readConfigurationFromCard();
	assertReply(report, 100, false);
	TEST_ASSERT_EQUAL_STRING("IncompleteInput{\"RequestType\":1,\"Data\":{\"ChillerType\":1,\"TargetTemperature\":",
		report["ErrorMessage"]);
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
	TEST_IGNORE_MESSAGE("Bug #16: the running sensors read their addresses from freed memory");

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
	RUN_TEST(invalidRequests_malformedJson);
	RUN_TEST(invalidRequests_longMalformedJson);
	RUN_TEST(invalidRequests_unknownRequestType);
	RUN_TEST(beforeConfigurationIsReady_dependentCommands);
	RUN_TEST(beforeConfigurationIsReady_independentRequests);
	RUN_TEST(startupReport_malformedConfiguration);
	RUN_TEST(periodicStatus_temperatureSensors);
	RUN_TEST(periodicStatus_pwms);
	RUN_TEST(readSdConfiguration_fileDiffersFromTheRunningConfiguration);
	RUN_TEST(readMainConfiguration_normalOperation);
	RUN_TEST(readMainConfiguration_temporaryConfigurationIsActive);
	RUN_TEST(softReset_restart);
	RUN_TEST(updateStoredConfiguration_fileIsWritten);
	RUN_TEST(updateStoredConfiguration_isNotValidated);
	RUN_TEST(updateStoredConfiguration_writeFails);
	RUN_TEST(updateAndApply_validConfiguration);
	RUN_TEST(updateAndApply_invalidConfiguration);
	RUN_TEST(temporaryConfiguration_isApplied);
	RUN_TEST(temporaryConfiguration_isNotValidated);
	RUN_TEST(returnToMainConfiguration_temporaryConfigurationIsActive);
	RUN_TEST(returnToMainConfiguration_storedFileIsNotApplied);
	RUN_TEST(configurationType_sentOverSerial);
	return UNITY_END();
}

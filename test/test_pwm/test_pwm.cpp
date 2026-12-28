// Tests for openspec/specs/pwm-control/spec.md

#include <Arduino.h>
#include <unity.h>
#include "Device.h"

static const uint8_t UNKNOWN = 0;
static const uint8_t FAN = 1;
static const uint8_t COLD_PUMP = 2;
static const uint8_t HOT_PUMP = 3;

void setUp()
{
	device.reset();
}

void tearDown()
{
}

// 100 % is a constantly HIGH pin, which is the value 255.
static void assertLoad(uint8_t percent)
{
	TEST_ASSERT_INT_WITHIN(1, percent * 255 / 100, board.getPwm(FAN_PWM_PIN));
}

// The room has 25 °C. The points of the base configuration are 2 °C: 20 %, 6 °C: 50 % and
// 12 °C: 80 %.
static void runWithDeltaT(DynamicJsonDocument& configuration, float deltaT)
{
	board.setDs18b20(HOT_SENSOR, 25 + deltaT);
	device.powerOn(configuration);
	device.run(6000);
}

static void runWithDeltaT(uint8_t controlType, float deltaT)
{
	device.reset();
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["PWMs"][0]["ControlType"] = controlType;
	runWithDeltaT(configuration, deltaT);
}

static void runWithEmptyCurve(uint8_t controlType)
{
	device.reset();
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["PWMs"][0]["ControlType"] = controlType;
	configuration["Data"]["PWMs"][0]["Value"].clear();
	runWithDeltaT(configuration, 4);
}

// Requirement: PWM outputs

void pwmOutputs_halfLoad()
{
	runWithDeltaT(FAN, 6);
	assertLoad(50);
}

void pwmOutputs_configurationHasJustBeenApplied()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	runWithDeltaT(configuration, 6);
	assertLoad(50);

	device.send(53, configuration);
	TEST_ASSERT_EQUAL(0, board.getPwm(FAN_PWM_PIN));

	device.run(6000);
	assertLoad(50);
}

// Requirement: Load curve

void loadCurve_betweenTwoPoints()
{
	runWithDeltaT(FAN, 4);
	assertLoad(35);
	// 27.5 % without the fraction
	runWithDeltaT(FAN, 3);
	assertLoad(27);
	runWithDeltaT(FAN, 9);
	assertLoad(65);
	runWithDeltaT(COLD_PUMP, 4);
	assertLoad(35);
	runWithDeltaT(HOT_PUMP, 4);
	assertLoad(35);
}

void loadCurve_aboveTheLastPoint()
{
	runWithDeltaT(FAN, 15);
	assertLoad(80);
	runWithDeltaT(COLD_PUMP, 15);
	assertLoad(80);
	runWithDeltaT(HOT_PUMP, 15);
	assertLoad(80);
}

// Requirement: Below the first point

void belowTheFirstPoint_fan()
{
	runWithDeltaT(FAN, 1);
	TEST_ASSERT_EQUAL(0, board.getPwm(FAN_PWM_PIN));
}

void belowTheFirstPoint_pump()
{
	runWithDeltaT(COLD_PUMP, 1);
	assertLoad(20);
	runWithDeltaT(HOT_PUMP, 1);
	assertLoad(20);
}

// Requirement: Empty load curve

void emptyLoadCurve_fan()
{
	runWithEmptyCurve(FAN);
	TEST_ASSERT_EQUAL(0, board.getPwm(FAN_PWM_PIN));
}

void emptyLoadCurve_pump()
{
	runWithEmptyCurve(COLD_PUMP);
	TEST_ASSERT_EQUAL(255, board.getPwm(FAN_PWM_PIN));
	runWithEmptyCurve(HOT_PUMP);
	TEST_ASSERT_EQUAL(255, board.getPwm(FAN_PWM_PIN));
}

// Requirement: Full speed when the load cannot be calculated

void fullSpeed_controlTypeIsNotSpecified()
{
	runWithDeltaT(UNKNOWN, 4);
	TEST_ASSERT_EQUAL(255, board.getPwm(FAN_PWM_PIN));
}

static void assertAllAtFullSpeedWithoutTarget(uint8_t target)
{
	device.reset();
	const uint8_t pumpPin = 13;
	DynamicJsonDocument configuration = getBaseConfiguration();
	JsonObject data = configuration["Data"];
	data["ChillerType"] = 1;
	data["TargetTemperature"] = 21;
	JsonArray pwms = data["PWMs"];
	DynamicJsonDocument pump(2048);
	pump.set(pwms[0]);
	pump["PWM"] = pumpPin;
	pump["Tacho"] = 14;
	pump["ControlType"] = COLD_PUMP;
	pwms.add(pump);

	// Sensors with this target are still reported, but not used for control.
	JsonObject sensorTypes = data["TemperatureSensors"];
	for (JsonPair type : sensorTypes)
	{
		for (JsonVariant sensor : type.value()["Items"].as<JsonArray>())
		{
			if (sensor["Target"] == target)
			{
				sensor["Target"] = 0;
			}
		}
	}
	device.powerOn(configuration);
	device.run(6000);

	TEST_ASSERT_EQUAL(255, board.getPwm(FAN_PWM_PIN));
	TEST_ASSERT_EQUAL(255, board.getPwm(pumpPin));
}

void fullSpeed_noHotCircuitSensor()
{
	assertAllAtFullSpeedWithoutTarget(4);
}

void fullSpeed_noRoomSensor()
{
	assertAllAtFullSpeedWithoutTarget(1);
}

// The same requirement, when a configured sensor is not connected
// The hot circuit is 6 °C warmer than the room, so the load is 50 %. The DS18B20 of the simulated
// board shows a change at the second reading, after up to 4 seconds.

static const uint8_t UPDATE_TEMP_CONFIGURATION = 53;
static const uint8_t ROOM = 1;
static const uint8_t HOT_CIRCUIT = 4;
static const uint8_t HOT_BME280_ADDRESS = 119;
static const uint8_t HOT_NTC_PIN = 39;
static const uint16_t NTC_AT_31_DEGREES = 1655;
static const Ds18b20Address NEW_HOT_SENSOR = {{ 40, 5, 5, 5, 5, 5, 5, 107 }};
static const uint32_t READING_TIME = 4000;
static const uint32_t UPDATE_PWM_DELAY = 1000;
static const uint32_t WAITING_TIME = 10000;

enum class SensorType { ds18b20, bme280, ntc };

struct SensorCase
{
	const char* name;
	SensorType type;
	uint8_t target;
	// Only for an NTC
	uint16_t adcValueWhenLost;
};

static const SensorCase SENSOR_CASES[] = {
	{ "Hot circuit DS18B20", SensorType::ds18b20, HOT_CIRCUIT, 0 },
	{ "Hot circuit BME280", SensorType::bme280, HOT_CIRCUIT, 0 },
	{ "Room DS18B20", SensorType::ds18b20, ROOM, 0 },
	{ "Room BME280", SensorType::bme280, ROOM, 0 },
	{ "Hot circuit NTC, broken wire", SensorType::ntc, HOT_CIRCUIT, NTC_BROKEN_WIRE },
	{ "Hot circuit NTC, short circuit", SensorType::ntc, HOT_CIRCUIT, NTC_SHORT_CIRCUIT },
	{ "Room NTC, broken wire", SensorType::ntc, ROOM, NTC_BROKEN_WIRE },
	{ "Room NTC, short circuit", SensorType::ntc, ROOM, NTC_SHORT_CIRCUIT }
};

static void connectSensors()
{
	device.setRoomTemperature(25);
	board.setDs18b20(HOT_SENSOR, 31);
	board.setBme280(HOT_BME280_ADDRESS, 31, 50, 101325);
	board.setAnalog(NTC_PIN, NTC_AT_25_DEGREES);
	board.setAnalog(HOT_NTC_PIN, NTC_AT_31_DEGREES);
}

static void disconnect(const SensorCase& item)
{
	switch (item.type)
	{
	case SensorType::ds18b20:
		board.setDs18b20(item.target == ROOM ? ROOM_SENSOR : HOT_SENSOR, -127);
		break;
	case SensorType::bme280:
		board.setBme280(item.target == ROOM ? BME280_ADDRESS : HOT_BME280_ADDRESS, 0, 0, 0);
		break;
	case SensorType::ntc:
		board.setAnalog(item.target == ROOM ? NTC_PIN : HOT_NTC_PIN, item.adcValueWhenLost);
		break;
	}
}

// One sensor of the same type for the hot circuit and for the room
static DynamicJsonDocument getConfigurationFor(const SensorCase& item, uint8_t controlType)
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["PWMs"][0]["ControlType"] = controlType;
	JsonObject sensorTypes = configuration["Data"]["TemperatureSensors"];
	if (item.type != SensorType::ds18b20)
	{
		JsonArray ds18b20Items = sensorTypes["DS18B20"]["Items"];
		ds18b20Items.remove(2);
		ds18b20Items.remove(0);
	}
	if (item.type == SensorType::bme280)
	{
		JsonObject hotSensor = sensorTypes["BME280"]["Items"].createNestedObject();
		hotSensor["Address"] = HOT_BME280_ADDRESS;
		hotSensor["Name"] = "Hot";
		hotSensor["Target"] = HOT_CIRCUIT;
	}
	else
	{
		sensorTypes["BME280"]["Items"].clear();
	}
	if (item.type == SensorType::ntc)
	{
		addNtc(configuration, NTC_PIN, ROOM, "Room");
		addNtc(configuration, HOT_NTC_PIN, HOT_CIRCUIT, "Hot");
	}
	return configuration;
}

static bool isLoad(uint8_t percent)
{
	return abs(percent * 255 / 100 - board.getPwm(FAN_PWM_PIN)) <= 1;
}

static void assertLoadStays(uint8_t percent, uint32_t milliseconds, const char* name)
{
	for (uint32_t time = 0; time < milliseconds; time += 10)
	{
		device.run(10);
		TEST_ASSERT_INT_WITHIN_MESSAGE(1, percent * 255 / 100, board.getPwm(FAN_PWM_PIN), name);
	}
}

// Returns the time until the load changes. Fails if it changes to anything else.
static uint32_t measureLoadChange(uint8_t before, uint8_t after, const char* name)
{
	TEST_ASSERT_INT_WITHIN_MESSAGE(1, before * 255 / 100, board.getPwm(FAN_PWM_PIN), name);
	uint32_t time = 0;
	while (isLoad(before) && time < 60000)
	{
		device.run(10);
		time += 10;
	}
	TEST_ASSERT_INT_WITHIN_MESSAGE(1, after * 255 / 100, board.getPwm(FAN_PWM_PIN), name);
	return time;
}

static void assertBetween(uint32_t minimum, uint32_t maximum, uint32_t value, const char* name)
{
	TEST_ASSERT_GREATER_OR_EQUAL_UINT32_MESSAGE(minimum, value, name);
	TEST_ASSERT_LESS_OR_EQUAL_UINT32_MESSAGE(maximum, value, name);
}

static void runAtHalfLoad(DynamicJsonDocument& configuration, float pcVoltage)
{
	device.reset();
	connectSensors();
	device.setPcVoltage(pcVoltage);
	device.powerOn(configuration);
	device.run(10000);
	assertLoad(50);
	TEST_ASSERT_EQUAL(pcVoltage > 0, device.isChillerOn());
}

static void assertFullSpeedAfterWaiting(const SensorCase& item)
{
	disconnect(item);
	assertBetween(WAITING_TIME, READING_TIME + WAITING_TIME, measureLoadChange(50, 100, item.name), item.name);
	assertLoadStays(100, 600000, item.name);
}

void fullSpeed_sensorIsLostAndConnectedAgain()
{
	for (uint8_t controlType : { FAN, COLD_PUMP, HOT_PUMP })
	{
		for (const SensorCase& item : SENSOR_CASES)
		{
			DynamicJsonDocument configuration = getConfigurationFor(item, controlType);
			runAtHalfLoad(configuration, 12);

			assertFullSpeedAfterWaiting(item);
			TEST_ASSERT_TRUE_MESSAGE(device.isChillerOn(), item.name);

			connectSensors();
			assertBetween(0, READING_TIME + UPDATE_PWM_DELAY, measureLoadChange(100, 50, item.name), item.name);
			assertLoadStays(50, 30000, item.name);
		}
	}
}

void fullSpeed_chillerIsOff()
{
	for (uint8_t controlType : { FAN, COLD_PUMP, HOT_PUMP })
	{
		DynamicJsonDocument configuration = getConfigurationFor(SENSOR_CASES[0], controlType);
		runAtHalfLoad(configuration, 0);
		assertFullSpeedAfterWaiting(SENSOR_CASES[0]);
		TEST_ASSERT_FALSE(device.isChillerOn());
	}
}

// Requirement: Measurements for the load curve

// The base configuration has a DS18B20 and a BME280 for the room.
void loadCurveMeasurements_oneOfTwoRoomSensorsIsNotConnected()
{
	for (const SensorCase& item : { SENSOR_CASES[2], SENSOR_CASES[3] })
	{
		DynamicJsonDocument configuration = getBaseConfiguration();
		runAtHalfLoad(configuration, 12);
		assertFullSpeedAfterWaiting(item);
	}
}

void loadCurveMeasurements_temperatureIsNotPossible()
{
	// 85 °C is the value of a DS18B20 before its first measurement.
	for (float temperature : { 85, 126, -56 })
	{
		DynamicJsonDocument configuration = getBaseConfiguration();
		runAtHalfLoad(configuration, 12);
		board.setDs18b20(HOT_SENSOR, temperature);
		assertBetween(WAITING_TIME, READING_TIME + WAITING_TIME, measureLoadChange(50, 100, "Hot circuit"), "Hot circuit");
	}
}

struct NtcLimitCase
{
	const char* name;
	uint8_t pin;
	uint16_t adcValue;
	// 0 and 80 are the ends of the load curve, 100 means that the measurement is missing.
	uint8_t load;
};

static const NtcLimitCase NTC_LIMIT_CASES[] = {
	{ "Hot circuit, lowest temperature", HOT_NTC_PIN, NTC_LOWEST_TEMPERATURE, 0 },
	{ "Hot circuit, below the lowest temperature", HOT_NTC_PIN, NTC_LOWEST_TEMPERATURE + 1, 100 },
	{ "Hot circuit, highest temperature", HOT_NTC_PIN, NTC_HIGHEST_TEMPERATURE, 80 },
	{ "Hot circuit, above the highest temperature", HOT_NTC_PIN, NTC_HIGHEST_TEMPERATURE - 1, 100 },
	{ "Room, lowest temperature", NTC_PIN, NTC_LOWEST_TEMPERATURE, 80 },
	{ "Room, below the lowest temperature", NTC_PIN, NTC_LOWEST_TEMPERATURE + 1, 100 },
	{ "Room, highest temperature", NTC_PIN, NTC_HIGHEST_TEMPERATURE, 0 },
	{ "Room, above the highest temperature", NTC_PIN, NTC_HIGHEST_TEMPERATURE - 1, 100 }
};

void loadCurveMeasurements_ntcAtTheEndsOfItsRange()
{
	for (const NtcLimitCase& item : NTC_LIMIT_CASES)
	{
		DynamicJsonDocument configuration = getConfigurationFor(SENSOR_CASES[4], FAN);
		// The room temperature also changes the target temperature and so the chiller load.
		configuration["Data"]["PWMs"][0]["SetToMaxWhenChillerLoad"] = -1;
		runAtHalfLoad(configuration, 12);
		board.setAnalog(item.pin, item.adcValue);
		measureLoadChange(50, item.load, item.name);
		assertLoadStays(item.load, 30000, item.name);
	}
}

// Requirement: Load while a measurement is missing

static uint8_t getLoadBelowTheFirstPoint(uint8_t controlType)
{
	return controlType == FAN ? 0 : 20;
}

void missingMeasurement_oneReadingFails()
{
	for (uint8_t controlType : { FAN, COLD_PUMP, HOT_PUMP })
	{
		for (const SensorCase& item : SENSOR_CASES)
		{
			DynamicJsonDocument configuration = getConfigurationFor(item, controlType);
			runAtHalfLoad(configuration, 12);
			// The waiting time starts again after each good reading.
			for (int i = 0; i < 10; i++)
			{
				disconnect(item);
				assertLoadStays(50, 2000, item.name);
				connectSensors();
				assertLoadStays(50, 4500, item.name);
			}
		}
	}
}

// The output is 0 after the configuration is applied, until the first update.
static void applyConfiguration(DynamicJsonDocument& configuration)
{
	device.send(UPDATE_TEMP_CONFIGURATION, configuration);
	TEST_ASSERT_EQUAL(0, board.getPwm(FAN_PWM_PIN));
	device.run(UPDATE_PWM_DELAY);
}

void missingMeasurement_firstReadingAfterConfigurationFails()
{
	const SensorCase& roomBme280 = SENSOR_CASES[3];
	for (uint8_t controlType : { FAN, COLD_PUMP, HOT_PUMP })
	{
		DynamicJsonDocument configuration = getBaseConfiguration();
		configuration["Data"]["PWMs"][0]["ControlType"] = controlType;
		// A ΔT of 0 °C would not be below this point.
		configuration["Data"]["PWMs"][0]["Value"][0]["Temperature"] = -5;
		runAtHalfLoad(configuration, 12);

		disconnect(roomBme280);
		applyConfiguration(configuration);
		connectSensors();

		uint32_t time = measureLoadChange(getLoadBelowTheFirstPoint(controlType), 50, "Room BME280");
		assertBetween(0, 2 * UPDATE_PWM_DELAY, time, "Room BME280");
		assertLoadStays(50, 30000, "Room BME280");
	}
}

// Its first reading returns 85 °C.
void missingMeasurement_configurationHasNewHotCircuitSensor()
{
	for (uint8_t controlType : { FAN, COLD_PUMP, HOT_PUMP })
	{
		DynamicJsonDocument configuration = getBaseConfiguration();
		configuration["Data"]["PWMs"][0]["ControlType"] = controlType;
		runAtHalfLoad(configuration, 12);

		board.setDs18b20(NEW_HOT_SENSOR, 31);
		for (size_t i = 0; i < NEW_HOT_SENSOR.size(); i++)
		{
			configuration["Data"]["TemperatureSensors"]["DS18B20"]["Items"][2]["Address"][i] = NEW_HOT_SENSOR[i];
		}
		applyConfiguration(configuration);

		uint32_t time = measureLoadChange(getLoadBelowTheFirstPoint(controlType), 50, "New sensor");
		assertBetween(0, 2 * UPDATE_PWM_DELAY, time, "New sensor");
		assertLoadStays(50, 30000, "New sensor");
	}
}

void missingMeasurement_configurationIsAppliedWithoutSensor()
{
	for (uint8_t controlType : { FAN, COLD_PUMP, HOT_PUMP })
	{
		for (const SensorCase& item : SENSOR_CASES)
		{
			DynamicJsonDocument configuration = getConfigurationFor(item, controlType);
			runAtHalfLoad(configuration, 12);
			assertFullSpeedAfterWaiting(item);

			applyConfiguration(configuration);
			uint32_t time = measureLoadChange(getLoadBelowTheFirstPoint(controlType), 100, item.name);
			assertBetween(WAITING_TIME, WAITING_TIME + UPDATE_PWM_DELAY, UPDATE_PWM_DELAY + time, item.name);
		}
	}
}

// The chiller load follows the cold circuit in less than 3 seconds.
static DynamicJsonDocument getFastChillerConfiguration(const SensorCase& item)
{
	DynamicJsonDocument configuration = getConfigurationFor(item, FAN);
	configuration["Data"]["ChillerType"] = 1;
	configuration["Data"]["TargetTemperature"] = 21;
	configuration["Data"]["Timers"]["TemperatureSensorsRequestDelay"] = 1000;
	configuration["Data"]["ChillerSettings"]["ComputePidDelay"] = 100;
	configuration["Data"]["ChillerSettings"]["Ki"] = 0;
	return configuration;
}

void missingMeasurement_highChillerLoad()
{
	const SensorCase& hotBme280 = SENSOR_CASES[1];
	DynamicJsonDocument configuration = getFastChillerConfiguration(hotBme280);
	runAtHalfLoad(configuration, 12);

	disconnect(hotBme280);
	board.setDs18b20(COLD_SENSOR, 25);
	TEST_ASSERT_LESS_THAN(4000, measureLoadChange(50, 100, "Chiller load rises"));

	// The load comes from the last measured temperatures again.
	board.setDs18b20(COLD_SENSOR, 21);
	TEST_ASSERT_LESS_THAN(4000, measureLoadChange(100, 50, "Chiller load falls"));
	measureLoadChange(50, 100, "Waiting time is over");
	assertLoadStays(100, 60000, "Waiting time is over");
}

// Requirement: Full speed at high chiller load
// The cold circuit is 1 °C too warm, so the potentiometer value is 45 - Kp of 130.

static void runWithChillerLoad(float kp, int8_t limit)
{
	device.reset();
	board.setDs18b20(COLD_SENSOR, 22);
	DynamicJsonDocument configuration = getBaseConfiguration();
	JsonObject settings = configuration["Data"]["ChillerSettings"];
	settings["Kp"] = kp;
	settings["Ki"] = 0;
	settings["Kd"] = 0;
	configuration["Data"]["PWMs"][0]["SetToMaxWhenChillerLoad"] = limit;
	runWithDeltaT(configuration, 4);
}

void fullSpeedAtHighChillerLoad_aboveTheLimit()
{
	// 80 of 130 is 61 %.
	runWithChillerLoad(-35, 60);
	TEST_ASSERT_EQUAL(80, device.getPotentiometerValue());
	TEST_ASSERT_EQUAL(255, board.getPwm(FAN_PWM_PIN));
}

void fullSpeedAtHighChillerLoad_atTheLimit()
{
	// 79 of 130 is 60 %.
	runWithChillerLoad(-34, 60);
	TEST_ASSERT_EQUAL(79, device.getPotentiometerValue());
	assertLoad(35);
}

void fullSpeedAtHighChillerLoad_turnedOff()
{
	runWithChillerLoad(-200, -1);
	TEST_ASSERT_EQUAL(130, device.getPotentiometerValue());
	assertLoad(35);
}

// Requirement: Speed measurement

static uint16_t measureRpm(uint16_t fallingEdges)
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	device.powerOn(configuration);
	device.run(1000);
	device.getStatus(2);

	board.sendFallingEdges(FAN_TACHO_PIN, fallingEdges);
	device.run(2000);

	return device.getStatus(2)["Data"]["Pwms"][0]["RPM"];
}

void speedMeasurement_fanIsRunning()
{
	TEST_ASSERT_EQUAL(600, measureRpm(40));
}

void speedMeasurement_fanHasStopped()
{
	TEST_ASSERT_EQUAL(600, measureRpm(40));
	device.run(2000);
	TEST_ASSERT_EQUAL(0, device.getStatus(2)["Data"]["Pwms"][0]["RPM"].as<int>());
}

int main()
{
	UNITY_BEGIN();
	RUN_TEST(pwmOutputs_halfLoad);
	RUN_TEST(pwmOutputs_configurationHasJustBeenApplied);
	RUN_TEST(loadCurve_betweenTwoPoints);
	RUN_TEST(loadCurve_aboveTheLastPoint);
	RUN_TEST(belowTheFirstPoint_fan);
	RUN_TEST(belowTheFirstPoint_pump);
	RUN_TEST(emptyLoadCurve_fan);
	RUN_TEST(emptyLoadCurve_pump);
	RUN_TEST(fullSpeed_controlTypeIsNotSpecified);
	RUN_TEST(fullSpeed_noHotCircuitSensor);
	RUN_TEST(fullSpeed_noRoomSensor);
	RUN_TEST(fullSpeed_sensorIsLostAndConnectedAgain);
	RUN_TEST(fullSpeed_chillerIsOff);
	RUN_TEST(loadCurveMeasurements_oneOfTwoRoomSensorsIsNotConnected);
	RUN_TEST(loadCurveMeasurements_temperatureIsNotPossible);
	RUN_TEST(loadCurveMeasurements_ntcAtTheEndsOfItsRange);
	RUN_TEST(missingMeasurement_oneReadingFails);
	RUN_TEST(missingMeasurement_firstReadingAfterConfigurationFails);
	RUN_TEST(missingMeasurement_configurationHasNewHotCircuitSensor);
	RUN_TEST(missingMeasurement_configurationIsAppliedWithoutSensor);
	RUN_TEST(missingMeasurement_highChillerLoad);
	RUN_TEST(fullSpeedAtHighChillerLoad_aboveTheLimit);
	RUN_TEST(fullSpeedAtHighChillerLoad_atTheLimit);
	RUN_TEST(fullSpeedAtHighChillerLoad_turnedOff);
	RUN_TEST(speedMeasurement_fanIsRunning);
	RUN_TEST(speedMeasurement_fanHasStopped);
	return UNITY_END();
}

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

// The device cools before the PC start, 0.2 °C above the target. The calculated chiller load is below
// 60 %, but the potentiometer is at its maximum. The fan has 35 % from its load curve.
static void coolBeforePcStart(uint32_t pressTime, int8_t limit)
{
	device.reset();
	board.setDs18b20(COLD_SENSOR, 21.2);
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["StartupPcAfterFeatTargetTemperature"] = true;
	configuration["Data"]["PWMs"][0]["SetToMaxWhenChillerLoad"] = limit;
	device.powerOn(configuration);
	device.run(pressTime);
	device.pressPowerButton(200);
	device.run(6000);
	TEST_ASSERT_TRUE(device.isChillerOn());
	TEST_ASSERT_FALSE(device.isPowerSignalOn());
	TEST_ASSERT_EQUAL(130, device.getPotentiometerValue());
}

// The first calculation of the chiller load takes place after 5 seconds.
static const uint32_t PRESS_TIMES[] = { 1000, 3000, 6000, 21000 };

void fullSpeedAtHighChillerLoad_coolingBeforeThePcStart()
{
	for (uint32_t pressTime : PRESS_TIMES)
	{
		coolBeforePcStart(pressTime, 60);
		TEST_ASSERT_EQUAL(255, board.getPwm(FAN_PWM_PIN));
	}
}

void fullSpeedAtHighChillerLoad_turnedOffWhileCoolingBeforeThePcStart()
{
	for (uint32_t pressTime : PRESS_TIMES)
	{
		coolBeforePcStart(pressTime, -1);
		assertLoad(35);
	}
}

void fullSpeedAtHighChillerLoad_pcIsRunning()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["PWMs"][0]["SetToMaxWhenChillerLoad"] = 60;
	device.setPcVoltage(12);
	device.powerOn(configuration);
	device.run(20000);
	TEST_ASSERT_EQUAL(45, device.getPotentiometerValue());
	assertLoad(35);

	board.setDs18b20(COLD_SENSOR, 23);
	device.run(20000);
	TEST_ASSERT_EQUAL(130, device.getPotentiometerValue());
	TEST_ASSERT_EQUAL(255, board.getPwm(FAN_PWM_PIN));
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
	RUN_TEST(fullSpeedAtHighChillerLoad_aboveTheLimit);
	RUN_TEST(fullSpeedAtHighChillerLoad_atTheLimit);
	RUN_TEST(fullSpeedAtHighChillerLoad_turnedOff);
	RUN_TEST(fullSpeedAtHighChillerLoad_coolingBeforeThePcStart);
	RUN_TEST(fullSpeedAtHighChillerLoad_turnedOffWhileCoolingBeforeThePcStart);
	RUN_TEST(fullSpeedAtHighChillerLoad_pcIsRunning);
	RUN_TEST(speedMeasurement_fanIsRunning);
	RUN_TEST(speedMeasurement_fanHasStopped);
	return UNITY_END();
}

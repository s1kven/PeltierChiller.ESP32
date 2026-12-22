// Tests for openspec/specs/chiller-control/spec.md

#include <Arduino.h>
#include <initializer_list>
#include <unity.h>
#include "Device.h"

void setUp()
{
	device.reset();
}

void tearDown()
{
}

// Returns how long PowerSignal is HIGH during the next 10 seconds.
static uint32_t measurePowerSignal()
{
	uint32_t duration = 0;
	for (uint32_t time = 0; time < 10000; time += 10)
	{
		device.run(10);
		duration += device.isPowerSignalOn() ? 10 : 0;
	}
	return duration;
}

// A fixed target temperature of 21 °C
static DynamicJsonDocument getFixedTemperatureConfiguration()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["ChillerType"] = 1;
	configuration["Data"]["TargetTemperature"] = 21;
	return configuration;
}

// Switches the device on and runs one calculation of the potentiometer value for each
// temperature of the cold circuit.
static void calculateFor(DynamicJsonDocument& configuration, std::initializer_list<float> coldTemperatures)
{
	board.setDs18b20(COLD_SENSOR, *coldTemperatures.begin());
	device.powerOn(configuration);
	for (float temperature : coldTemperatures)
	{
		board.setDs18b20(COLD_SENSOR, temperature);
		device.run(5000);
	}
}

static void setPidFactors(DynamicJsonDocument& configuration, float kp, float ki, float kd)
{
	configuration["Data"]["ChillerSettings"]["Kp"] = kp;
	configuration["Data"]["ChillerSettings"]["Ki"] = ki;
	configuration["Data"]["ChillerSettings"]["Kd"] = kd;
}

// Requirement: PC voltage

static void assertChillerAt11Point5Volts(float threshold, bool isOn)
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["VoltmeterR1"] = 1000;
	configuration["Data"]["VoltmeterR2"] = 150;
	configuration["Data"]["VoltmeterThreshold"] = threshold;
	device.powerOn(configuration);
	board.setMilliVolts(PC_VOLTAGE_PIN, 1500);
	device.run(100);
	TEST_ASSERT_EQUAL(isOn, device.isChillerOn());
}

void pcVoltage_dividerForA12VLine()
{
	assertChillerAt11Point5Volts(11.4, true);
	device.reset();
	assertChillerAt11Point5Volts(11.6, false);
}

// Requirement: Follow the PC power state

void followPcPowerState_pcIsAlreadyOn()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	device.powerOn(configuration);
	device.run(100);
	TEST_ASSERT_FALSE(device.isChillerOn());

	device.setPcVoltage(12);
	device.run(100);

	TEST_ASSERT_TRUE(device.isChillerOn());
	TEST_ASSERT_FALSE(device.isPowerSignalOn());
}

void followPcPowerState_pcTurnsOffWhileRunning()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	device.powerOn(configuration);
	device.setPcVoltage(12);
	device.run(1000);
	TEST_ASSERT_TRUE(device.isChillerOn());

	device.setPcVoltage(0);
	device.run(100);

	TEST_ASSERT_FALSE(device.isChillerOn());
}

void followPcPowerState_pcTurnsOffWhileStopping()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	device.powerOn(configuration);
	device.setPcVoltage(12);
	device.run(1000);
	device.pressPowerButton(300);
	device.run(1000);
	TEST_ASSERT_TRUE(device.isChillerOn());

	device.setPcVoltage(0);
	device.run(100);

	TEST_ASSERT_FALSE(device.isChillerOn());
}

// Requirement: Power button

void powerButton_isHeldAndReleased()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	device.powerOn(configuration);
	device.run(1000);

	board.setLevel(POWER_BUTTON_PIN, LOW);
	device.run(300);
	TEST_ASSERT_FALSE_MESSAGE(device.isChillerOn(), "The press was registered before the release");

	board.setLevel(POWER_BUTTON_PIN, HIGH);
	TEST_ASSERT_UINT32_WITHIN(30, 300, measurePowerSignal());
}

// Requirement: Start the PC

void startPc_immediately()
{
	board.setDs18b20(COLD_SENSOR, 25);
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["StartupPcAfterFeatTargetTemperature"] = false;
	device.powerOn(configuration);
	device.run(6000);

	device.pressPowerButton(3000);
	device.run(20);

	TEST_ASSERT_TRUE(device.isChillerOn());
	TEST_ASSERT_TRUE(device.isPowerSignalOn());
	TEST_ASSERT_UINT32_WITHIN(50, 3000, measurePowerSignal());
}

void startPc_voltageIsIgnoredUntilThePressIsFinished()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	device.powerOn(configuration);
	device.run(1000);
	device.pressPowerButton(3000);

	for (int i = 0; i < 28; i++)
	{
		device.run(100);
		TEST_ASSERT_TRUE(device.isChillerOn());
	}
	device.setPcVoltage(12);
	device.run(5000);

	TEST_ASSERT_TRUE(device.isChillerOn());
	TEST_ASSERT_FALSE(device.isPowerSignalOn());
}

void startPc_coolFirst()
{
	board.setDs18b20(COLD_SENSOR, 25);
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["StartupPcAfterFeatTargetTemperature"] = true;
	device.powerOn(configuration);
	// The target temperature is known only after the first calculation (bug #12).
	device.run(6000);

	device.pressPowerButton(1000);
	device.run(20);
	TEST_ASSERT_TRUE(device.isChillerOn());
	device.run(4980);
	TEST_ASSERT_EQUAL(130, device.getPotentiometerValue());
	TEST_ASSERT_EQUAL(0, measurePowerSignal());
	TEST_ASSERT_TRUE(device.isChillerOn());

	// The target is 21 °C: the room has 25 °C, and TargetTemperature is -4.
	board.setDs18b20(COLD_SENSOR, 21);
	TEST_ASSERT_UINT32_WITHIN(50, 1000, measurePowerSignal());
}

// Requirement: Power button while the PC is on

void powerButtonWhilePcIsOn_pcShutsDown()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	device.powerOn(configuration);
	device.setPcVoltage(12);
	device.run(1000);

	device.pressPowerButton(1000);
	TEST_ASSERT_UINT32_WITHIN(50, 1000, measurePowerSignal());
	TEST_ASSERT_TRUE(device.isChillerOn());

	device.setPcVoltage(0);
	device.run(100);
	TEST_ASSERT_FALSE(device.isChillerOn());
}

void powerButtonWhilePcIsOn_pcIgnoresThePress()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	device.powerOn(configuration);
	device.setPcVoltage(12);
	device.run(1000);

	device.pressPowerButton(1000);
	TEST_ASSERT_UINT32_WITHIN(50, 1000, measurePowerSignal());
	TEST_ASSERT_TRUE(device.isChillerOn());

	device.pressPowerButton(500);
	TEST_ASSERT_UINT32_WITHIN(50, 500, measurePowerSignal());
	TEST_ASSERT_TRUE(device.isChillerOn());
}

// Requirement: Target temperature
// At the target temperature, without an old error, the potentiometer value is PidRatio (45).
// A difference of 1 °C changes it by 50.

void targetTemperature_fixed()
{
	board.setDs18b20(COLD_SENSOR, 18);
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["ChillerType"] = 1;
	configuration["Data"]["TargetTemperature"] = 18;
	device.powerOn(configuration);
	device.run(6000);
	TEST_ASSERT_EQUAL(45, device.getPotentiometerValue());

	device.setRoomTemperature(30);
	device.run(10000);
	TEST_ASSERT_EQUAL(45, device.getPotentiometerValue());
}

void targetTemperature_differenceFromRoom()
{
	device.setRoomTemperature(25);
	board.setDs18b20(COLD_SENSOR, 21);
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["ChillerType"] = 2;
	configuration["Data"]["TargetTemperature"] = -4;
	device.powerOn(configuration);
	device.run(6000);
	TEST_ASSERT_EQUAL(45, device.getPotentiometerValue());

	// The room is 2 °C warmer, so the cold circuit is now too cold.
	device.setRoomTemperature(27);
	device.run(10000);
	TEST_ASSERT_EQUAL(10, device.getPotentiometerValue());
}

void targetTemperature_differenceFromDewPoint()
{
	// The dew point is 14 °C at 25 °C and 50.51 % humidity.
	board.setBme280(BME280_ADDRESS, 25, 50.51, 101325);
	board.setDs18b20(COLD_SENSOR, 16);
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["ChillerType"] = 3;
	configuration["Data"]["TargetTemperature"] = 2;
	device.powerOn(configuration);
	device.run(6000);
	TEST_ASSERT_EQUAL(45, device.getPotentiometerValue());
}

// Requirement: Cooling power control

void coolingPowerControl_oneDegreeTooWarm()
{
	DynamicJsonDocument configuration = getFixedTemperatureConfiguration();
	// After 1 °C too cold and 1 °C too warm the integral is 0 and the error is -1.
	calculateFor(configuration, { 20, 22 });
	device.run(5000);
	TEST_ASSERT_EQUAL(97, device.getPotentiometerValue());
}

void coolingPowerControl_everyComputePidDelay()
{
	DynamicJsonDocument configuration = getFixedTemperatureConfiguration();
	configuration["Data"]["ChillerSettings"]["ComputePidDelay"] = 5000;
	device.powerOn(configuration);
	device.setPcVoltage(12);

	device.run(4990);
	TEST_ASSERT_EQUAL(0, board.i2cMessages.size());
	device.run(10);
	TEST_ASSERT_EQUAL(1, board.i2cMessages.size());
	device.run(15000);
	TEST_ASSERT_EQUAL(4, board.i2cMessages.size());
}

void coolingPowerControl_integralIsLimited()
{
	DynamicJsonDocument configuration = getFixedTemperatureConfiguration();
	setPidFactors(configuration, 0, -1, 0);
	configuration["Data"]["ChillerSettings"]["MinIntegral"] = -30;
	configuration["Data"]["ChillerSettings"]["MaxIntegral"] = 25;

	// The error is -1 and Dt is 20, so the integral is -20 and then -30 instead of -40.
	calculateFor(configuration, { 22 });
	TEST_ASSERT_EQUAL(45 + 20, device.getPotentiometerValue());
	device.run(5000);
	TEST_ASSERT_EQUAL(45 + 30, device.getPotentiometerValue());
	device.run(5000);
	TEST_ASSERT_EQUAL(45 + 30, device.getPotentiometerValue());

	// The error is 1 for a long time, so the integral is 25.
	board.setDs18b20(COLD_SENSOR, 20);
	device.run(50000);
	TEST_ASSERT_EQUAL(45 - 25, device.getPotentiometerValue());
}

void coolingPowerControl_derivative()
{
	DynamicJsonDocument configuration = getFixedTemperatureConfiguration();
	setPidFactors(configuration, 0, 0, -100);

	// The error changes from 0 to -1 within Dt = 20: 100 * 1 / 20 = 5
	calculateFor(configuration, { 21, 22 });
	TEST_ASSERT_EQUAL(45 + 5, device.getPotentiometerValue());
	device.run(5000);
	TEST_ASSERT_EQUAL(45, device.getPotentiometerValue());
}

// Requirement: Potentiometer limits
// getPotentiometerValue() also checks the I2C address, the register and the number of bytes.

static int calculateTwoDegreesTooWarm(uint8_t maximum)
{
	DynamicJsonDocument configuration = getFixedTemperatureConfiguration();
	configuration["Data"]["ChillerSettings"]["MaxPotentiometerValue"] = maximum;
	calculateFor(configuration, { 19, 23 });
	device.run(5000);
	return device.getPotentiometerValue();
}

void potentiometerLimits_valueIsTooHigh()
{
	TEST_ASSERT_EQUAL(149, calculateTwoDegreesTooWarm(200));
	device.reset();
	TEST_ASSERT_EQUAL(130, calculateTwoDegreesTooWarm(130));
}

void potentiometerLimits_valueIsTooLow()
{
	DynamicJsonDocument configuration = getFixedTemperatureConfiguration();
	configuration["Data"]["ChillerSettings"]["MinPotentiometerValue"] = 10;
	// The integral is 0 after two errors of -2 and two of 2: -50 * 2 + 45 = -55
	calculateFor(configuration, { 23, 23, 19, 19 });
	TEST_ASSERT_EQUAL(10, device.getPotentiometerValue());
}

// Requirement: Chiller load
// The load is visible through SetToMaxWhenChillerLoad of a fan: above it, the fan runs at 100 %.

static bool isChillerLoadAbove(uint8_t load, float kp)
{
	device.reset();
	DynamicJsonDocument configuration = getFixedTemperatureConfiguration();
	setPidFactors(configuration, kp, 0, 0);
	configuration["Data"]["PWMs"][0]["SetToMaxWhenChillerLoad"] = load;
	calculateFor(configuration, { 22 });
	device.run(1000);
	return board.getPwm(FAN_PWM_PIN) == 255;
}

void chillerLoad_halfLoad()
{
	// The potentiometer value is 45 + 20 = 65 of 130.
	TEST_ASSERT_TRUE(isChillerLoadAbove(49, -20));
	TEST_ASSERT_EQUAL(65, device.getPotentiometerValue());
	TEST_ASSERT_FALSE(isChillerLoadAbove(50, -20));
}

void chillerLoad_withoutFraction()
{
	// The potentiometer value is 45 + 52 = 97 of 130, which is 74.6 %.
	TEST_ASSERT_TRUE(isChillerLoadAbove(73, -52));
	TEST_ASSERT_EQUAL(97, device.getPotentiometerValue());
	TEST_ASSERT_FALSE(isChillerLoadAbove(74, -52));
}

int main()
{
	UNITY_BEGIN();
	RUN_TEST(pcVoltage_dividerForA12VLine);
	RUN_TEST(followPcPowerState_pcIsAlreadyOn);
	RUN_TEST(followPcPowerState_pcTurnsOffWhileRunning);
	RUN_TEST(followPcPowerState_pcTurnsOffWhileStopping);
	RUN_TEST(powerButton_isHeldAndReleased);
	RUN_TEST(startPc_immediately);
	RUN_TEST(startPc_voltageIsIgnoredUntilThePressIsFinished);
	RUN_TEST(startPc_coolFirst);
	RUN_TEST(powerButtonWhilePcIsOn_pcShutsDown);
	RUN_TEST(powerButtonWhilePcIsOn_pcIgnoresThePress);
	RUN_TEST(targetTemperature_fixed);
	RUN_TEST(targetTemperature_differenceFromRoom);
	RUN_TEST(targetTemperature_differenceFromDewPoint);
	RUN_TEST(coolingPowerControl_oneDegreeTooWarm);
	RUN_TEST(coolingPowerControl_everyComputePidDelay);
	RUN_TEST(coolingPowerControl_integralIsLimited);
	RUN_TEST(coolingPowerControl_derivative);
	RUN_TEST(potentiometerLimits_valueIsTooHigh);
	RUN_TEST(potentiometerLimits_valueIsTooLow);
	RUN_TEST(chillerLoad_halfLoad);
	RUN_TEST(chillerLoad_withoutFraction);
	return UNITY_END();
}

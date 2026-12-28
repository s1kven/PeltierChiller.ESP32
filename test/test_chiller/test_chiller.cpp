// Tests for openspec/specs/chiller-control/spec.md

#include <Arduino.h>
#include <initializer_list>
#include <unity.h>
#include <vector>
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

// The device reads the button every 10 ms, so these tests change it in steps of 10 ms. A level of
// 10 ms is seen once, like a real press of 8 ms.

static const uint8_t BUTTON_MIN_PRESS_TIME = 20;

struct ButtonLevel
{
	int level;
	uint32_t duration;
};

struct ButtonCase
{
	const char* name;
	std::vector<ButtonLevel> levels;
	// From the first to the last contact
	uint32_t pressTime;
};

static void powerOnWithPc(bool isPcOn)
{
	device.reset();
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["Timers"]["ButtonMinPressTime"] = BUTTON_MIN_PRESS_TIME;
	device.powerOn(configuration);
	device.setPcVoltage(isPcOn ? 12 : 0);
	device.run(1000);
}

// Sets the levels one after another, releases the button and checks that nothing happens.
static void assertButtonIsIgnored(const std::vector<ButtonLevel>& levels, bool isPcOn, const char* name)
{
	std::vector<ButtonLevel> allLevels = levels;
	allLevels.push_back({ HIGH, 5000 });
	for (const ButtonLevel& item : allLevels)
	{
		board.setLevel(POWER_BUTTON_PIN, item.level);
		for (uint32_t time = 0; time < item.duration; time += 10)
		{
			device.run(10);
			TEST_ASSERT_FALSE_MESSAGE(device.isPowerSignalOn(), name);
			TEST_ASSERT_EQUAL_MESSAGE(isPcOn, device.isChillerOn(), name);
		}
	}
}

// Sets the levels one after another, releases the button and returns the length of every press that
// is passed on to the PC.
static std::vector<uint32_t> getPassedOnPresses(const std::vector<ButtonLevel>& levels)
{
	std::vector<uint32_t> presses;
	bool wasOn = false;
	std::vector<ButtonLevel> allLevels = levels;
	allLevels.push_back({ HIGH, 5000 });
	for (const ButtonLevel& item : allLevels)
	{
		board.setLevel(POWER_BUTTON_PIN, item.level);
		for (uint32_t time = 0; time < item.duration; time += 10)
		{
			device.run(10);
			bool isOn = device.isPowerSignalOn();
			if (isOn && !wasOn)
			{
				presses.push_back(0);
			}
			if (isOn)
			{
				presses.back() += 10;
			}
			wasOn = isOn;
		}
	}
	return presses;
}

static void assertOnePress(const std::vector<ButtonCase>& cases)
{
	for (bool isPcOn : { false, true })
	{
		for (const ButtonCase& item : cases)
		{
			powerOnWithPc(isPcOn);
			std::vector<uint32_t> presses = getPassedOnPresses(item.levels);
			TEST_ASSERT_EQUAL_MESSAGE(1, presses.size(), item.name);
			TEST_ASSERT_UINT32_WITHIN_MESSAGE(30, item.pressTime, presses[0], item.name);
		}
	}
}

void powerButton_isPressedFor8Milliseconds()
{
	for (bool isPcOn : { false, true })
	{
		powerOnWithPc(isPcOn);
		assertButtonIsIgnored({ { LOW, 8 } }, isPcOn, "8 ms");
	}
}

void powerButton_isPressedForTheMinimumTime()
{
	for (bool isPcOn : { false, true })
	{
		powerOnWithPc(isPcOn);
		assertButtonIsIgnored({ { LOW, BUTTON_MIN_PRESS_TIME } }, isPcOn, "ButtonMinPressTime");
	}
}

void powerButton_isPressedLongerThanTheMinimumTime()
{
	assertOnePress({
		{ "30 ms", { { LOW, BUTTON_MIN_PRESS_TIME + 10 } }, BUTTON_MIN_PRESS_TIME + 10 },
		{ "300 ms", { { LOW, 300 } }, 300 },
		{ "5 s", { { LOW, 5000 } }, 5000 }
	});
}

void powerButton_contactBounceAtTheStart()
{
	assertOnePress({
		{ "Once", { { LOW, 10 }, { HIGH, 10 }, { LOW, 280 } }, 300 },
		{ "Twice", { { LOW, 10 }, { HIGH, 10 }, { LOW, 10 }, { HIGH, 10 }, { LOW, 960 } }, 1000 },
		{ "Long gap", { { LOW, 10 }, { HIGH, 20 }, { LOW, 270 } }, 300 },
		{ "Long contact", { { LOW, 20 }, { HIGH, 10 }, { LOW, 270 } }, 300 }
	});
}

void powerButton_contactBounceAtTheEnd()
{
	assertOnePress({
		{ "Once", { { LOW, 300 }, { HIGH, 10 }, { LOW, 10 } }, 320 },
		{ "Twice", { { LOW, 1000 }, { HIGH, 10 }, { LOW, 10 }, { HIGH, 10 }, { LOW, 10 } }, 1040 },
		{ "Long gap", { { LOW, 300 }, { HIGH, 20 }, { LOW, 10 } }, 330 },
		{ "Long contact", { { LOW, 300 }, { HIGH, 20 }, { LOW, 20 } }, 340 }
	});
}

void powerButton_isDisturbedWhileReleased()
{
	std::vector<ButtonLevel> oneSecond;
	for (int i = 0; i < 50; i++)
	{
		oneSecond.push_back({ LOW, 10 });
		oneSecond.push_back({ HIGH, 10 });
	}
	for (bool isPcOn : { false, true })
	{
		powerOnWithPc(isPcOn);
		assertButtonIsIgnored(oneSecond, isPcOn, "50 Hz");
		assertButtonIsIgnored({ { LOW, 10 }, { HIGH, 100 }, { LOW, 10 } }, isPcOn, "Twice within 100 ms");
		assertButtonIsIgnored({ { LOW, 20 }, { HIGH, 10 }, { LOW, 20 } }, isPcOn, "20 ms twice");
	}
}

void powerButton_isDisturbedWhileHeld()
{
	assertOnePress({
		{ "Once", { { LOW, 150 }, { HIGH, 10 }, { LOW, 140 } }, 300 },
		{ "Shortly after the start", { { LOW, 30 }, { HIGH, 10 }, { LOW, 260 } }, 300 },
		{ "Shortly before the end", { { LOW, 280 }, { HIGH, 10 }, { LOW, 10 } }, 300 },
		{ "In a long press", { { LOW, 1000 }, { HIGH, 10 }, { LOW, 2000 }, { HIGH, 10 }, { LOW, 1980 } }, 5000 }
	});
}

// The sensors are read in the same task, so the button is sometimes not read for much longer than
// 10 ms. The time between two readings is then not the time the button was held.
void powerButton_isPressedShortlyWhileTheSensorsAreRead()
{
	for (bool isPcOn : { false, true })
	{
		for (uint32_t pressTime : { 8, 20 })
		{
			powerOnWithPc(isPcOn);
			board.setLevel(POWER_BUTTON_PIN, LOW);
			device.run(pressTime);
			board.addTime(120);
			assertButtonIsIgnored({}, isPcOn, pressTime == 8 ? "8 ms" : "20 ms");
		}
	}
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

// Every ChillerType with a target of 21 °C, and presses at different times after power-on
struct CoolFirstCase
{
	uint8_t chillerType;
	float targetTemperature;
	uint32_t pressTime;
	char name[60];
};

static std::vector<CoolFirstCase> getCoolFirstCases()
{
	std::vector<CoolFirstCase> cases;
	for (uint8_t chillerType : { 1, 2, 3 })
	{
		for (uint32_t pressTime : { 0, 500, 1500, 2500, 4000, 4900, 5100, 9000 })
		{
			// The room has 25 °C and a dew point of 14 °C.
			CoolFirstCase item = { chillerType, chillerType == 1 ? 21.0f : chillerType == 2 ? -4.0f : 7.0f, pressTime, "" };
			snprintf(item.name, sizeof(item.name), "ChillerType %d, pressed after %d ms", chillerType, (int)pressTime);
			cases.push_back(item);
		}
	}
	return cases;
}

static DynamicJsonDocument getCoolFirstConfiguration(uint8_t chillerType, float targetTemperature)
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["ChillerType"] = chillerType;
	configuration["Data"]["TargetTemperature"] = targetTemperature;
	configuration["Data"]["StartupPcAfterFeatTargetTemperature"] = true;
	return configuration;
}

static void pressAfterPowerOn(const CoolFirstCase& item, float coldTemperature)
{
	device.reset();
	board.setBme280(BME280_ADDRESS, 25, 50.51, 101325);
	board.setDs18b20(COLD_SENSOR, coldTemperature);
	DynamicJsonDocument configuration = getCoolFirstConfiguration(item.chillerType, item.targetTemperature);
	device.powerOn(configuration);
	device.run(item.pressTime);
	device.pressPowerButton(200);
}

void startPc_pressedAfterPowerOnAboveTheTarget()
{
	for (const CoolFirstCase& item : getCoolFirstCases())
	{
		pressAfterPowerOn(item, 21.5);
		TEST_ASSERT_EQUAL_MESSAGE(0, measurePowerSignal(), item.name);
		TEST_ASSERT_EQUAL_MESSAGE(0, measurePowerSignal(), item.name);
		TEST_ASSERT_TRUE_MESSAGE(device.isChillerOn(), item.name);

		board.setDs18b20(COLD_SENSOR, 20.9);
		TEST_ASSERT_UINT32_WITHIN_MESSAGE(50, 200, measurePowerSignal(), item.name);
	}
}

void startPc_pressedAfterPowerOnAtTheTarget()
{
	for (const CoolFirstCase& item : getCoolFirstCases())
	{
		// The dew point is not exactly 14 °C.
		pressAfterPowerOn(item, item.chillerType == 3 ? 20.95 : 21);
		TEST_ASSERT_UINT32_WITHIN_MESSAGE(50, 200, measurePowerSignal(), item.name);
	}
}

void startPc_pressedAfterPowerOnBelowTheTarget()
{
	for (const CoolFirstCase& item : getCoolFirstCases())
	{
		pressAfterPowerOn(item, 15);
		TEST_ASSERT_UINT32_WITHIN_MESSAGE(50, 200, measurePowerSignal(), item.name);
	}
}

void startPc_targetFollowsTheRoomWhileCooling()
{
	board.setDs18b20(COLD_SENSOR, 23);
	DynamicJsonDocument configuration = getCoolFirstConfiguration(2, -4);
	device.powerOn(configuration);
	device.pressPowerButton(200);
	TEST_ASSERT_EQUAL(0, measurePowerSignal());

	device.setRoomTemperature(27);
	TEST_ASSERT_UINT32_WITHIN(50, 200, measurePowerSignal());
}

void startPc_pressIsFinishedWhenTheColdCircuitWarmsUp()
{
	DynamicJsonDocument configuration = getCoolFirstConfiguration(2, -4);
	device.powerOn(configuration);
	device.run(6000);
	device.pressPowerButton(6000);
	device.run(20);
	TEST_ASSERT_TRUE(device.isPowerSignalOn());

	board.setDs18b20(COLD_SENSOR, 25);
	TEST_ASSERT_UINT32_WITHIN(50, 6000, measurePowerSignal());
}

// Until a sensor has been measured, its temperature is unknown and must not start the PC. The cold
// circuit has 25 °C and the target is 21 °C in these tests.

static void assertPcStartsOnlyAfterCooling(DynamicJsonDocument& configuration, void (*setColdTemperature)(float))
{
	setColdTemperature(25);
	device.powerOn(configuration);
	device.pressPowerButton(200);
	TEST_ASSERT_EQUAL(0, measurePowerSignal());
	setColdTemperature(20);
	TEST_ASSERT_UINT32_WITHIN(50, 200, measurePowerSignal());
}

static void setColdBme280(float temperature)
{
	board.setBme280(BME280_ADDRESS, temperature, 50, 101325);
}

static void setColdDs18b20(float temperature)
{
	board.setDs18b20(COLD_SENSOR, temperature);
}

void startPc_coldCircuitIsNotMeasuredYet()
{
	DynamicJsonDocument configuration = getCoolFirstConfiguration(1, 21);
	configuration["Data"]["TemperatureSensors"]["BME280"]["Items"][0]["Target"] = 3;
	configuration["Data"]["TemperatureSensors"]["DS18B20"]["Items"].remove(1);
	assertPcStartsOnlyAfterCooling(configuration, setColdBme280);
}

// A DS18B20 contains 85 °C before its first conversion, so the target would be 81 °C.
void startPc_roomIsNotMeasuredYet()
{
	DynamicJsonDocument configuration = getCoolFirstConfiguration(2, -4);
	configuration["Data"]["TemperatureSensors"]["BME280"]["Items"][0]["Target"] = 3;
	configuration["Data"]["TemperatureSensors"]["DS18B20"]["Items"].remove(1);
	assertPcStartsOnlyAfterCooling(configuration, setColdBme280);
}

// DS18B20 and BME280 are not read in the first second.
void startPc_sensorsAreRequestedInTheFirstSecond()
{
	DynamicJsonDocument configuration = getCoolFirstConfiguration(1, 21);
	configuration["Data"]["Timers"]["TemperatureSensorsRequestDelay"] = 100;
	assertPcStartsOnlyAfterCooling(configuration, setColdDs18b20);
}

// A sensor that is not connected or has a short circuit is never measured.

static const uint8_t NTC_PIN = 34;
static const Ds18b20Address SECOND_COLD_SENSOR = {{ 40, 5, 5, 5, 5, 5, 5, 100 }};

static void addSecondColdSensor(DynamicJsonDocument& configuration)
{
	JsonObject second = configuration["Data"]["TemperatureSensors"]["DS18B20"]["Items"].createNestedObject();
	for (uint8_t value : SECOND_COLD_SENSOR)
	{
		second["Address"].add(value);
	}
	second["Name"] = "Second cold";
	second["Target"] = 3;
}

static void assertPcDoesNotStart(DynamicJsonDocument& configuration)
{
	device.powerOn(configuration);
	device.pressPowerButton(200);
	device.run(20);
	TEST_ASSERT_TRUE(device.isChillerOn());
	TEST_ASSERT_EQUAL(0, measurePowerSignal());
	TEST_ASSERT_EQUAL(0, measurePowerSignal());
	TEST_ASSERT_FALSE(device.isChillerOn());
}

void startPc_coldDs18b20IsNotConnected()
{
	board.setDs18b20(COLD_SENSOR, -127);
	DynamicJsonDocument configuration = getCoolFirstConfiguration(1, 21);
	assertPcDoesNotStart(configuration);
}

// The start is cancelled after 9 seconds, and a new temperature is known after up to 4 seconds.
void startPc_coldDs18b20IsConnectedAfterThePress()
{
	board.setDs18b20(COLD_SENSOR, -127);
	DynamicJsonDocument configuration = getCoolFirstConfiguration(1, 21);
	device.powerOn(configuration);
	device.run(10000);
	device.pressPowerButton(200);
	device.run(4000);
	TEST_ASSERT_TRUE(device.isChillerOn());
	TEST_ASSERT_FALSE(device.isPowerSignalOn());

	board.setDs18b20(COLD_SENSOR, 20);
	TEST_ASSERT_UINT32_WITHIN(50, 200, measurePowerSignal());
	TEST_ASSERT_FALSE(device.isPowerSignalOn());
}

void startPc_oneOfTwoColdSensorsIsNotConnected()
{
	board.setDs18b20(COLD_SENSOR, 25);
	board.setDs18b20(SECOND_COLD_SENSOR, -127);
	DynamicJsonDocument configuration = getCoolFirstConfiguration(1, 21);
	addSecondColdSensor(configuration);
	assertPcDoesNotStart(configuration);
}

void startPc_coldBme280IsNotConnected()
{
	// The library returns 0 for everything.
	board.setBme280(BME280_ADDRESS, 0, 0, 0);
	DynamicJsonDocument configuration = getCoolFirstConfiguration(1, 21);
	configuration["Data"]["TemperatureSensors"]["BME280"]["Items"][0]["Target"] = 3;
	configuration["Data"]["TemperatureSensors"]["DS18B20"]["Items"].remove(1);
	assertPcDoesNotStart(configuration);
}

void startPc_coldNtcHasAShortCircuit()
{
	DynamicJsonDocument configuration = getCoolFirstConfiguration(1, 21);
	configuration["Data"]["TemperatureSensors"]["DS18B20"]["Items"].remove(1);
	JsonObject ntc = configuration["Data"]["TemperatureSensors"].createNestedObject("NTC");
	ntc["AdcResolution"] = 12;
	JsonObject item = ntc.createNestedArray("Items").createNestedObject();
	item["Address"] = NTC_PIN;
	item["Name"] = "Cold";
	item["Target"] = 3;
	item["Resistance"] = 10000;
	item["ResistanceNTC"] = 10000;
	item["BCoefficient"] = 3950;
	item["BaseTemperature"] = 25;
	item["SupplyVoltage"] = 3.3;

	board.setAnalog(NTC_PIN, 0);
	assertPcDoesNotStart(configuration);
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

// Requirement: Start of the cooling power control

static const uint8_t UPDATE_AND_APPLY_CONFIGURATION = 52;
static const uint8_t UPDATE_TEMP_CONFIGURATION = 53;
static const uint8_t RESET_TEMP_CONFIGURATION = 54;

// Switches the device on with the PC running and waits for the first calculations.
static void powerOnWithRunningPc(DynamicJsonDocument& configuration)
{
	device.powerOn(configuration);
	device.setPcVoltage(12);
	device.run(20000);
}

// Checks the potentiometer after every round of the control, so no written value is missed.
static void assertValueStays(int value, uint32_t milliseconds)
{
	for (uint32_t time = 0; time < milliseconds; time += 10)
	{
		TEST_ASSERT_EQUAL(value, device.getPotentiometerValue());
		device.run(10);
	}
	TEST_ASSERT_EQUAL(value, device.getPotentiometerValue());
}

// Checks that the potentiometer changes from the first value to the second without any other value,
// and returns after how many milliseconds.
static uint32_t measureChange(int from, int to)
{
	uint32_t time = 0;
	while (device.getPotentiometerValue() != to)
	{
		TEST_ASSERT_EQUAL(from, device.getPotentiometerValue());
		TEST_ASSERT_LESS_THAN_MESSAGE(60000, time, "The potentiometer value did not change");
		device.run(10);
		time += 10;
	}
	return time;
}

void startOfCoolingPowerControl_deviceIsSwitchedOn()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["ChillerSettings"]["ComputePidDelay"] = 5000;
	device.powerOn(configuration);
	device.setPcVoltage(12);

	device.run(4990);
	TEST_ASSERT_EQUAL(0, board.i2cMessages.size());
	device.run(10);
	TEST_ASSERT_EQUAL(1, board.i2cMessages.size());
	TEST_ASSERT_EQUAL(45, device.getPotentiometerValue());
}

void startOfCoolingPowerControl_configurationIsAppliedAtTheTarget()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	powerOnWithRunningPc(configuration);

	for (uint8_t requestType : { UPDATE_TEMP_CONFIGURATION, RESET_TEMP_CONFIGURATION, UPDATE_AND_APPLY_CONFIGURATION })
	{
		TEST_ASSERT_TRUE(device.send(requestType, configuration)["Success"]);
		uint32_t writesBefore = board.i2cMessages.size();
		assertValueStays(45, 100);
		TEST_ASSERT_EQUAL_MESSAGE(writesBefore + 1, board.i2cMessages.size(), "The first calculation is not at once");
		assertValueStays(45, 23000);
	}
}

void startOfCoolingPowerControl_oldValuesAreNotUsed()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	powerOnWithRunningPc(configuration);
	board.setDs18b20(COLD_SENSOR, 23);
	device.run(120000);
	board.setDs18b20(COLD_SENSOR, 21);
	device.run(20000);
	// The integral is -450, and Ki is -0.1.
	TEST_ASSERT_EQUAL(45 + 45, device.getPotentiometerValue());

	device.send(UPDATE_TEMP_CONFIGURATION, configuration);

	measureChange(90, 45);
	assertValueStays(45, 20000);
}

// Requirement: Measurements for the cooling power

static void setRoomBme280(float temperature, float humidity, float pressure)
{
	board.setBme280(BME280_ADDRESS, temperature, humidity, pressure);
}

void measurements_roomSensorIsNotNeeded()
{
	DynamicJsonDocument configuration = getFixedTemperatureConfiguration();
	powerOnWithRunningPc(configuration);

	board.setDs18b20(ROOM_SENSOR, -127);
	setRoomBme280(0, 0, 0);
	assertValueStays(45, 30000);

	board.setDs18b20(COLD_SENSOR, 25);
	device.run(10000);
	TEST_ASSERT_EQUAL(130, device.getPotentiometerValue());
}

void measurements_humidityIsNotNeeded()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["ChillerType"] = 2;
	powerOnWithRunningPc(configuration);

	setRoomBme280(25, 0, 101325);
	assertValueStays(45, 30000);
}

void measurements_oneOfTwoColdSensorsIsNotConnected()
{
	board.setDs18b20(SECOND_COLD_SENSOR, 21);
	DynamicJsonDocument configuration = getFixedTemperatureConfiguration();
	addSecondColdSensor(configuration);
	powerOnWithRunningPc(configuration);

	// The other one is much too warm.
	board.setDs18b20(SECOND_COLD_SENSOR, -127);
	board.setDs18b20(COLD_SENSOR, 200);
	measureChange(45, 10);
	assertValueStays(10, 30000);
}

// The average of the two sensors would be a normal temperature.
void measurements_temperatureIsOutsideTheRange()
{
	board.setDs18b20(SECOND_COLD_SENSOR, 21);
	DynamicJsonDocument configuration = getFixedTemperatureConfiguration();
	addSecondColdSensor(configuration);
	powerOnWithRunningPc(configuration);

	board.setDs18b20(SECOND_COLD_SENSOR, 126);
	board.setDs18b20(COLD_SENSOR, -84);
	measureChange(45, 10);
	assertValueStays(10, 30000);
}

void measurements_ds18b20ReportsItsStartValue()
{
	DynamicJsonDocument configuration = getFixedTemperatureConfiguration();
	powerOnWithRunningPc(configuration);

	board.setDs18b20(COLD_SENSOR, 85);
	measureChange(45, 10);
	assertValueStays(10, 30000);
}

// Requirement: Cooling power without a measurement
// The DS18B20 of the simulated board shows a change at the second reading, after up to 4 seconds.

static const uint32_t READING_TIME = 4000;
static const uint32_t COMPUTE_PID_DELAY = 5000;

// A cold circuit sensor that the device has not used before, 1 °C too warm
void withoutMeasurement_sensorIsNotMeasuredYet()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	powerOnWithRunningPc(configuration);

	board.setDs18b20(SECOND_COLD_SENSOR, 22);
	for (size_t i = 0; i < SECOND_COLD_SENSOR.size(); i++)
	{
		configuration["Data"]["TemperatureSensors"]["DS18B20"]["Items"][1]["Address"][i] = SECOND_COLD_SENSOR[i];
	}
	device.send(UPDATE_TEMP_CONFIGURATION, configuration);

	// The first reading returns 85 °C, the second one 22 °C after 2000 ms. The error is -1 and the
	// integral -20: 50 + 2 + 5 + 45 = 102
	TEST_ASSERT_UINT32_WITHIN(20, 2010, measureChange(45, 102));
}

void withoutMeasurement_sensorIsNotMeasuredYetAfterPowerOn()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["Timers"]["TemperatureSensorsRequestDelay"] = 4000;
	device.powerOn(configuration);
	device.setPcVoltage(12);

	// The second reading is after 8000 ms.
	device.run(8000);
	TEST_ASSERT_EQUAL(0, board.i2cMessages.size());
	device.run(10);
	TEST_ASSERT_EQUAL(45, device.getPotentiometerValue());
}

// The readings are every 2 seconds and the calculations every 5 seconds, so 10 seconds contain
// every combination of both.
void withoutMeasurement_oneReadingFails()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	powerOnWithRunningPc(configuration);

	for (int i = 0; i < 20; i++)
	{
		board.setDs18b20(COLD_SENSOR, -127);
		assertValueStays(45, 2000);
		board.setDs18b20(COLD_SENSOR, 21);
		assertValueStays(45, 8500);
	}
}

struct LostSensorCase
{
	const char* name;
	uint8_t chillerType;
	float targetTemperature;
	float coldTemperature;
	void (*disconnect)();
};

static const LostSensorCase LOST_SENSOR_CASES[] = {
	{ "Cold circuit, ChillerType 1", 1, 21, 21, []() { board.setDs18b20(COLD_SENSOR, -127); } },
	{ "Cold circuit, ChillerType 2", 2, -4, 21, []() { board.setDs18b20(COLD_SENSOR, -127); } },
	{ "Room DS18B20, ChillerType 2", 2, -4, 21, []() { board.setDs18b20(ROOM_SENSOR, -127); } },
	{ "Room BME280, ChillerType 2", 2, -4, 21, []() { setRoomBme280(0, 0, 0); } },
	{ "Room DS18B20, ChillerType 3", 3, 2, 16, []() { board.setDs18b20(ROOM_SENSOR, -127); } },
	{ "Room BME280, ChillerType 3", 3, 2, 16, []() { setRoomBme280(0, 0, 0); } },
	// Only one of the values cannot be read. There is no dew point without the humidity.
	{ "Room humidity, ChillerType 3", 3, 2, 16, []() { setRoomBme280(25, 0, 101325); } }
};

static void connectSensors(const LostSensorCase& item)
{
	board.setDs18b20(COLD_SENSOR, item.coldTemperature);
	board.setDs18b20(ROOM_SENSOR, 25);
	// A dew point of 14 °C
	setRoomBme280(25, 50.51, 101325);
}

void withoutMeasurement_sensorIsLostAndConnectedAgain()
{
	for (const LostSensorCase& item : LOST_SENSOR_CASES)
	{
		device.reset();
		connectSensors(item);
		DynamicJsonDocument configuration = getBaseConfiguration();
		configuration["Data"]["ChillerType"] = item.chillerType;
		configuration["Data"]["TargetTemperature"] = item.targetTemperature;
		powerOnWithRunningPc(configuration);

		item.disconnect();
		TEST_ASSERT_LESS_OR_EQUAL_MESSAGE(READING_TIME + 2 * COMPUTE_PID_DELAY, measureChange(45, 10), item.name);
		uint32_t writesBefore = board.i2cMessages.size();
		assertValueStays(10, 60000);
		TEST_ASSERT_LESS_OR_EQUAL_MESSAGE(12, board.i2cMessages.size() - writesBefore, item.name);
		TEST_ASSERT_TRUE_MESSAGE(device.isChillerOn(), item.name);

		connectSensors(item);
		TEST_ASSERT_LESS_OR_EQUAL_MESSAGE(READING_TIME + 10, measureChange(10, 45), item.name);
		assertValueStays(45, 30000);
	}
}

void withoutMeasurement_integralIsKept()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	powerOnWithRunningPc(configuration);
	board.setDs18b20(COLD_SENSOR, 23);
	device.run(120000);
	board.setDs18b20(COLD_SENSOR, 21);
	device.run(20000);
	TEST_ASSERT_EQUAL(45 + 45, device.getPotentiometerValue());

	board.setDs18b20(COLD_SENSOR, -127);
	measureChange(90, 10);
	board.setDs18b20(COLD_SENSOR, 21);
	measureChange(10, 90);
	assertValueStays(90, 20000);
}

// Requirement: Cancel the start without a measurement

// ComputePidDelay + 2 * TemperatureSensorsRequestDelay of the base configuration
static const uint32_t START_WAITING_TIME = 9000;

// Checks in every round that the device cools at full power and does not start the PC.
static void assertCoolsBeforeStart(uint32_t milliseconds, const char* name)
{
	for (uint32_t time = 0; time < milliseconds; time += 10)
	{
		device.run(10);
		TEST_ASSERT_TRUE_MESSAGE(device.isChillerOn(), name);
		TEST_ASSERT_FALSE_MESSAGE(device.isPowerSignalOn(), name);
		TEST_ASSERT_EQUAL_MESSAGE(130, device.getPotentiometerValue(), name);
	}
}

// Checks in every round that the chiller is off and the PC is not started.
static void assertStaysOff(uint32_t milliseconds, const char* name)
{
	for (uint32_t time = 0; time < milliseconds; time += 10)
	{
		device.run(10);
		TEST_ASSERT_FALSE_MESSAGE(device.isChillerOn(), name);
		TEST_ASSERT_FALSE_MESSAGE(device.isPowerSignalOn(), name);
	}
}

// Returns after how many milliseconds the start is cancelled.
static uint32_t measureTimeUntilCancel(const char* name)
{
	uint32_t time = 0;
	while (device.isChillerOn())
	{
		TEST_ASSERT_FALSE_MESSAGE(device.isPowerSignalOn(), name);
		TEST_ASSERT_LESS_THAN_MESSAGE(60000, time, name);
		device.run(10);
		time += 10;
	}
	TEST_ASSERT_EQUAL_MESSAGE(10, device.getPotentiometerValue(), name);
	return time;
}

// The cold circuit is 4 °C too warm in this configuration.
static DynamicJsonDocument prepareCooling(const LostSensorCase& item)
{
	device.reset();
	connectSensors(item);
	board.setDs18b20(COLD_SENSOR, item.coldTemperature + 4);
	return getCoolFirstConfiguration(item.chillerType, item.targetTemperature);
}

static void startCooling(DynamicJsonDocument& configuration, const char* name)
{
	device.powerOn(configuration);
	device.run(15000);
	device.pressPowerButton(200);
	device.run(20);
	assertCoolsBeforeStart(10000, name);
}

static void startCooling(const LostSensorCase& item)
{
	DynamicJsonDocument configuration = prepareCooling(item);
	startCooling(configuration, item.name);
}

static const LostSensorCase& LOST_COLD_SENSOR = LOST_SENSOR_CASES[0];

void cancelStart_sensorIsLost()
{
	for (const LostSensorCase& item : LOST_SENSOR_CASES)
	{
		startCooling(item);
		item.disconnect();
		uint32_t time = measureTimeUntilCancel(item.name);
		TEST_ASSERT_GREATER_OR_EQUAL_MESSAGE(START_WAITING_TIME, time, item.name);
		TEST_ASSERT_LESS_OR_EQUAL_MESSAGE(READING_TIME + START_WAITING_TIME + 20, time, item.name);

		assertStaysOff(60000, item.name);
		TEST_ASSERT_EQUAL_MESSAGE(10, device.getPotentiometerValue(), item.name);
	}
}

void cancelStart_waitingTime()
{
	static const uint32_t DELAYS[][2] = { { 5000, 2000 }, { 1000, 2000 }, { 5000, 4000 }, { 20000, 1000 } };
	for (const uint32_t (&delays)[2] : DELAYS)
	{
		char name[60];
		snprintf(name, sizeof(name), "ComputePidDelay %d, sensors %d", (int)delays[0], (int)delays[1]);
		DynamicJsonDocument configuration = prepareCooling(LOST_COLD_SENSOR);
		configuration["Data"]["ChillerSettings"]["ComputePidDelay"] = delays[0];
		configuration["Data"]["Timers"]["TemperatureSensorsRequestDelay"] = delays[1];
		device.powerOn(configuration);
		device.run(30000);
		device.pressPowerButton(200);
		device.run(20000);

		LOST_COLD_SENSOR.disconnect();
		uint32_t timeUntilFailedReading = 0;
		while (device.getStatus(1)["Data"]["TemperatureSensors"][1]["Temperature"].as<float>() != -127)
		{
			TEST_ASSERT_LESS_THAN_MESSAGE(10000, timeUntilFailedReading, name);
			device.run(10);
			timeUntilFailedReading += 10;
		}
		TEST_ASSERT_UINT32_WITHIN_MESSAGE(20, delays[0] + 2 * delays[1], measureTimeUntilCancel(name), name);
	}
}

void cancelStart_roomSensorIsNotNeeded()
{
	startCooling(LOST_COLD_SENSOR);
	board.setDs18b20(ROOM_SENSOR, -127);
	setRoomBme280(0, 0, 0);
	assertCoolsBeforeStart(60000, "ChillerType 1");

	board.setDs18b20(COLD_SENSOR, 21);
	TEST_ASSERT_UINT32_WITHIN(50, 200, measurePowerSignal());
}

void cancelStart_sensorIsNotConnectedWhenTheButtonIsPressed()
{
	for (const LostSensorCase& item : LOST_SENSOR_CASES)
	{
		DynamicJsonDocument configuration = prepareCooling(item);
		item.disconnect();
		device.powerOn(configuration);
		device.run(20000);
		TEST_ASSERT_FALSE_MESSAGE(device.isChillerOn(), item.name);

		device.pressPowerButton(200);
		device.run(20);
		TEST_ASSERT_TRUE_MESSAGE(device.isChillerOn(), item.name);
		TEST_ASSERT_UINT32_WITHIN_MESSAGE(20, START_WAITING_TIME, measureTimeUntilCancel(item.name), item.name);
		assertStaysOff(60000, item.name);
	}
}

// The readings are every 2 seconds, so 8 seconds without the sensor are four failed readings.
void cancelStart_readingsFail()
{
	for (uint32_t computePidDelay : { 1000, 5000 })
	{
		// With 1000 the device waits for 5 seconds, which is still longer than one failed reading.
		uint32_t failingTime = computePidDelay == 1000 ? 2000 : 8000;
		for (const LostSensorCase& item : LOST_SENSOR_CASES)
		{
			DynamicJsonDocument configuration = prepareCooling(item);
			configuration["Data"]["ChillerSettings"]["ComputePidDelay"] = computePidDelay;
			startCooling(configuration, item.name);
			for (int i = 0; i < 8; i++)
			{
				item.disconnect();
				assertCoolsBeforeStart(failingTime, item.name);
				connectSensors(item);
				board.setDs18b20(COLD_SENSOR, item.coldTemperature + 4);
				// Enough for one successful reading, at a different time in every round
				assertCoolsBeforeStart(2250, item.name);
			}

			connectSensors(item);
			// The calculated dew point is not exactly 14 °C.
			board.setDs18b20(COLD_SENSOR, item.coldTemperature - 0.1);
			TEST_ASSERT_UINT32_WITHIN_MESSAGE(50, 200, measurePowerSignal(), item.name);
		}
	}
}

void cancelStart_buttonIsPressedRightAfterPowerOn()
{
	for (uint32_t sensorsDelay : { 1000, 2000, 4000, 6000 })
	{
		for (uint32_t computePidDelay : { 1000, 5000 })
		{
			for (uint32_t pressTime : { 0, 500, 1500 })
			{
				char name[80];
				snprintf(name, sizeof(name), "Sensors %d, ComputePidDelay %d, pressed after %d ms",
					(int)sensorsDelay, (int)computePidDelay, (int)pressTime);
				device.reset();
				board.setDs18b20(COLD_SENSOR, 20);
				DynamicJsonDocument configuration = getCoolFirstConfiguration(1, 21);
				configuration["Data"]["Timers"]["TemperatureSensorsRequestDelay"] = sensorsDelay;
				configuration["Data"]["ChillerSettings"]["ComputePidDelay"] = computePidDelay;
				device.powerOn(configuration);
				device.run(pressTime);
				device.pressPowerButton(200);
				uint32_t duration = measurePowerSignal();
				duration += measurePowerSignal();
				TEST_ASSERT_UINT32_WITHIN_MESSAGE(50, 200, duration, name);
			}
		}
	}
}

void cancelStart_sensorIsConnectedAgain()
{
	for (const LostSensorCase& item : LOST_SENSOR_CASES)
	{
		startCooling(item);
		item.disconnect();
		measureTimeUntilCancel(item.name);

		connectSensors(item);
		board.setDs18b20(COLD_SENSOR, item.coldTemperature - 0.1);
		assertStaysOff(60000, item.name);

		device.pressPowerButton(300);
		TEST_ASSERT_UINT32_WITHIN_MESSAGE(50, 300, measurePowerSignal(), item.name);
	}
}

void cancelStart_pcWasTurnedOnInAnotherWay()
{
	for (const LostSensorCase& item : LOST_SENSOR_CASES)
	{
		startCooling(item);
		item.disconnect();
		device.setPcVoltage(12);
		for (uint32_t time = 0; time < 60000; time += 10)
		{
			if (time == 30000)
			{
				TEST_ASSERT_EQUAL_MESSAGE(10, device.getPotentiometerValue(), item.name);
				connectSensors(item);
			}
			device.run(10);
			TEST_ASSERT_TRUE_MESSAGE(device.isChillerOn(), item.name);
			TEST_ASSERT_FALSE_MESSAGE(device.isPowerSignalOn(), item.name);
		}
		// The device follows the PC again.
		device.setPcVoltage(0);
		device.run(100);
		TEST_ASSERT_FALSE_MESSAGE(device.isChillerOn(), item.name);
	}
}

void cancelStart_pressIsAlreadyPassedOn()
{
	for (bool isCoolingFirst : { true, false })
	{
		device.reset();
		board.setDs18b20(COLD_SENSOR, 20);
		DynamicJsonDocument configuration = getCoolFirstConfiguration(1, 21);
		configuration["Data"]["StartupPcAfterFeatTargetTemperature"] = isCoolingFirst;
		device.powerOn(configuration);
		device.run(10000);
		device.pressPowerButton(18000);
		device.run(20);
		TEST_ASSERT_TRUE(device.isPowerSignalOn());

		board.setDs18b20(COLD_SENSOR, -127);
		uint32_t duration = measurePowerSignal();
		duration += measurePowerSignal();
		TEST_ASSERT_UINT32_WITHIN(50, 18000, duration);
	}
}

// Without cooling first, a missing measurement never matters, also when the delays are missing in
// the configuration and therefore 0.
void cancelStart_optionIsOff()
{
	board.setDs18b20(COLD_SENSOR, -127);
	DynamicJsonDocument configuration = getCoolFirstConfiguration(1, 21);
	configuration["Data"]["StartupPcAfterFeatTargetTemperature"] = false;
	configuration["Data"]["Timers"]["TemperatureSensorsRequestDelay"] = 0;
	configuration["Data"]["ChillerSettings"]["ComputePidDelay"] = 0;
	device.powerOn(configuration);
	device.run(10000);
	device.pressPowerButton(200);
	TEST_ASSERT_UINT32_WITHIN(50, 200, measurePowerSignal());
}

void cancelStart_allSensorsWork()
{
	startCooling(LOST_COLD_SENSOR);
	assertCoolsBeforeStart(1800000, "30 minutes");
	board.setDs18b20(COLD_SENSOR, 21);
	TEST_ASSERT_UINT32_WITHIN(50, 200, measurePowerSignal());
}

// Requirement: PC is turned on before the start

// The PC voltage has to be above the threshold for this time.
static const uint32_t PC_ON_TIME = 1000;

static const LostSensorCase& ROOM_DIFFERENCE = LOST_SENSOR_CASES[1];
static const LostSensorCase& DEW_POINT_DIFFERENCE = LOST_SENSOR_CASES[4];

// Checks in every round that the chiller is on and PowerSignal is LOW.
static void assertPcIsNotPressed(uint32_t milliseconds, const char* name)
{
	for (uint32_t time = 0; time < milliseconds; time += 10)
	{
		device.run(10);
		TEST_ASSERT_TRUE_MESSAGE(device.isChillerOn(), name);
		TEST_ASSERT_FALSE_MESSAGE(device.isPowerSignalOn(), name);
	}
}

// The calculated dew point is not exactly 14 °C, so the temperature is a little below the target.
static void setColdCircuitToTheTarget(const LostSensorCase& item)
{
	board.setDs18b20(COLD_SENSOR, item.coldTemperature - 0.1);
}

static void setPcVoltageFor(uint32_t milliseconds)
{
	device.setPcVoltage(12);
	device.run(milliseconds);
	device.setPcVoltage(0);
}

void pcOnBeforeStart_pcIsTurnedOnWhileCooling()
{
	for (const LostSensorCase* item : { &LOST_COLD_SENSOR, &ROOM_DIFFERENCE, &DEW_POINT_DIFFERENCE })
	{
		startCooling(*item);
		device.setPcVoltage(12);
		assertPcIsNotPressed(60000, item->name);
		setColdCircuitToTheTarget(*item);
		assertPcIsNotPressed(60000, item->name);
	}
}

void pcOnBeforeStart_potentiometerValueIsCalculated()
{
	startCooling(LOST_COLD_SENSOR);
	board.setDs18b20(COLD_SENSOR, 22);
	assertCoolsBeforeStart(10000, "1 °C too warm");

	device.setPcVoltage(12);

	uint32_t time = 0;
	while (device.getPotentiometerValue() == 130)
	{
		TEST_ASSERT_LESS_THAN(10000, time);
		device.run(10);
		time += 10;
	}
	TEST_ASSERT_UINT32_WITHIN(30, PC_ON_TIME, time);
	// Three calculations with an error of -4 before the press, and now one with -1. The integral is
	// -260: 50 + 26 - 15 + 45 = 106
	TEST_ASSERT_INT_WITHIN(1, 106, device.getPotentiometerValue());
}

// Returns how long it takes until the press is passed on after the cold circuit is at the target.
static uint32_t measureTimeUntilStart()
{
	startCooling(LOST_COLD_SENSOR);
	setColdCircuitToTheTarget(LOST_COLD_SENSOR);
	uint32_t time = 0;
	while (!device.isPowerSignalOn())
	{
		TEST_ASSERT_LESS_THAN(10000, time);
		device.run(10);
		time += 10;
	}
	return time;
}

void pcOnBeforeStart_targetIsReachedRightAfterThePcWasTurnedOn()
{
	uint32_t timeUntilStart = measureTimeUntilStart();
	// With 10 ms, the first reading above the threshold is in the round that would start the PC.
	for (uint32_t pcOnTime : { 10, 20, 130, 500, 980, 990, 1000, 1010, 1020, 1500 })
	{
		char name[40];
		snprintf(name, sizeof(name), "Target reached after %d ms", (int)pcOnTime);
		startCooling(LOST_COLD_SENSOR);
		setColdCircuitToTheTarget(LOST_COLD_SENSOR);
		device.run(timeUntilStart - pcOnTime);
		TEST_ASSERT_FALSE_MESSAGE(device.isPowerSignalOn(), name);

		device.setPcVoltage(12);
		assertPcIsNotPressed(20000, name);
	}
}

void pcOnBeforeStart_disturbance()
{
	struct Disturbance
	{
		const char* name;
		uint32_t duration;
		uint32_t pause;
		int count;
	};
	static const Disturbance DISTURBANCES[] = {
		{ "10 ms once", 10, 10, 1 },
		{ "10 ms, 200 times", 10, 10, 200 },
		{ "100 ms, 50 times", 100, 50, 50 },
		{ "500 ms, 10 times", 500, 10, 10 },
		{ "990 ms, 5 times", 990, 10, 5 }
	};
	for (const Disturbance& item : DISTURBANCES)
	{
		startCooling(LOST_COLD_SENSOR);
		for (int i = 0; i < item.count; i++)
		{
			device.setPcVoltage(12);
			assertCoolsBeforeStart(item.duration, item.name);
			device.setPcVoltage(0);
			assertCoolsBeforeStart(item.pause, item.name);
		}
		assertCoolsBeforeStart(5000, item.name);

		setColdCircuitToTheTarget(LOST_COLD_SENSOR);
		TEST_ASSERT_UINT32_WITHIN_MESSAGE(50, 200, measurePowerSignal(), item.name);
	}
}

// The start waits until the disturbance is over.
void pcOnBeforeStart_disturbanceWhenTheTargetIsReached()
{
	uint32_t timeUntilStart = measureTimeUntilStart();
	startCooling(LOST_COLD_SENSOR);
	setColdCircuitToTheTarget(LOST_COLD_SENSOR);
	device.run(timeUntilStart - 200);
	device.setPcVoltage(12);
	assertPcIsNotPressed(500, "During the disturbance");
	device.setPcVoltage(0);
	TEST_ASSERT_UINT32_WITHIN(50, 200, measurePowerSignal());
}

// Reading the sensors or a request can delay the next round, so two readings say nothing about the
// time between them.
void pcOnBeforeStart_disturbanceWithSlowRounds()
{
	startCooling(LOST_COLD_SENSOR);

	// Two disturbed readings, 130 ms apart
	device.setPcVoltage(12);
	device.run(10);
	board.addTime(120);
	device.run(10);
	device.setPcVoltage(0);
	assertPcIsNotPressed(1000, "130 ms between two disturbed readings");

	// One disturbed reading after a long pause
	board.addTime(3 * PC_ON_TIME);
	setPcVoltageFor(10);
	assertPcIsNotPressed(1000, "Pause before the disturbed reading");

	// One disturbed reading before a long pause
	setPcVoltageFor(10);
	board.addTime(3 * PC_ON_TIME);
	assertPcIsNotPressed(1000, "Pause after the disturbed reading");

	setColdCircuitToTheTarget(LOST_COLD_SENSOR);
	TEST_ASSERT_UINT32_WITHIN(50, 200, measurePowerSignal());
}

// The PC voltage rises shortly before the start is cancelled because of a sensor. This must not
// count for the next start.
void pcOnBeforeStart_disturbanceAfterACancelledStart()
{
	for (uint32_t delay = 0; delay <= 50; delay += 10)
	{
		startCooling(LOST_COLD_SENSOR);
		LOST_COLD_SENSOR.disconnect();
		uint32_t timeUntilCancel = measureTimeUntilCancel(LOST_COLD_SENSOR.name);
		startCooling(LOST_COLD_SENSOR);
		LOST_COLD_SENSOR.disconnect();
		device.run(timeUntilCancel - 100);
		TEST_ASSERT_TRUE(device.isChillerOn());
		setPcVoltageFor(100);
		device.run(10);
		TEST_ASSERT_FALSE(device.isChillerOn());
		connectSensors(LOST_COLD_SENSOR);
		board.setDs18b20(COLD_SENSOR, 25);
		device.run(10000);

		device.pressPowerButton(200);
		device.run(delay);
		bool isCooling = device.isChillerOn();
		setPcVoltageFor(10);
		device.run(1000);
		// A disturbance before the press is registered has no effect either.
		TEST_ASSERT_TRUE_MESSAGE(device.isChillerOn(), isCooling ? "While cooling" : "Before cooling");
		setColdCircuitToTheTarget(LOST_COLD_SENSOR);
		TEST_ASSERT_UINT32_WITHIN(50, 200, measurePowerSignal());
	}
}

void pcOnBeforeStart_pcTurnsOffAgain()
{
	for (uint32_t pcOnTime : { PC_ON_TIME + 100, (uint32_t)30000 })
	{
		const char* name = pcOnTime == 30000 ? "30 s" : "1.1 s";
		startCooling(LOST_COLD_SENSOR);
		setPcVoltageFor(pcOnTime);
		device.run(20);
		assertStaysOff(10000, name);
		setColdCircuitToTheTarget(LOST_COLD_SENSOR);
		assertStaysOff(30000, name);

		device.pressPowerButton(300);
		TEST_ASSERT_UINT32_WITHIN_MESSAGE(50, 300, measurePowerSignal(), name);
	}
}

void pcOnBeforeStart_buttonIsPressedAgain()
{
	startCooling(LOST_COLD_SENSOR);
	device.setPcVoltage(12);
	device.run(PC_ON_TIME + 100);

	std::vector<uint32_t> presses = getPassedOnPresses({ { LOW, 500 } });

	TEST_ASSERT_EQUAL(1, presses.size());
	TEST_ASSERT_UINT32_WITHIN(30, 500, presses[0]);
	setColdCircuitToTheTarget(LOST_COLD_SENSOR);
	assertPcIsNotPressed(20000, "At the target");
}

void pcOnBeforeStart_sensorIsNotConnected()
{
	for (const LostSensorCase& item : LOST_SENSOR_CASES)
	{
		startCooling(item);
		item.disconnect();
		device.run(READING_TIME);
		device.setPcVoltage(12);
		assertPcIsNotPressed(30000, item.name);
		connectSensors(item);
		setColdCircuitToTheTarget(item);
		assertPcIsNotPressed(30000, item.name);

		// The chiller turns off with the PC, much earlier than after START_WAITING_TIME.
		startCooling(item);
		item.disconnect();
		device.run(READING_TIME);
		device.setPcVoltage(12);
		assertPcIsNotPressed(PC_ON_TIME + 100, item.name);
		device.setPcVoltage(0);
		device.run(20);
		assertStaysOff(30000, item.name);
	}
}

// Requirement: Start the PC

void startPc_voltageRisesWhileThePressIsPassedOn()
{
	for (bool isCoolingFirst : { true, false })
	{
		for (uint32_t pcOnTime : { 0, 10, 500, 2900 })
		{
			device.reset();
			board.setDs18b20(COLD_SENSOR, 20);
			DynamicJsonDocument configuration = getCoolFirstConfiguration(1, 21);
			configuration["Data"]["StartupPcAfterFeatTargetTemperature"] = isCoolingFirst;
			device.powerOn(configuration);
			device.run(10000);
			device.pressPowerButton(3000);
			device.run(20);
			TEST_ASSERT_TRUE(device.isPowerSignalOn());

			uint32_t duration = 10;
			for (uint32_t time = 0; time < 10000; time += 10)
			{
				if (time == pcOnTime)
				{
					device.setPcVoltage(12);
				}
				device.run(10);
				duration += device.isPowerSignalOn() ? 10 : 0;
				TEST_ASSERT_TRUE(device.isChillerOn());
			}
			TEST_ASSERT_UINT32_WITHIN(50, 3000, duration);
		}
	}
}

// The press never waits, so the PC cannot be turned on in another way much earlier.
void startPc_immediatelyWhenThePcIsTurnedOnAfterThePress()
{
	for (uint32_t delay = 0; delay <= 50; delay += 10)
	{
		device.reset();
		board.setDs18b20(COLD_SENSOR, 25);
		DynamicJsonDocument configuration = getCoolFirstConfiguration(1, 21);
		configuration["Data"]["StartupPcAfterFeatTargetTemperature"] = false;
		device.powerOn(configuration);
		device.run(10000);

		board.setLevel(POWER_BUTTON_PIN, LOW);
		device.run(300);
		board.setLevel(POWER_BUTTON_PIN, HIGH);
		uint32_t duration = 0;
		for (uint32_t time = 0; time < 5000; time += 10)
		{
			if (time == delay)
			{
				device.setPcVoltage(12);
			}
			device.run(10);
			duration += device.isPowerSignalOn() ? 10 : 0;
		}
		TEST_ASSERT_UINT32_WITHIN(50, 300, duration);
		TEST_ASSERT_TRUE(device.isChillerOn());
	}
}

// Requirement: Power button while the PC is on

void powerButtonWhilePcIsOn_pcIsTurnedOnBeforeTheRelease()
{
	for (bool isCoolingFirst : { true, false })
	{
		device.reset();
		board.setDs18b20(COLD_SENSOR, 25);
		DynamicJsonDocument configuration = getCoolFirstConfiguration(1, 21);
		configuration["Data"]["StartupPcAfterFeatTargetTemperature"] = isCoolingFirst;
		device.powerOn(configuration);
		device.run(10000);

		board.setLevel(POWER_BUTTON_PIN, LOW);
		device.run(200);
		device.setPcVoltage(12);
		std::vector<uint32_t> presses = getPassedOnPresses({ { LOW, 100 } });

		TEST_ASSERT_EQUAL(1, presses.size());
		TEST_ASSERT_UINT32_WITHIN(30, 300, presses[0]);
		TEST_ASSERT_TRUE(device.isChillerOn());
	}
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

static bool isFanAtFullSpeedDuring(uint32_t milliseconds)
{
	for (uint32_t time = 0; time < milliseconds; time += 10)
	{
		device.run(10);
		if (board.getPwm(FAN_PWM_PIN) == 255)
		{
			return true;
		}
	}
	return false;
}

void chillerLoad_configurationIsAppliedAtTheTarget()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["PWMs"][0]["SetToMaxWhenChillerLoad"] = 60;
	powerOnWithRunningPc(configuration);

	device.send(UPDATE_TEMP_CONFIGURATION, configuration);
	TEST_ASSERT_FALSE(isFanAtFullSpeedDuring(20000));
	device.send(RESET_TEMP_CONFIGURATION);
	TEST_ASSERT_FALSE(isFanAtFullSpeedDuring(20000));
}

void chillerLoad_measurementIsMissing()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["PWMs"][0]["SetToMaxWhenChillerLoad"] = 60;
	powerOnWithRunningPc(configuration);
	board.setDs18b20(COLD_SENSOR, 23);
	device.run(20000);
	TEST_ASSERT_EQUAL(130, device.getPotentiometerValue());
	TEST_ASSERT_EQUAL(255, board.getPwm(FAN_PWM_PIN));

	board.setDs18b20(COLD_SENSOR, -127);
	device.run(READING_TIME + 2 * COMPUTE_PID_DELAY + 1000);
	TEST_ASSERT_EQUAL(10, device.getPotentiometerValue());
	TEST_ASSERT_FALSE(isFanAtFullSpeedDuring(10000));
}

// The device cools before the PC start with a target of 21 °C. Without a high chiller load, the fan
// has 35 % from its load curve. At the target temperature the potentiometer value is 45.
static void pressToCoolFirst(float coldTemperature, uint32_t pressTime, uint8_t loadLimit)
{
	device.reset();
	board.setDs18b20(COLD_SENSOR, coldTemperature);
	DynamicJsonDocument configuration = getCoolFirstConfiguration(1, 21);
	setPidFactors(configuration, -50, 0, 0);
	configuration["Data"]["PWMs"][0]["SetToMaxWhenChillerLoad"] = loadLimit;
	device.powerOn(configuration);
	device.run(pressTime);
	device.pressPowerButton(200);
}

static const uint32_t UPDATE_PWM_DELAY = 1000;

// Presses before and after the first calculation, which takes place after 5 seconds
static const uint32_t PRESS_TIMES[] = { 0, 1000, 3000, 4900, 6000, 21000, 24000 };

void chillerLoad_coolingBeforeThePcStart()
{
	// The calculated load is 100 % for 25 °C, and 42 % for 21.2 °C.
	for (float coldTemperature : { 25.0f, 21.2f })
	{
		for (uint32_t pressTime : PRESS_TIMES)
		{
			// The load has to be above 99 %, so it is 100 %.
			for (uint8_t loadLimit : { 60, 99 })
			{
				char name[80];
				snprintf(name, sizeof(name), "%.1f °C, pressed after %d ms, limit %d %%", coldTemperature, (int)pressTime, loadLimit);
				pressToCoolFirst(coldTemperature, pressTime, loadLimit);
				device.run(COMPUTE_PID_DELAY + UPDATE_PWM_DELAY);

				for (uint32_t time = 0; time < 20000; time += 10)
				{
					device.run(10);
					TEST_ASSERT_FALSE_MESSAGE(device.isPowerSignalOn(), name);
					TEST_ASSERT_EQUAL_MESSAGE(130, device.getPotentiometerValue(), name);
					TEST_ASSERT_EQUAL_MESSAGE(255, board.getPwm(FAN_PWM_PIN), name);
				}
			}
		}
	}
}

void chillerLoad_pressHasBeenPassedOnAfterCooling()
{
	for (uint32_t pressTime : PRESS_TIMES)
	{
		char name[40];
		snprintf(name, sizeof(name), "Pressed after %d ms", (int)pressTime);
		pressToCoolFirst(25, pressTime, 60);
		device.run(10000);
		TEST_ASSERT_EQUAL_MESSAGE(130, device.getPotentiometerValue(), name);

		board.setDs18b20(COLD_SENSOR, 21);
		uint32_t time = 0;
		while (!device.isPowerSignalOn())
		{
			TEST_ASSERT_LESS_THAN_MESSAGE(10000, time, name);
			device.run(10);
			time += 10;
		}
		device.setPcVoltage(12);
		while (device.isPowerSignalOn())
		{
			TEST_ASSERT_LESS_THAN_MESSAGE(20000, time, name);
			device.run(10);
			time += 10;
		}

		device.run(20);
		TEST_ASSERT_EQUAL_MESSAGE(45, device.getPotentiometerValue(), name);
		device.run(UPDATE_PWM_DELAY);
		for (time = 0; time < 20000; time += 10)
		{
			device.run(10);
			TEST_ASSERT_TRUE_MESSAGE(device.isChillerOn(), name);
			TEST_ASSERT_EQUAL_MESSAGE(45, device.getPotentiometerValue(), name);
			TEST_ASSERT_INT_WITHIN_MESSAGE(1, 35 * 255 / 100, board.getPwm(FAN_PWM_PIN), name);
		}
	}
}

int main()
{
	UNITY_BEGIN();
	RUN_TEST(pcVoltage_dividerForA12VLine);
	RUN_TEST(followPcPowerState_pcIsAlreadyOn);
	RUN_TEST(followPcPowerState_pcTurnsOffWhileRunning);
	RUN_TEST(followPcPowerState_pcTurnsOffWhileStopping);
	RUN_TEST(powerButton_isHeldAndReleased);
	RUN_TEST(powerButton_isPressedFor8Milliseconds);
	RUN_TEST(powerButton_isPressedForTheMinimumTime);
	RUN_TEST(powerButton_isPressedLongerThanTheMinimumTime);
	RUN_TEST(powerButton_contactBounceAtTheStart);
	RUN_TEST(powerButton_contactBounceAtTheEnd);
	RUN_TEST(powerButton_isDisturbedWhileReleased);
	RUN_TEST(powerButton_isDisturbedWhileHeld);
	RUN_TEST(powerButton_isPressedShortlyWhileTheSensorsAreRead);
	RUN_TEST(startPc_immediately);
	RUN_TEST(startPc_voltageIsIgnoredUntilThePressIsFinished);
	RUN_TEST(startPc_coolFirst);
	RUN_TEST(startPc_pressedAfterPowerOnAboveTheTarget);
	RUN_TEST(startPc_pressedAfterPowerOnAtTheTarget);
	RUN_TEST(startPc_pressedAfterPowerOnBelowTheTarget);
	RUN_TEST(startPc_targetFollowsTheRoomWhileCooling);
	RUN_TEST(startPc_pressIsFinishedWhenTheColdCircuitWarmsUp);
	RUN_TEST(startPc_coldCircuitIsNotMeasuredYet);
	RUN_TEST(startPc_roomIsNotMeasuredYet);
	RUN_TEST(startPc_sensorsAreRequestedInTheFirstSecond);
	RUN_TEST(startPc_coldDs18b20IsNotConnected);
	RUN_TEST(startPc_coldDs18b20IsConnectedAfterThePress);
	RUN_TEST(startPc_oneOfTwoColdSensorsIsNotConnected);
	RUN_TEST(startPc_coldBme280IsNotConnected);
	RUN_TEST(startPc_coldNtcHasAShortCircuit);
	RUN_TEST(powerButtonWhilePcIsOn_pcShutsDown);
	RUN_TEST(powerButtonWhilePcIsOn_pcIgnoresThePress);
	RUN_TEST(targetTemperature_fixed);
	RUN_TEST(targetTemperature_differenceFromRoom);
	RUN_TEST(targetTemperature_differenceFromDewPoint);
	RUN_TEST(coolingPowerControl_oneDegreeTooWarm);
	RUN_TEST(coolingPowerControl_everyComputePidDelay);
	RUN_TEST(coolingPowerControl_integralIsLimited);
	RUN_TEST(coolingPowerControl_derivative);
	RUN_TEST(startOfCoolingPowerControl_deviceIsSwitchedOn);
	RUN_TEST(startOfCoolingPowerControl_configurationIsAppliedAtTheTarget);
	RUN_TEST(startOfCoolingPowerControl_oldValuesAreNotUsed);
	RUN_TEST(measurements_roomSensorIsNotNeeded);
	RUN_TEST(measurements_humidityIsNotNeeded);
	RUN_TEST(measurements_oneOfTwoColdSensorsIsNotConnected);
	RUN_TEST(measurements_temperatureIsOutsideTheRange);
	RUN_TEST(measurements_ds18b20ReportsItsStartValue);
	RUN_TEST(withoutMeasurement_sensorIsNotMeasuredYet);
	RUN_TEST(withoutMeasurement_sensorIsNotMeasuredYetAfterPowerOn);
	RUN_TEST(withoutMeasurement_oneReadingFails);
	RUN_TEST(withoutMeasurement_sensorIsLostAndConnectedAgain);
	RUN_TEST(withoutMeasurement_integralIsKept);
	RUN_TEST(cancelStart_sensorIsLost);
	RUN_TEST(cancelStart_waitingTime);
	RUN_TEST(cancelStart_roomSensorIsNotNeeded);
	RUN_TEST(cancelStart_sensorIsNotConnectedWhenTheButtonIsPressed);
	RUN_TEST(cancelStart_readingsFail);
	RUN_TEST(cancelStart_buttonIsPressedRightAfterPowerOn);
	RUN_TEST(cancelStart_sensorIsConnectedAgain);
	RUN_TEST(cancelStart_pcWasTurnedOnInAnotherWay);
	RUN_TEST(cancelStart_pressIsAlreadyPassedOn);
	RUN_TEST(cancelStart_optionIsOff);
	RUN_TEST(cancelStart_allSensorsWork);
	RUN_TEST(pcOnBeforeStart_pcIsTurnedOnWhileCooling);
	RUN_TEST(pcOnBeforeStart_potentiometerValueIsCalculated);
	RUN_TEST(pcOnBeforeStart_targetIsReachedRightAfterThePcWasTurnedOn);
	RUN_TEST(pcOnBeforeStart_disturbance);
	RUN_TEST(pcOnBeforeStart_disturbanceWhenTheTargetIsReached);
	RUN_TEST(pcOnBeforeStart_disturbanceWithSlowRounds);
	RUN_TEST(pcOnBeforeStart_disturbanceAfterACancelledStart);
	RUN_TEST(pcOnBeforeStart_pcTurnsOffAgain);
	RUN_TEST(pcOnBeforeStart_buttonIsPressedAgain);
	RUN_TEST(pcOnBeforeStart_sensorIsNotConnected);
	RUN_TEST(startPc_voltageRisesWhileThePressIsPassedOn);
	RUN_TEST(startPc_immediatelyWhenThePcIsTurnedOnAfterThePress);
	RUN_TEST(powerButtonWhilePcIsOn_pcIsTurnedOnBeforeTheRelease);
	RUN_TEST(potentiometerLimits_valueIsTooHigh);
	RUN_TEST(potentiometerLimits_valueIsTooLow);
	RUN_TEST(chillerLoad_halfLoad);
	RUN_TEST(chillerLoad_withoutFraction);
	RUN_TEST(chillerLoad_configurationIsAppliedAtTheTarget);
	RUN_TEST(chillerLoad_measurementIsMissing);
	RUN_TEST(chillerLoad_coolingBeforeThePcStart);
	RUN_TEST(chillerLoad_pressHasBeenPassedOnAfterCooling);
	return UNITY_END();
}

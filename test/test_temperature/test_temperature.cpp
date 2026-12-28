// Tests for openspec/specs/temperature-sensing/spec.md

#include <Arduino.h>
#include <unity.h>
#include "Device.h"

static const uint8_t DS18B20_TYPE = 1;
static const uint8_t BME280_TYPE = 2;
static const uint8_t NTC_TYPE = 3;

// The firmware corrects the ADC value with a table for the ESP32. These values become 2048 and
// 1024, which is 1/2 and 1/4 of the supply voltage.
static const uint16_t ADC_AT_HALF_VOLTAGE = NTC_AT_25_DEGREES;
static const uint16_t ADC_AT_QUARTER_VOLTAGE = 935;

void setUp()
{
	device.reset();
}

void tearDown()
{
}

static float getReportedTemperature(uint8_t index)
{
	return device.getStatus(1)["Data"]["TemperatureSensors"][index]["Temperature"];
}

// Requirement: Configured sensors

void configuredSensors_severalTypes()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	addNtc(configuration, NTC_PIN, 2, "Case");
	configuration["Data"]["TemperatureSensors"]["DS18B20"]["Items"].remove(2);
	device.powerOn(configuration);
	device.run(5000);

	DynamicJsonDocument status = device.getStatus(1);
	JsonArray sensors = status["Data"]["TemperatureSensors"];
	TEST_ASSERT_EQUAL(4, sensors.size());
	TEST_ASSERT_EQUAL(DS18B20_TYPE, sensors[0]["Type"].as<int>());
	TEST_ASSERT_EQUAL_STRING("Room", sensors[0]["Name"]);
	TEST_ASSERT_EQUAL(1, sensors[0]["Target"].as<int>());
	TEST_ASSERT_EQUAL(DS18B20_TYPE, sensors[1]["Type"].as<int>());
	TEST_ASSERT_EQUAL_STRING("Cold", sensors[1]["Name"]);
	TEST_ASSERT_EQUAL(3, sensors[1]["Target"].as<int>());
	TEST_ASSERT_EQUAL(NTC_TYPE, sensors[2]["Type"].as<int>());
	TEST_ASSERT_EQUAL_STRING("Case", sensors[2]["Name"]);
	TEST_ASSERT_EQUAL(2, sensors[2]["Target"].as<int>());
	TEST_ASSERT_EQUAL(BME280_TYPE, sensors[3]["Type"].as<int>());
	TEST_ASSERT_EQUAL_STRING("Room air", sensors[3]["Name"]);
}

void configuredSensors_withoutATarget()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	addNtc(configuration, NTC_PIN, 0, "Case");
	board.setAnalog(NTC_PIN, ADC_AT_QUARTER_VOLTAGE);
	device.powerOn(configuration);
	device.run(6000);

	TEST_ASSERT_FLOAT_WITHIN(0.5, 52, getReportedTemperature(3));
	// The cold circuit is at the target temperature, and the difference to the room is 4 °C.
	TEST_ASSERT_EQUAL(45, device.getPotentiometerValue());
	TEST_ASSERT_INT_WITHIN(1, 35 * 255 / 100, board.getPwm(FAN_PWM_PIN));
}

// Requirement: Measurement interval

void measurementInterval_shorterThanOneSecond()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	addNtc(configuration, NTC_PIN, 0, "Case");
	configuration["Data"]["Timers"]["TemperatureSensorsRequestDelay"] = 500;
	configuration["Data"]["TemperatureSensors"]["DS18B20"]["Items"].remove(2);
	configuration["Data"]["TemperatureSensors"]["DS18B20"]["Items"].remove(0);
	device.powerOn(configuration);
	device.run(10000);

	TEST_ASSERT_EQUAL(20, board.analogReads);
	TEST_ASSERT_EQUAL(10, board.ds18b20Reads);
	TEST_ASSERT_EQUAL(10, board.bme280Reads);
}

void measurementInterval_longerThanOneSecond()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	addNtc(configuration, NTC_PIN, 0, "Case");
	configuration["Data"]["Timers"]["TemperatureSensorsRequestDelay"] = 2000;
	device.powerOn(configuration);
	device.run(10000);

	TEST_ASSERT_EQUAL(5, board.analogReads);
	TEST_ASSERT_EQUAL(5, board.bme280Reads);
}

// Requirement: DS18B20 sensors

void ds18b20_severalSensorsOnOnePin()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	device.powerOn(configuration);
	device.run(5000);

	TEST_ASSERT_FLOAT_WITHIN(0.01, 25, getReportedTemperature(0));
	TEST_ASSERT_FLOAT_WITHIN(0.01, 21, getReportedTemperature(1));
	TEST_ASSERT_FLOAT_WITHIN(0.01, 29, getReportedTemperature(2));
}

void ds18b20_conversionTakesTime()
{
	DynamicJsonDocument configuration = getBaseConfiguration();
	device.powerOn(configuration);
	device.run(5000);
	TEST_ASSERT_FALSE(board.isDs18b20Waiting);

	board.setDs18b20(COLD_SENSOR, 30);
	device.run(2000);
	TEST_ASSERT_FLOAT_WITHIN(0.01, 21, getReportedTemperature(1));
	device.run(2000);
	TEST_ASSERT_FLOAT_WITHIN(0.01, 30, getReportedTemperature(1));
}

// Requirement: BME280 sensors

void bme280_twoSensors()
{
	board.setBme280(118, 25, 50, 101325);
	board.setBme280(119, 18.5, 65, 99000);
	DynamicJsonDocument configuration = getBaseConfiguration();
	JsonObject second = configuration["Data"]["TemperatureSensors"]["BME280"]["Items"].createNestedObject();
	second["Address"] = 119;
	second["Name"] = "Second";
	second["Target"] = 0;
	device.powerOn(configuration);
	device.run(5000);

	DynamicJsonDocument status = device.getStatus(1);
	JsonObject sensor = status["Data"]["TemperatureSensors"][3];
	TEST_ASSERT_FLOAT_WITHIN(0.01, 25, sensor["Temperature"]);
	TEST_ASSERT_FLOAT_WITHIN(0.01, 50, sensor["Humidity"]);
	TEST_ASSERT_FLOAT_WITHIN(1, 101325, sensor["Pressure"]);
	sensor = status["Data"]["TemperatureSensors"][4];
	TEST_ASSERT_FLOAT_WITHIN(0.01, 18.5, sensor["Temperature"]);
	TEST_ASSERT_FLOAT_WITHIN(0.01, 65, sensor["Humidity"]);
	TEST_ASSERT_FLOAT_WITHIN(1, 99000, sensor["Pressure"]);
}

// Requirement: NTC sensors

static float measureNtc(uint16_t adcValue)
{
	device.reset();
	board.setAnalog(NTC_PIN, adcValue);
	DynamicJsonDocument configuration = getBaseConfiguration();
	addNtc(configuration, NTC_PIN, 0, "Case");
	device.powerOn(configuration);
	device.run(5000);
	return getReportedTemperature(3);
}

void ntc_atItsBaseTemperature()
{
	TEST_ASSERT_FLOAT_WITHIN(0.1, 25, measureNtc(ADC_AT_HALF_VOLTAGE));
}

void ntc_warmerThanItsBaseTemperature()
{
	// Rt = 10000 / 3 ohms: 1 / (1 / 298.15 + ln(1 / 3) / 3950) - 273.15 = 51.96
	TEST_ASSERT_FLOAT_WITHIN(0.1, 51.96, measureNtc(ADC_AT_QUARTER_VOLTAGE));
}

// Requirement: NTC without a measurement
// test_chiller and test_pwm check that such an NTC is not used for control.

static void assertNoMeasurement(uint16_t adcValue)
{
	for (uint8_t adcResolution : { 9, 10, 11, 12 })
	{
		device.reset();
		board.setAnalog(NTC_PIN, NTC_AT_25_DEGREES);
		DynamicJsonDocument configuration = getBaseConfiguration();
		addNtc(configuration, NTC_PIN, 0, "Case");
		configuration["Data"]["TemperatureSensors"]["NTC"]["AdcResolution"] = adcResolution;
		device.powerOn(configuration);
		device.run(5000);

		board.setAnalog(NTC_PIN, adcValue);
		device.run(2000);
		TEST_ASSERT_EQUAL_FLOAT(-127, getReportedTemperature(3));
	}
}

void ntcWithoutMeasurement_wireIsBroken()
{
	assertNoMeasurement(NTC_BROKEN_WIRE);
	assertNoMeasurement(NTC_LOWEST_TEMPERATURE + 1);
}

void ntcWithoutMeasurement_wiresAreShortCircuited()
{
	assertNoMeasurement(NTC_SHORT_CIRCUIT);
}

void ntcWithoutMeasurement_wireIsConnectedAgain()
{
	measureNtc(NTC_BROKEN_WIRE);
	board.setAnalog(NTC_PIN, NTC_AT_25_DEGREES);
	device.run(2000);
	TEST_ASSERT_FLOAT_WITHIN(0.1, 25, getReportedTemperature(3));
}

void ntcWithoutMeasurement_lowestTemperature()
{
	TEST_ASSERT_FLOAT_WITHIN(0.1, -39.7, measureNtc(NTC_LOWEST_TEMPERATURE));
}

void ntcWithoutMeasurement_highestTemperature()
{
	TEST_ASSERT_FLOAT_WITHIN(0.1, 124.7, measureNtc(NTC_HIGHEST_TEMPERATURE));
}

// Requirement: Several sensors for one target
// At the target temperature of 21 °C the potentiometer value is 45.

void severalSensors_averageOfDifferentTypes()
{
	board.setDs18b20(COLD_SENSOR, 20);
	board.setBme280(BME280_ADDRESS, 22, 50, 101325);
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["ChillerType"] = 1;
	configuration["Data"]["TargetTemperature"] = 21;
	configuration["Data"]["TemperatureSensors"]["BME280"]["Items"][0]["Target"] = 3;
	device.powerOn(configuration);
	device.run(6000);
	TEST_ASSERT_EQUAL(45, device.getPotentiometerValue());
}

// Requirement: Dew point
// The dew point is the target temperature with ChillerType 3 and TargetTemperature 0. At the
// target the potentiometer value is 45, and a difference of 0.1 °C changes it by 5.

static void assertDewPoint(float dewPoint)
{
	board.setDs18b20(COLD_SENSOR, dewPoint);
	DynamicJsonDocument configuration = getBaseConfiguration();
	configuration["Data"]["ChillerType"] = 3;
	configuration["Data"]["TargetTemperature"] = 0;
	device.powerOn(configuration);
	device.run(6000);
	TEST_ASSERT_INT_WITHIN(2, 45, device.getPotentiometerValue());
}

void dewPoint_normalRoom()
{
	board.setDs18b20(ROOM_SENSOR, 25);
	board.setBme280(BME280_ADDRESS, 25, 50, 101325);
	assertDewPoint(13.84);
}

void dewPoint_roomSensorsOfDifferentTypes()
{
	board.setDs18b20(ROOM_SENSOR, 27);
	board.setBme280(BME280_ADDRESS, 23, 50, 101325);
	assertDewPoint(13.84);
}

int main()
{
	UNITY_BEGIN();
	RUN_TEST(configuredSensors_severalTypes);
	RUN_TEST(configuredSensors_withoutATarget);
	RUN_TEST(measurementInterval_shorterThanOneSecond);
	RUN_TEST(measurementInterval_longerThanOneSecond);
	RUN_TEST(ds18b20_severalSensorsOnOnePin);
	RUN_TEST(ds18b20_conversionTakesTime);
	RUN_TEST(bme280_twoSensors);
	RUN_TEST(ntc_atItsBaseTemperature);
	RUN_TEST(ntc_warmerThanItsBaseTemperature);
	RUN_TEST(ntcWithoutMeasurement_wireIsBroken);
	RUN_TEST(ntcWithoutMeasurement_wiresAreShortCircuited);
	RUN_TEST(ntcWithoutMeasurement_wireIsConnectedAgain);
	RUN_TEST(ntcWithoutMeasurement_lowestTemperature);
	RUN_TEST(ntcWithoutMeasurement_highestTemperature);
	RUN_TEST(severalSensors_averageOfDifferentTypes);
	RUN_TEST(dewPoint_normalRoom);
	RUN_TEST(dewPoint_roomSensorsOfDifferentTypes);
	return UNITY_END();
}

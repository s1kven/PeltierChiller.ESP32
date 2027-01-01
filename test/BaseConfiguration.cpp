#include <Arduino.h>
#include "BaseConfiguration.h"

static const char* BASE_CONFIGURATION = R"JSON({
	"RequestType": 1,
	"Data": {
		"Pins": {
			"PowerButton": 26,
			"PowerSignal": 27,
			"ChillerPsSignal": 32,
			"ChillerSignal": 33,
			"PcVoltage": 35
		},
		"ChillerType": 2,
		"TargetTemperature": -4.0,
		"VoltmeterThreshold": 8.0,
		"VoltmeterR1": 1000,
		"VoltmeterR2": 150,
		"StartupPcAfterFeatTargetTemperature": false,
		"ChillerSettings": {
			"PotentiometerAddress": 46,
			"MaxPotentiometerValue": 130,
			"MinPotentiometerValue": 10,
			"Kp": -50.0,
			"Ki": -0.1,
			"Kd": -100.0,
			"Dt": 20.0,
			"PidRatio": 45.0,
			"MinIntegral": -450.0,
			"MaxIntegral": 450.0,
			"ComputePidDelay": 5000
		},
		"Timers": {
			"ButtonMinPressTime": 20,
			"CommunicationDelay": 2000,
			"TemperatureSensorsRequestDelay": 2000,
			"UpdatePwmDelay": 1000
		},
		"TemperatureSensors": {
			"BME280": {
				"Items": [
					{ "Address": 118, "Name": "Room air", "Target": 1 }
				]
			},
			"DS18B20": {
				"Pin": 16,
				"TemperaturePrecision": 12,
				"Items": [
					{ "Address": [ 40, 1, 1, 1, 1, 1, 1, 90 ], "Name": "Room", "Target": 1 },
					{ "Address": [ 40, 3, 3, 3, 3, 3, 3, 210 ], "Name": "Cold", "Target": 3 },
					{ "Address": [ 40, 4, 4, 4, 4, 4, 4, 23 ], "Name": "Hot", "Target": 4 }
				]
			}
		},
		"PWMs": [
			{
				"Tacho": 4,
				"PWM": 2,
				"Name": "Radiator fans",
				"SetToMaxWhenChillerLoad": 60,
				"Value": [
					{ "Temperature": 2.0, "Load": 20 },
					{ "Temperature": 6.0, "Load": 50 },
					{ "Temperature": 12.0, "Load": 80 }
				],
				"ControlType": 1
			}
		],
		"Wifi": {
			"SSID": "TestNetwork",
			"Password": "TestPassword",
			"ReconnectionTimeout": 30000,
			"NtpServer": "pool.ntp.org"
		},
		"Log": {
			"IsEnabled": true,
			"Delay": 2000,
			"CreateNewLogTime": "00:00:00",
			"LogExpiration": 30
		}
	}
})JSON";

DynamicJsonDocument getBaseConfiguration()
{
	DynamicJsonDocument configuration(32768);
	deserializeJson(configuration, BASE_CONFIGURATION);
	return configuration;
}

void addNtc(DynamicJsonDocument& configuration, uint8_t pin, uint8_t target, const char* name)
{
	JsonObject sensorTypes = configuration["Data"]["TemperatureSensors"];
	if (!sensorTypes.containsKey("NTC"))
	{
		sensorTypes["NTC"]["AdcResolution"] = 12;
	}
	JsonObject item = sensorTypes["NTC"]["Items"].createNestedObject();
	item["Address"] = pin;
	item["Name"] = name;
	item["Target"] = target;
	item["Resistance"] = 10000;
	item["ResistanceNTC"] = 10000;
	item["BCoefficient"] = 3950;
	item["BaseTemperature"] = 25;
	item["SupplyVoltage"] = 3.3;
}

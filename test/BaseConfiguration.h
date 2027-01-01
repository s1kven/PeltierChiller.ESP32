#pragma once

#ifndef _BaseConfiguration_
#define _BaseConfiguration_

#include <ArduinoJson.h>
#include "SimulatedBoard.h"

// Pins and addresses in the base configuration
const uint8_t POWER_BUTTON_PIN = 26;
const uint8_t POWER_SIGNAL_PIN = 27;
const uint8_t CHILLER_PS_PIN = 32;
const uint8_t CHILLER_PIN = 33;
const uint8_t PC_VOLTAGE_PIN = 35;
const uint8_t FAN_PWM_PIN = 2;
const uint8_t FAN_TACHO_PIN = 4;
const uint16_t POTENTIOMETER_ADDRESS = 46;
const uint8_t BME280_ADDRESS = 118;
const Ds18b20Address ROOM_SENSOR = {{ 40, 1, 1, 1, 1, 1, 1, 90 }};
const Ds18b20Address COLD_SENSOR = {{ 40, 3, 3, 3, 3, 3, 3, 210 }};
const Ds18b20Address HOT_SENSOR = {{ 40, 4, 4, 4, 4, 4, 4, 23 }};

// The configuration used by all tests, with the values from the scenarios in openspec/specs.
// A test changes only the values it is about.
DynamicJsonDocument getBaseConfiguration();

#endif

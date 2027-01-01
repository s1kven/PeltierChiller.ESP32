#pragma once

#ifndef _JsonComparison_
#define _JsonComparison_

#include <ArduinoJson.h>
#include <string>

// Fails the test if a value of the expected JSON is missing or different, and names its path.
// Decimal numbers may differ slightly, because the firmware stores them as float.
void assertContainsJson(JsonVariantConst expected, JsonVariantConst actual, const std::string& path = "");

#endif

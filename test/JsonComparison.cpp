#include <Arduino.h>
#include <unity.h>
#include "JsonComparison.h"

static bool isSameValue(JsonVariantConst expected, JsonVariantConst actual)
{
	if (expected.is<float>() && actual.is<float>())
	{
		return std::fabs(expected.as<float>() - actual.as<float>()) < 0.0001;
	}
	return expected == actual;
}

void assertContainsJson(JsonVariantConst expected, JsonVariantConst actual, const std::string& path)
{
	if (expected.is<JsonObjectConst>())
	{
		for (JsonPairConst item : expected.as<JsonObjectConst>())
		{
			assertContainsJson(item.value(), actual[item.key()], path + "/" + item.key().c_str());
		}
	}
	else if (expected.is<JsonArrayConst>())
	{
		TEST_ASSERT_EQUAL_MESSAGE(expected.size(), actual.size(), ("Number of items in " + path).c_str());
		for (size_t i = 0; i < expected.size(); i++)
		{
			assertContainsJson(expected[i], actual[i], path + "/" + std::to_string(i));
		}
	}
	else if (!isSameValue(expected, actual))
	{
		String expectedText;
		String actualText;
		serializeJson(expected, expectedText);
		serializeJson(actual, actualText);
		TEST_ASSERT_EQUAL_STRING_MESSAGE(expectedText.c_str(), actualText.c_str(), path.c_str());
	}
}

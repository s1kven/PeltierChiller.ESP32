#pragma once

// Replaces the Arduino String class.

#ifndef _FakeWString_
#define _FakeWString_

#include <cstddef>
#include <string>

class String
{
private:
	std::string _text;
	bool _isValid = true;

public:
	// As in the Arduino core, a String made from a null pointer returns a null pointer.
	// Response uses this to send "ErrorMessage": null.
	String(const char* text = "")
	{
		_isValid = text != nullptr;
		if (_isValid)
		{
			_text = text;
		}
	}

	const char* c_str() const
	{
		return _isValid ? _text.c_str() : nullptr;
	}

	size_t length() const
	{
		return _text.length();
	}

	void clear()
	{
		_text.clear();
	}

	bool concat(const char* text)
	{
		if (text == nullptr)
		{
			return false;
		}
		_text += text;
		_isValid = true;
		return true;
	}

	bool concat(char character)
	{
		_text += character;
		_isValid = true;
		return true;
	}

	String& operator+=(const String& other)
	{
		concat(other.c_str());
		return *this;
	}

	bool operator==(const String& other) const
	{
		return _isValid == other._isValid && _text == other._text;
	}
};

inline String operator+(const String& left, const String& right)
{
	String result(left);
	result += right;
	return result;
}

// ArduinoJson expects the type that the Arduino core uses for sums of strings.
class StringSumHelper : public String
{
public:
	StringSumHelper(const char* text) : String(text) {}
};

#endif

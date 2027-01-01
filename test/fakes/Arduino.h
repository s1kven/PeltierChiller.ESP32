#pragma once

// Replaces the Arduino core. It contains only what the firmware uses, and passes everything on
// to the simulated board.

#ifndef _FakeArduino_
#define _FakeArduino_

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include "WString.h"
#include "SimulatedBoard.h"

using std::isnan;

typedef uint8_t byte;

#define LOW 0x0
#define HIGH 0x1

#define INPUT 0x01
#define OUTPUT 0x03
#define INPUT_PULLUP 0x05

#define FALLING 0x02

#define PROGMEM
#define IRAM_ATTR

// 32 bits as on the ESP32, so calculations overflow in the same way.
inline uint32_t millis()
{
	return board.getTime();
}

inline void pinMode(uint8_t pin, uint8_t mode)
{
	board.setPinMode(pin, mode == OUTPUT, mode == INPUT_PULLUP);
}

inline void digitalWrite(uint8_t pin, uint8_t level)
{
	board.writeLevel(pin, level);
}

inline int digitalRead(uint8_t pin)
{
	return board.readLevel(pin);
}

inline void analogWrite(uint8_t pin, int value)
{
	board.writePwm(pin, value);
}

inline uint16_t analogRead(uint8_t pin)
{
	return board.readAnalog(pin);
}

inline uint32_t analogReadMilliVolts(uint8_t pin)
{
	return board.readMilliVolts(pin);
}

inline uint8_t digitalPinToInterrupt(uint8_t pin)
{
	return pin;
}

inline void attachInterruptArg(uint8_t pin, void (*handler)(void*), void* argument, int mode)
{
	board.setInterruptHandler(pin, handler, argument);
}

class SimulatedSerial
{
public:
	void begin(uint32_t baudRate) {}
	void setTimeout(uint32_t timeout) {}
	void setRxBufferSize(size_t size) {}
	void setTxBufferSize(size_t size) {}

	int available()
	{
		return board.serialInput.size();
	}

	String readString()
	{
		String content(board.serialInput.c_str());
		board.serialInput.clear();
		return content;
	}

	void println(const String& line)
	{
		board.serialOutput += std::string(line.c_str()) + "\r\n";
	}
};

class SimulatedEsp
{
public:
	void restart()
	{
		board.isRestarted = true;
	}
};

extern SimulatedSerial Serial;
extern SimulatedEsp ESP;

#endif

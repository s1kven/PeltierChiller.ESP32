#pragma once

// Replaces the 1-Wire library.

#ifndef _FakeOneWire_
#define _FakeOneWire_

#include "Arduino.h"

class OneWire
{
public:
	OneWire(uint8_t pin) {}
};

#endif

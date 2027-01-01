#pragma once

// Replaces the ESP32 timer driver. Only the types are needed.

#ifndef _FakeTimer_
#define _FakeTimer_

enum timer_group_t { TIMER_GROUP_0, TIMER_GROUP_1 };
enum timer_idx_t { TIMER_0, TIMER_1 };

#endif

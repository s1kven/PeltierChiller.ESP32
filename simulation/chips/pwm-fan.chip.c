// PWM fan with a tachometer for the Wokwi simulator.
//
// Measures the duty cycle of the PWM input and produces two tachometer pulses per
// revolution, at a speed proportional to the duty cycle.

#include "wokwi-api.h"
#include <stdlib.h>

#define MAX_RPM 3000
#define PULSES_PER_REVOLUTION 2

// The PWM signal is 1 kHz. Without an edge for this long, the input is constant.
#define NO_EDGE_TIMEOUT_US 2000

#define UPDATE_INTERVAL_US 1000

typedef struct {
  pin_t pwm;
  pin_t tacho;
  uint64_t last_rise;
  uint64_t last_edge;
  uint64_t high_time;
  bool has_rise;
  double duty;
  double phase;
  uint64_t last_update;
} chip_state_t;

static void on_pwm_change(void *user_data, pin_t pin, uint32_t value) {
  chip_state_t *chip = user_data;
  uint64_t now = get_sim_nanos();
  if (value == HIGH) {
    if (chip->has_rise && now > chip->last_rise) {
      chip->duty = (double)chip->high_time / (double)(now - chip->last_rise);
    }
    chip->last_rise = now;
    chip->has_rise = true;
  } else if (chip->has_rise) {
    chip->high_time = now - chip->last_rise;
  }
  chip->last_edge = now;
}

// Advances the rotation of the fan. The tachometer is HIGH in the first half of each pulse.
static void on_update(void *user_data) {
  chip_state_t *chip = user_data;
  uint64_t now = get_sim_nanos();

  if (now - chip->last_edge > (uint64_t)NO_EDGE_TIMEOUT_US * 1000) {
    chip->duty = pin_read(chip->pwm) == HIGH ? 1.0 : 0.0;
    chip->has_rise = false;
  }

  double pulses_per_second = chip->duty * MAX_RPM * PULSES_PER_REVOLUTION / 60.0;
  chip->phase += pulses_per_second * (double)(now - chip->last_update) / 1e9;
  chip->phase -= (uint32_t)chip->phase;
  chip->last_update = now;

  pin_write(chip->tacho, chip->phase < 0.5 ? HIGH : LOW);
}

void chip_init(void) {
  chip_state_t *chip = calloc(1, sizeof(chip_state_t));
  chip->pwm = pin_init("PWM", INPUT_PULLDOWN);
  chip->tacho = pin_init("TACHO", OUTPUT_HIGH);
  chip->last_update = get_sim_nanos();
  chip->last_edge = chip->last_update;

  const pin_watch_config_t watch_config = {
    .user_data = chip,
    .edge = BOTH,
    .pin_change = on_pwm_change,
  };
  pin_watch(chip->pwm, &watch_config);

  const timer_config_t timer_config = {
    .user_data = chip,
    .callback = on_update,
  };
  timer_t timer = timer_init(&timer_config);
  timer_start(timer, UPDATE_INTERVAL_US, true);
}

// I2C digital potentiometer for the Wokwi simulator.
//
// Stores the byte written to register 0 and prints it when it changes. Other registers are
// accepted and ignored.

#include "wokwi-api.h"
#include <stdio.h>
#include <stdlib.h>

#define I2C_ADDRESS 46
#define NO_VALUE -1

typedef struct {
  bool has_register;
  uint8_t reg;
  int value;
} chip_state_t;

static bool on_connect(void *user_data, uint32_t address, bool read) {
  chip_state_t *chip = user_data;
  chip->has_register = false;
  return true;
}

static uint8_t on_read(void *user_data) {
  chip_state_t *chip = user_data;
  return chip->value == NO_VALUE ? 0 : chip->value;
}

static bool on_write(void *user_data, uint8_t data) {
  chip_state_t *chip = user_data;
  if (!chip->has_register) {
    chip->has_register = true;
    chip->reg = data;
    return true;
  }
  if (chip->reg == 0 && chip->value != data) {
    chip->value = data;
    printf("Potentiometer value: %d\n", data);
  }
  return true;
}

void chip_init(void) {
  chip_state_t *chip = calloc(1, sizeof(chip_state_t));
  chip->value = NO_VALUE;

  const i2c_config_t i2c_config = {
    .user_data = chip,
    .address = I2C_ADDRESS,
    .scl = pin_init("SCL", INPUT_PULLUP),
    .sda = pin_init("SDA", INPUT_PULLUP),
    .connect = on_connect,
    .read = on_read,
    .write = on_write,
  };
  i2c_init(&i2c_config);
}

// BME280 temperature, humidity and pressure sensor for the Wokwi simulator.
//
// Implements only what the firmware uses. The calibration constants make the compensation
// formulas of the BME280 linear, so a slider value converts directly to raw data:
//
//   temperature: t_fine = (raw / 8 - 2 * T1) * T2 / 2048, degrees = t_fine / 5120
//   pressure:    pascals = (1048576 - raw) * 6250 / P1
//   humidity:    percent = raw * H2 / 65536

#include "wokwi-api.h"
#include <stdlib.h>

#define I2C_ADDRESS 118

#define REG_CALIBRATION_T_P 0x88
#define REG_CHIP_ID 0xD0
#define REG_RESET 0xE0
#define REG_CALIBRATION_H 0xE1
#define REG_DATA 0xF7

#define CHIP_ID 0x60
#define RESET_COMMAND 0xB6

#define T1 27504
#define T2 26435
#define P1 36477
#define H2 100

// The library treats these raw values as "sensor turned off" and returns 0.
#define RAW_20_BIT_OFF 0x80000
#define RAW_16_BIT_OFF 0x8000

typedef struct {
  uint8_t registers[256];
  bool has_register;
  uint8_t reg;
  uint32_t temperature_attr;
  uint32_t humidity_attr;
  uint32_t pressure_attr;
} chip_state_t;

static uint32_t to_raw(double value, uint32_t max, uint32_t off_value) {
  if (value < 0) {
    value = 0;
  }
  if (value > max) {
    value = max;
  }
  uint32_t raw = (uint32_t)(value + 0.5);
  return raw == off_value ? raw + 1 : raw;
}

static void write_20_bit(uint8_t *registers, uint32_t raw) {
  registers[0] = raw >> 12;
  registers[1] = raw >> 4;
  registers[2] = (raw & 0x0F) << 4;
}

static void write_16_bit_le(uint8_t *registers, uint16_t value) {
  registers[0] = value & 0xFF;
  registers[1] = value >> 8;
}

static void reset(chip_state_t *chip) {
  for (int i = 0; i < 256; i++) {
    chip->registers[i] = 0;
  }
  chip->registers[REG_CHIP_ID] = CHIP_ID;
  write_16_bit_le(&chip->registers[REG_CALIBRATION_T_P], T1);
  write_16_bit_le(&chip->registers[REG_CALIBRATION_T_P + 2], T2);
  write_16_bit_le(&chip->registers[REG_CALIBRATION_T_P + 6], P1);
  write_16_bit_le(&chip->registers[REG_CALIBRATION_H], H2);
}

static void measure(chip_state_t *chip) {
  double temperature = attr_read_float(chip->temperature_attr);
  double humidity = attr_read_float(chip->humidity_attr);
  double pressure = attr_read_float(chip->pressure_attr);

  double temperature_raw = (temperature * 5120.0 * 2048.0 / T2 + 2.0 * T1) * 8.0;
  double pressure_raw = 1048576.0 - pressure * P1 / 6250.0;
  double humidity_raw = humidity * 65536.0 / H2;

  write_20_bit(&chip->registers[REG_DATA], to_raw(pressure_raw, 0xFFFFF, RAW_20_BIT_OFF));
  write_20_bit(&chip->registers[REG_DATA + 3], to_raw(temperature_raw, 0xFFFFF, RAW_20_BIT_OFF));

  uint32_t humidity_value = to_raw(humidity_raw, 0xFFFF, RAW_16_BIT_OFF);
  chip->registers[REG_DATA + 6] = humidity_value >> 8;
  chip->registers[REG_DATA + 7] = humidity_value & 0xFF;
}

static bool on_connect(void *user_data, uint32_t address, bool read) {
  chip_state_t *chip = user_data;
  if (read) {
    measure(chip);
  } else {
    chip->has_register = false;
  }
  return true;
}

static uint8_t on_read(void *user_data) {
  chip_state_t *chip = user_data;
  return chip->registers[chip->reg++];
}

static bool on_write(void *user_data, uint8_t data) {
  chip_state_t *chip = user_data;
  if (!chip->has_register) {
    chip->has_register = true;
    chip->reg = data;
    return true;
  }
  if (chip->reg == REG_RESET) {
    if (data == RESET_COMMAND) {
      reset(chip);
    }
  } else {
    chip->registers[chip->reg] = data;
  }
  // A write with several bytes contains pairs of register and value.
  chip->has_register = false;
  return true;
}

void chip_init(void) {
  chip_state_t *chip = calloc(1, sizeof(chip_state_t));
  chip->temperature_attr = attr_init_float("temperature", 25.0);
  chip->humidity_attr = attr_init_float("humidity", 50.0);
  chip->pressure_attr = attr_init_float("pressure", 101325.0);
  reset(chip);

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

#pragma once
#include <Arduino.h>

bool is_known_i2c_addr(uint8_t addr);
void scan_i2c_devices();
void init_i2c_sensors();

// Reads SHT4x, applies EMA smoothing
// and feeds the 5-minute aggregators. Called every SAMPLE_INTERVAL.
void read_fast_sensors();

// Expire old temperature data and show an error on the OLED.
void expire_temperature();

// Convenience wrapper: read_fast_sensors() + cpu temp.
void read_sensors();

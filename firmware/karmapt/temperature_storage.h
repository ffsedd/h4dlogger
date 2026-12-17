#pragma once
#include "temperature_settings.h"

// Invalid or absent stored data leaves the default settings unchanged.
bool load_temperature_settings(TemperatureSettings &settings);
bool save_temperature_settings(const TemperatureSettings &settings);

#pragma once
#include <stdint.h>
#include "temperature_control.h"

struct ShellyStatus
{
  bool healthy;
  bool relay_known;
  bool relay_on;
  TemperatureDemand accepted;
};

void start_shelly_task();
void update_shelly_demand(TemperatureDemand demand, uint32_t sample_ms);
ShellyStatus shelly_status();

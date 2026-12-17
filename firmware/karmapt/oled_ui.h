#pragma once
#include "heating_activity.h"

void setup_oled(bool present);
void update_oled_sht40(bool success, float temperature, float humidity);
void show_oled_setting(HeatingActivity activity, float temperature);
void oled_ui_tick();

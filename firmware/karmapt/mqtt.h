#pragma once

// Flushes the 5-minute aggregators to MQTT and resets them.
void publish_Agg_values();

// Called after each sensor sample and control update.
void publish_heating_state();

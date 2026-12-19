#pragma once

// Flushes the 5-minute aggregators to MQTT and resets them.
void publish_Agg_values();

// Called after each sensor sample or a change in demand.
void publish_heating_state();

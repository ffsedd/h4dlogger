#pragma once
#include <Arduino.h>

// pir / radar status + aggregate structs live in state.h since
// MQTT and status reporting also need to read them.

// Configures the motion pins and attaches a CHANGE interrupt to each
// (Phase 1): motion is an asynchronous hardware edge, so we no longer
// poll it on a fixed timer — polling on SAMPLE_INTERVAL (2 s) could
// miss a pulse shorter than that entirely and always reported motion
// up to 2 s late.
void setup_RADAR();
void setup_PIR();

// Interrupt totals since boot; highs count callbacks that read the input high.
void pirInterruptCounts(uint32_t &edges, uint32_t &highs);

// Drains the ISR-captured pin state and folds the elapsed time into the
// duty-cycle aggregators. Called once per loop() iteration (NOT gated by
// SAMPLE_INTERVAL) from indooraq.ino, so motion timing/duty-cycle
// resolution tracks the loop cadence rather than the sensor sample
// cadence.
// Returns true for an observed high level or any high pulse since the last call.
bool read_motion_sensors();

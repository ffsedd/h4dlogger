#include <Arduino.h>
// Standalone diagnostic: disconnect other peripherals first. GPIO 5 is the
// AM312 input; edit this if the sensor is wired to another monitored pin.
constexpr uint8_t MOTION_PIN = 5;
constexpr uint8_t pins[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
constexpr size_t PIN_COUNT = sizeof(pins) / sizeof(pins[0]);
constexpr uint32_t INTERRUPT_LIMIT = 10000; // pause a noisy pin until reset
constexpr uint32_t SERIAL_INTERVAL_MS = 1000;

struct PinState {
  uint8_t pin;
  volatile uint32_t interrupts;
  volatile uint32_t sampledHigh;
  volatile bool limitReached;
  bool paused;
};
PinState states[PIN_COUNT] = {};
portMUX_TYPE pinMux = portMUX_INITIALIZER_UNLOCKED;
uint32_t lastSerial = 0;

void IRAM_ATTR onEdge(void *arg) {
  PinState *state = static_cast<PinState *>(arg);
  portENTER_CRITICAL_ISR(&pinMux);
  if (!state->limitReached) {
    state->interrupts++;
    if (digitalRead(state->pin)) state->sampledHigh++;
    if (state->interrupts >= INTERRUPT_LIMIT) state->limitReached = true;
  }
  portEXIT_CRITICAL_ISR(&pinMux);
}

// Detach a noisy pin from the main loop, so serial remains usable.
void pauseNoisyInterrupts() {
  for (size_t i = 0; i < PIN_COUNT; i++) {
    portENTER_CRITICAL(&pinMux);
    bool reached = states[i].limitReached;
    portEXIT_CRITICAL(&pinMux);
    if (reached && !states[i].paused) {
      detachInterrupt(digitalPinToInterrupt(states[i].pin));
      states[i].paused = true;
      Serial.printf("[WARN] GPIO %u interrupt paused at %lu callbacks; reset to re-enable.\n",
                    states[i].pin, (unsigned long)INTERRUPT_LIMIT);
    }
  }
}

String snapshot() {
  String out;
  out.reserve(1400);
  out += "{\"uptime_ms\":";
  out += String(millis());
  out += ",\"motion_pin\":";
  out += String(MOTION_PIN);
  out += ",\"pins\":[";
  for (size_t i = 0; i < PIN_COUNT; i++) {
    uint32_t count, highs;
    bool reached;
    portENTER_CRITICAL(&pinMux);
    count = states[i].interrupts;
    highs = states[i].sampledHigh;
    reached = states[i].limitReached;
    portEXIT_CRITICAL(&pinMux);
    if (i) out += ',';
    out += "{\"pin\":"; out += String(states[i].pin);
    out += ",\"level\":"; out += String(digitalRead(states[i].pin));
    out += ",\"interrupts\":"; out += String(count);
    out += ",\"sampled_high\":"; out += String(highs);
    out += ",\"paused\":"; out += reached ? "true" : "false";
    out += '}';
  }
  out += "]}";
  return out;
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\nMotion / GPIO diagnostic. All GPIO 0-10 are inputs.");
  Serial.println("Motion pin has no pull; other monitored pins use internal pulldowns.");
  for (size_t i = 0; i < PIN_COUNT; i++) {
    states[i].pin = pins[i];
    pinMode(pins[i], pins[i] == MOTION_PIN ? INPUT : INPUT_PULLDOWN);
    attachInterruptArg(digitalPinToInterrupt(pins[i]), onEdge, &states[i], CHANGE);
  }

}

void loop() {
  pauseNoisyInterrupts();
  uint32_t now = millis();
  if (now - lastSerial >= SERIAL_INTERVAL_MS) {
    lastSerial = now;
    Serial.println(snapshot());
  }
  delay(5);
}

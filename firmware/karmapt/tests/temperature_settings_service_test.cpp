#include "../temperature_settings_service.h"
#include <assert.h>

static bool save_ok = true;
static int saves = 0;
static TemperatureSettings saved;
static bool save(const TemperatureSettings &settings) {
  ++saves;
  if (!save_ok) return false;
  saved = settings;
  return true;
}

int main() {
  TemperatureSettings settings;
  TemperatureSettingsService service(settings, save);
  using A = HeatingActivity;
  assert(service.adjust(A::active, 1, 100));
  assert(settings.inhibit(A::active) == 26.0f);
  assert(service.tick(5099) && saves == 0);
  save_ok = false;
  assert(!service.tick(5100) && saves == 1);
  assert(service.tick(10099) && saves == 1);
  save_ok = true;
  assert(service.tick(10100) && saves == 2);
  assert(saved.inhibit(A::active) == 26.0f);
  assert(service.set_and_save(49, 220) == SettingsUpdate::invalid && saves == 2);
  assert(service.set_and_save(260, 220) == SettingsUpdate::ok && saves == 2);
  save_ok = false;
  assert(service.set_and_save(250, 200) == SettingsUpdate::save_failed);
  assert(settings.inhibit(A::active) == 26.0f && settings.inhibit(A::idle) == 22.0f);
  save_ok = true;
  assert(service.set_and_save(250, 200) == SettingsUpdate::ok);
  assert(settings.inhibit(A::active) == 25.0f && settings.inhibit(A::idle) == 20.0f);
  assert(service.adjust(A::idle, 1, 20000));
  assert(settings.inhibit(A::idle) == 21.0f);
  save_ok = false;
  assert(service.set_and_save(250, 210) == SettingsUpdate::save_failed);
  save_ok = true;
  assert(service.set_and_save(250, 210) == SettingsUpdate::ok);
  assert(saved.inhibit(A::idle) == 21.0f);
  assert(service.set_and_save(260, 200) == SettingsUpdate::ok);
  const int count = saves;
  assert(service.tick(30000) && saves == count);
  assert(service.adjust(A::active, 1, 0xfffffff0u));
  assert(service.tick(4983u) && saves == count);
  assert(service.tick(4984u) && saves == count + 1);
  assert(service.adjust(A::idle, -2, 6000));
  assert(settings.tenths(A::idle) == 180);
  assert(service.adjust(A::idle, -20, 6001));
  assert(settings.tenths(A::idle) == 50);
  assert(service.adjust(A::active, 10, 6002));
  assert(settings.tenths(A::active) == 350);
}

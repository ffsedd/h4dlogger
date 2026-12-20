#include <assert.h>
#include <string.h>
#include "../temperature_storage.cpp"

static uint8_t bytes[5];
static size_t stored_size = 0;
static bool fail_commit = false;
esp_err_t nvs_open(const char *, int, nvs_handle_t *handle) { *handle = 1; return ESP_OK; }
esp_err_t nvs_get_blob(nvs_handle_t, const char *, void *out, size_t *size) {
  if (!stored_size || *size < stored_size) return 1;
  memcpy(out, bytes, stored_size); *size = stored_size; return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t, const char *, const void *value, size_t size) {
  if (size > sizeof(bytes)) return 1;
  memcpy(bytes, value, size); stored_size = size; return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t) { return fail_commit ? 1 : ESP_OK; }
void nvs_close(nvs_handle_t) {}

int main() {
  TemperatureSettings defaults;
  assert(!load_temperature_settings(defaults));
  assert(defaults.inhibit(HeatingActivity::active) == 25.0f);
  assert(defaults.set(240, 350));
  assert(save_temperature_settings(defaults));
  TemperatureSettings restored;
  assert(load_temperature_settings(restored));
  assert(restored.inhibit(HeatingActivity::active) == 24.0f);
  assert(restored.inhibit(HeatingActivity::idle) == 35.0f);
  // Both storage formats round valid fractions to the nearest whole degree.
  bytes[1] = 244; bytes[2] = 0; bytes[3] = 245; bytes[4] = 0;
  assert(load_temperature_settings(restored));
  assert(restored.tenths(HeatingActivity::active) == 240);
  assert(restored.tenths(HeatingActivity::idle) == 250);
  stored_size = 3; bytes[0] = 1; bytes[1] = 48; bytes[2] = 40;
  assert(load_temperature_settings(restored));
  assert(restored.tenths(HeatingActivity::active) == 240);
  assert(restored.tenths(HeatingActivity::idle) == 200);
  bytes[1] = 49;
  assert(load_temperature_settings(restored));
  assert(restored.tenths(HeatingActivity::active) == 250);
  bytes[1] = 9;
  assert(!load_temperature_settings(restored));
  bytes[0] = 3;
  assert(!load_temperature_settings(restored));
  assert(restored.tenths(HeatingActivity::active) == 250);
  stored_size = 5; bytes[0] = 2; bytes[1] = 95; bytes[2] = 1;
  assert(!load_temperature_settings(restored)); // 351 is out of range
  fail_commit = true;
  assert(!save_temperature_settings(restored));
}

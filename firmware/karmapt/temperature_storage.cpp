#include "temperature_storage.h"
#include <nvs.h>

namespace {
constexpr uint8_t format_version = 1;
}

bool load_temperature_settings(TemperatureSettings &settings)
{
  nvs_handle_t handle;
  if (nvs_open("temp_settings", NVS_READONLY, &handle) != ESP_OK) return false;
  uint8_t data[3] = {};
  size_t size = sizeof(data);
  esp_err_t result = nvs_get_blob(handle, "limits", data, &size);
  nvs_close(handle);
  return result == ESP_OK && size == sizeof(data) && data[0] == format_version &&
         settings.set(data[1], data[2]);
}

bool save_temperature_settings(const TemperatureSettings &settings)
{
  const uint8_t data[] = {format_version,
    static_cast<uint8_t>(settings.half_degrees(HeatingActivity::active)),
    static_cast<uint8_t>(settings.half_degrees(HeatingActivity::idle))};
  nvs_handle_t handle;
  if (nvs_open("temp_settings", NVS_READWRITE, &handle) != ESP_OK) return false;
  esp_err_t result = nvs_set_blob(handle, "limits", data, sizeof(data));
  if (result == ESP_OK) result = nvs_commit(handle);
  nvs_close(handle);
  return result == ESP_OK;
}

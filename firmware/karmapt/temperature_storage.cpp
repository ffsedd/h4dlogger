#include "temperature_storage.h"
#include <nvs.h>

namespace {
constexpr uint8_t format_version = 2;

bool load_limits(TemperatureSettings &settings, int active, int idle)
{
  if (active < 50 || active > 350 || idle < 50 || idle > 350) return false;
  return settings.set(((active + 5) / 10) * 10, ((idle + 5) / 10) * 10);
}
}

bool load_temperature_settings(TemperatureSettings &settings)
{
  nvs_handle_t handle;
  if (nvs_open("temp_settings", NVS_READONLY, &handle) != ESP_OK) return false;
  uint8_t data[5] = {};
  size_t size = sizeof(data);
  esp_err_t result = nvs_get_blob(handle, "limits", data, &size);
  nvs_close(handle);
  if (result != ESP_OK) return false;
  if (size == 3 && data[0] == 1) return load_limits(settings, data[1] * 5, data[2] * 5);
  if (size != sizeof(data) || data[0] != format_version) return false;
  return load_limits(settings, data[1] | (data[2] << 8), data[3] | (data[4] << 8));
}

bool save_temperature_settings(const TemperatureSettings &settings)
{
  const int active = settings.tenths(HeatingActivity::active);
  const int idle = settings.tenths(HeatingActivity::idle);
  const uint8_t data[] = {format_version, static_cast<uint8_t>(active),
    static_cast<uint8_t>(active >> 8), static_cast<uint8_t>(idle),
    static_cast<uint8_t>(idle >> 8)};
  nvs_handle_t handle;
  if (nvs_open("temp_settings", NVS_READWRITE, &handle) != ESP_OK) return false;
  esp_err_t result = nvs_set_blob(handle, "limits", data, sizeof(data));
  if (result == ESP_OK) result = nvs_commit(handle);
  nvs_close(handle);
  return result == ESP_OK;
}

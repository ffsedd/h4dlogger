#pragma once
#include <stdint.h>
#include "temperature_settings.h"

enum class SettingsUpdate { ok, invalid, save_failed };

// Encoder edits are delayed to limit writes; network edits save before applying.
class TemperatureSettingsService {
 public:
  using Save = bool (*)(const TemperatureSettings &);
  TemperatureSettingsService(TemperatureSettings &settings, Save save)
      : settings_(settings), save_(save) {}

  // Only the encoder display sees edits during the one-second grace period.
  const TemperatureSettings &preview() const {
    return pending_ ? edited_ : settings_;
  }

  bool adjust(HeatingActivity activity, int steps, uint32_t now) {
    // Each encoder step is 1 °C. Stored settings use tenths of a degree.
    if (!pending_) edited_ = settings_;
    if (!edited_.adjust(activity, steps * 10)) return false;
    pending_ = true;
    dirty_ = true;
    changed_at_ = now;
    return true;
  }

  // Return false only on a failed write; retry after another five seconds.
  bool tick(uint32_t now) {
    if (!dirty_) return true;
    const uint32_t elapsed = now - changed_at_;
    if (pending_ && elapsed >= 1000) {
      settings_ = edited_;
      pending_ = false;
    }
    if (elapsed < 5000) return true;
    if (save_(settings_)) { dirty_ = false; return true; }
    changed_at_ = now;
    return false;
  }

  SettingsUpdate set_and_save(int active, int idle) {
    TemperatureSettings updated = settings_;
    if (!updated.set(active, idle)) return SettingsUpdate::invalid;
    if (!dirty_ && active == settings_.tenths(HeatingActivity::active) &&
        idle == settings_.tenths(HeatingActivity::idle)) return SettingsUpdate::ok;
    if (!save_(updated)) return SettingsUpdate::save_failed;
    settings_ = updated;
    pending_ = false;
    dirty_ = false;
    return SettingsUpdate::ok;
  }

 private:
  TemperatureSettings &settings_;
  Save save_;
  TemperatureSettings edited_;
  bool pending_ = false;
  bool dirty_ = false;
  uint32_t changed_at_ = 0;
};

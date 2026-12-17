#pragma once
#include <stdint.h>

// Streak is persisted by the caller before a Wi-Fi recovery reboot.
class WifiRebootBackoff {
 public:
  WifiRebootBackoff(uint32_t base_ms, uint32_t max_stage, uint32_t stable_ms)
      : base_ms_(base_ms), max_stage_(max_stage), stable_ms_(stable_ms) {}

  void set_streak(uint32_t streak) { streak_ = streak > max_stage_ ? max_stage_ : streak; }
  uint32_t streak() const { return streak_; }
  uint32_t next_streak() const { return streak_ < max_stage_ ? streak_ + 1 : max_stage_; }
  uint32_t delay_ms() const { return base_ms_ << streak_; }

  void observe(bool connected, uint32_t now) {
    if (!observed_ || connected != connected_) {
      observed_ = true;
      connected_ = connected;
      since_ = now;
    }
  }
  bool reboot_due(uint32_t now) const {
    return observed_ && !connected_ && static_cast<uint32_t>(now - since_) >= delay_ms();
  }
  bool stable_connection(uint32_t now) const {
    return observed_ && connected_ && streak_ > 0 &&
           static_cast<uint32_t>(now - since_) >= stable_ms_;
  }

 private:
  const uint32_t base_ms_, max_stage_, stable_ms_;
  uint32_t streak_ = 0, since_ = 0;
  bool observed_ = false, connected_ = false;
};

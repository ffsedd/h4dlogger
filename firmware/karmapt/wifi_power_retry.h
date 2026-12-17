#pragma once
#include <stddef.h>

// The boot attempt uses index 0. Each failed retry advances; after a
// successful connection, the first reconnect reuses the successful limit.
class WifiPowerRetry
{
public:
  explicit WifiPowerRetry(size_t levels) : levels_(levels) {}

  void connected(size_t attemptedIndex) { index_ = attemptedIndex; advance_ = false; }

  size_t next()
  {
    if (advance_ && levels_ > 0)
      index_ = (index_ + 1) % levels_;
    advance_ = true;
    return index_;
  }

private:
  const size_t levels_;
  size_t index_ = 0;
  bool advance_ = true;
};

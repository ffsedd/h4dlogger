#pragma once
#include <stdint.h>

inline bool motion_recent(uint32_t now, uint32_t last, uint32_t hold)
{
  return last != 0 && now - last <= hold;
}

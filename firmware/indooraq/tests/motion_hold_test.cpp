#include "../motion_hold.h"
#include <cassert>

int main()
{
  assert(!motion_recent(10, 0, 30));
  assert(motion_recent(100, 70, 30));
  assert(!motion_recent(101, 70, 30));
  assert(motion_recent(5, UINT32_MAX - 4, 10));
  assert(!motion_recent(6, UINT32_MAX - 4, 10));
}

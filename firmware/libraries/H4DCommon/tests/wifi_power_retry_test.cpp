#include "../src/WifiPowerRetry.h"
#include <cassert>
int main() {
  WifiPowerRetry retry(3);
  assert(retry.next() == 1);  // 8.5 dBm boot attempt failed
  assert(retry.next() == 2);
  assert(retry.next() == 0);  // bounded sequence wraps
  assert(retry.next() == 1);
  retry.connected(1);
  assert(retry.next() == 1);  // reconnect at last successful setting
  assert(retry.next() == 2);  // then advance on another failure
  retry.connected(2);
  assert(retry.next() == 2);
  assert(retry.next() == 0);
  // A queued change is skipped if the previous power reconnects first.
  retry.connected(2);
  assert(retry.next() == 2);
}

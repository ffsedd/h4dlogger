#include "H4DTimeSync.h"
#include <Arduino.h>
#include <time.h>

void sync_ntp_time(const char *timezoneInfo, const char *serverName, void (*onSuccess)())
{
  configTzTime(timezoneInfo, serverName);

  Serial.println("[NTP] Waiting for time sync...");
  time_t now = 0;
  int retry = 0;
  const int max_retry = 30; // ~15s
  while ((now = time(nullptr)) < 24 * 3600 && retry < max_retry)
  {
    delay(500);
    Serial.print(".");
    retry++;
  }

  if (retry >= max_retry)
  {
    Serial.println("\n[NTP] Time sync failed!");
  }
  else
  {
    Serial.println("\n[NTP] Time synced!");
    if (onSuccess) onSuccess();
  }
}

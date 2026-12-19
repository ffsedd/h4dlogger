#pragma once

void sync_ntp_time(const char *timezoneInfo, const char *serverName, void (*onSuccess)() = nullptr);

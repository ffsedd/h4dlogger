#pragma once
#include <ArduinoJson.h>
#include "shelly.h"

inline bool parse_shelly_response(const char *body, bool post,
                                  TemperatureDemand demand, ShellyStatus &result)
{
  JsonDocument doc;
  if (deserializeJson(doc, body)) return false;
  const JsonVariantConst relayError = doc["relay_error"];
  const JsonVariantConst relay = doc["relay"];
  if (relayError.isUnbound() || relay.isUnbound() ||
      !(relay.isNull() || relay.is<bool>()) || !doc["mode"].is<const char *>() ||
      !doc["auto_valid"].is<bool>() || !doc["auto_demand"].is<bool>() ||
      !relayError.isNull()) return false;
  if (post && (!doc["auto_valid"].as<bool>() ||
               doc["auto_demand"].as<bool>() != (demand == TemperatureDemand::permit)))
    return false;
  result.healthy = post;
  result.relay_known = doc["relay"].is<bool>();
  result.relay_on = result.relay_known && doc["relay"].as<bool>();
  result.accepted = post ? demand : TemperatureDemand::unavailable;
  return true;
}

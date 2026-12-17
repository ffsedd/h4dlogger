#include "shelly_response.h"
#include <assert.h>
int main()
{
  using D = TemperatureDemand;
  ShellyStatus s = {false, false, false, D::unavailable};
  const char *off = "{\"mode\":\"AUTO\",\"auto_valid\":true,\"auto_demand\":false,\"relay\":false,\"relay_error\":null}";
  assert(parse_shelly_response(off, false, D::permit, s));
  assert(!s.healthy && s.relay_known && !s.relay_on);
  assert(parse_shelly_response(off, true, D::inhibit, s));
  assert(s.healthy && s.accepted == D::inhibit && !s.relay_on);
  assert(!parse_shelly_response(off, true, D::permit, s));
  assert(!parse_shelly_response("not json", false, D::permit, s));
  assert(!parse_shelly_response("{\"mode\":\"AUTO\",\"auto_valid\":true,\"auto_demand\":true}", true, D::permit, s));
  assert(!parse_shelly_response("{\"mode\":\"AUTO\",\"auto_valid\":false,\"auto_demand\":true,\"relay\":true,\"relay_error\":null}", true, D::permit, s));
  assert(!parse_shelly_response("{\"mode\":\"AUTO\",\"auto_valid\":true,\"auto_demand\":true,\"relay\":true,\"relay_error\":\"RPC error\"}", true, D::permit, s));
  assert(parse_shelly_response("{\"mode\":\"BOOST\",\"auto_valid\":true,\"auto_demand\":false,\"relay\":true,\"relay_error\":null}", true, D::inhibit, s));
  assert(s.relay_known && s.relay_on && s.accepted == D::inhibit);
}

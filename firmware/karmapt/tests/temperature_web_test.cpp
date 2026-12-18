#include "../temperature_web.h"
#include <assert.h>

int main() {
  int value = -1;
  assert(parse_temperature_limit("5", value) && value == 10);
  assert(parse_temperature_limit("22.5", value) && value == 45);
  assert(parse_temperature_limit("35.0", value) && value == 70);
  const char *invalid[] = {"", "4.5", "35.5", "22.1", "22.", "22.50",
      "-1", "+22", " 22", "22x", "nan", "99999999999999999999"};
  for (const char *text : invalid) {
    value = -1;
    assert(!parse_temperature_limit(text, value) && value == -1);
  }
}

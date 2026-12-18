#include "encoder_input.h"
#include <assert.h>
int main()
{
  EncoderInput e;
  e.begin(0,0,false,0);
  assert(e.update_rotation(0,1)==0);
  assert(e.update_rotation(1,1)==0);
  assert(e.update_rotation(1,0)==0);
  assert(e.update_rotation(0,0)==-1);
  assert(e.update_rotation(1,0)==0);
  assert(e.update_rotation(1,1)==0);
  assert(e.update_rotation(0,1)==0);
  assert(e.update_rotation(0,0)==1);
  assert(e.update_rotation(1,1)==0); // invalid transition discards partial turn
  e.begin(0,0,false,0);
  assert(e.accelerated_step(1, 1000) == 1);
  assert(e.accelerated_step(1, 1250) == 1);
  assert(e.accelerated_step(1, 1499) == 2);
  assert(e.accelerated_step(1, 1599) == 2);
  assert(e.accelerated_step(1, 1698) == 5);
  assert(e.accelerated_step(-1, 1700) == -1);
  assert(e.accelerated_step(-1, 1750) == -5);
  e.begin(0,0,false,0);
  assert(e.accelerated_step(1, 0xfffffff0u) == 1);
  assert(e.accelerated_step(1, 20) == 5);
  assert(e.accelerated_step(0, 30) == 0);
  assert(!e.update_button(true,10));
  assert(!e.update_button(false,20));
  assert(!e.update_button(true,25));
  assert(!e.update_button(true,54));
  assert(e.update_button(true,55));
  assert(!e.update_button(true,100));
  assert(!e.update_button(false,105));
  assert(!e.update_button(false,135));
  assert(!e.update_button(true,140));
  assert(e.update_button(true,170));
}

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
  for (int i = 0; i < 3; ++i) {
    assert(e.update_rotation(1,0)==0);
    assert(e.update_rotation(1,1)==0);
    assert(e.update_rotation(0,1)==0);
    assert(e.update_rotation(0,0)==1);
  }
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

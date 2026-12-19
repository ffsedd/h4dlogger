#include "../src/H4DAggregationWindow.h"
#include "../src/H4DAggregators.h"
#include <cassert>

int main()
{
  AggregationWindow window;
  window.start(12000);
  assert(!window.due(311999, 300000));
  assert(window.due(312000, 300000));
  assert(window.midpoint(312000, 1300) == 1150);
  // A disconnected publisher continues collecting into the same window.
  assert(window.midpoint(912000, 1900) == 1450);
  window.start(UINT32_MAX - 999);
  assert(window.due(1000, 2000));
  assert(window.midpoint(1000, 2000) == 1999);

  AggMinMax values;
  assert(isnan(values.mean()));
  values.add(-2);
  values.add(8);
  assert(values.min == -2 && values.max == 8 && values.mean() == 3);
  values.reset();
  assert(!values.count && isnan(values.mean()));

  MotionAggregator motion;
  motion.addInterval(true, 10);
  motion.addInterval(false, 30);
  assert(motion.fraction() == 0.25f);
  motion.reset();
  assert(!motion.totalMs && motion.fraction() == 0);
}

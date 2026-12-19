#include "../src/H4DFilters.h"
#include <cassert>

int main()
{
  FilteredMeasurement filter;
  filter.update(10, UINT32_MAX - 999);
  assert(filter.smooth == 10 && filter.gradient == 0);
  filter.update(22, 1000);
  assert(filter.smooth == 12 && filter.gradient == 0);
  assert(isnan(filter.slopePerMinute()));
  filter.update(26, 5000);
  assert(filter.smooth == 16 && filter.gradient == 1 && filter.aggregate.count == 3);
  assert(filter.slopePerMinute() == 60);
  filter.update(NAN, 6000);
  assert(!filter.aggregate.count && isnan(filter.smooth));
  assert(isnan(filter.slopePerMinute()));
  filter.update(5, 8000);
  assert(filter.smooth == 5 && filter.gradient == 0);
}

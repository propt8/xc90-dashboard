#include <cassert>
#include <cstdio>
#include "src/counters.h"
using namespace counters;
int main() {
  Feed feed{};
  auto put=[&](unsigned id,unsigned value,unsigned time){ return feed.push(id,value,time,100); };
  assert(!put(USED,254,1).valid);
  assert(!put(RECOVERED,100,2).valid);
  assert(put(USED,2,51).ticks==4);
  Delta stopped=put(RECOVERED,100,52);
  assert(stopped.valid && stopped.ticks==0);
  assert(!put(RAW,245,0xfffffff0).valid);
  assert(!put(FILTERED,20,1).valid);
  assert(put(RAW,5,20).ticks==16);
  assert(put(FILTERED,22,52).ticks==2);
  put(ELECTRIC_TIMEOUT,1,55);
  assert(!put(USED,5,70).valid && !put(RECOVERED,105,73).valid);
  assert(put(RAW,8,90).ticks==3);
  put(ELECTRIC_TIMEOUT,0,95);
  assert(!put(RECOVERED,105,100).valid);
  assert(put(RECOVERED,107,110).ticks==2);
  assert(!put(RECOVERED,110,110).valid);
  assert(!put(RECOVERED,113,400).valid);
  put(NEW_TRIP,1,420);
  assert(!put(RECOVERED,0,430).valid);
  assert(!put(HEATER,3,480).valid);
  put(FUEL_TIMEOUT,1,485);
  assert(!put(HEATER,4,490).valid);
  assert(!put(METRES,254,490).valid);
  assert(put(METRES,1,510).ticks==3);
  assert(!put(METRES,256,520).valid && !put(METRES,10,530).valid);
  assert(!feed.push(METRES,11,540,0).valid);
  for(unsigned first=0;first<256;++first) for(unsigned delta=0;delta<256;++delta) {
    Track t{};
    assert(!t.next(first,1,100).valid);
    auto step=t.next((first+delta)&255u,2,100);
    assert(step.valid && step.ticks==delta);
  }
  puts("OK: 65536 byte transitions, separate sources, inactivity, timeout, reset and rollover");
}

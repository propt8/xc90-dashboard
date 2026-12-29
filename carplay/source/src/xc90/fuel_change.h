#pragma once
#include "readings.h"

namespace trip {
// APS may only update once per kilometre. Keep at most one later change,
// not a stream of driving history. Never use an unknown unit as a new value.
struct Change {
  Fuel before,after;
  unsigned elapsed;
  bool pending,done;
  static bool differs(const Fuel &a,const Fuel &b,FuelField key,int x,int y) {
    return b.has(key) && y>=0 && y<10000 && (a.has(key) ? x!=y : y>0);
  }
  void observe(const Fuel &sample,unsigned ms) {
    if(pending || done || ms>600000 || sample.status!=1) return;
    if(!differs(before,sample,CURRENT,before.current,sample.current) &&
       !differs(before,sample,AVERAGE,before.average,sample.average)) return;
    after=sample;
    elapsed=ms;
    pending=true;
  }
};
}

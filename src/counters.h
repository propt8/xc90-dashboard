#pragma once
// Decoder for an ordered feed of IHU counters, not a way to subscribe to it.
// Only used for desktop replay until delivery and scaling can be verified.
// An input source must report discontinuities and supply an interval bound
// below which fewer than 256 ticks can arrive. No default calibration.
namespace counters {
enum Id : unsigned {
  RAW=0xaf80, FILTERED=0xaf81, HEATER=0xaf82, METRES=0xaf84,
  USED=0xaf85, RECOVERED=0xaf86, NEW_TRIP=0xaf87,
  FUEL_TIMEOUT=0xaf8c, ELECTRIC_TIMEOUT=0xaf8d
};
struct Delta {
  bool valid;
  unsigned ticks;
};
struct Track {
  bool started;
  unsigned last, stamp;
  Delta next(unsigned value, unsigned now, unsigned maxGap) {
    unsigned dt=now-stamp;
    bool ok=started && dt && dt<=maxGap;
    unsigned change=(value-last)&255u;
    started=true;
    last=value;
    stamp=now;
    return {ok,ok?change:0u};
  }
};
struct Feed {
  Track raw,filtered,heater,metres,used,recovered;
  bool noFuel,noEnergy;
  void interruptFuel() { raw={}; filtered={}; heater={}; }
  void interruptEnergy() { used={}; recovered={}; }
  void gap() { interruptFuel(); interruptEnergy(); metres={}; }
  Delta push(unsigned id, unsigned value, unsigned ms, unsigned maxGap) {
    if(value>255u) { gap(); return {}; }
    switch(id) {
    case FUEL_TIMEOUT: noFuel=value!=0; if(noFuel) interruptFuel(); break;
    case ELECTRIC_TIMEOUT: noEnergy=value!=0; if(noEnergy) interruptEnergy(); break;
    case NEW_TRIP: if(value) gap(); break;
    case RAW: if(!noFuel) return raw.next(value,ms,maxGap); break;
    case FILTERED: if(!noFuel) return filtered.next(value,ms,maxGap); break;
    case HEATER: if(!noFuel) return heater.next(value,ms,maxGap); break;
    case METRES: return metres.next(value,ms,maxGap);
    case USED: if(!noEnergy) return used.next(value,ms,maxGap); break;
    case RECOVERED: if(!noEnergy) return recovered.next(value,ms,maxGap); break;
    }
    return {};
  }
};
}

#pragma once
// Read-only IHU 3.2 app interface. Record layout and callback ABI adapted from
// Enzo-Amorim/sensus-apps, dash/host/car.c (MIT, see NOTICE.txt).
#include "readings.h"
namespace trip {
typedef void *(*Instance)();
typedef void (*Init)(void *);
typedef void *(*Info)(void *,void *);
typedef int (*Unit)(void *);
typedef BOOL (*Listener)(void *,const void *);
typedef void (*Notify)(void *,int);
static Info readInfo,readExtension;
static void *object;
static int status;
static HANDLE lib;
static Extra defaults;

template<typename T> static T load(const wchar_t *name) {
  return (T)GetProcAddressW(lib,name);
}
static void units() {
  Instance create=load<Instance>(L"?GetInstance@QVICIFLocale@@SAPAV1@XZ");
  void *locale=create?create():0;
  if(!locale) return;
  const wchar_t *const queries[]={
    L"?RequestGetTemperatureUnit@QVICIFLocale@@QBA?AW4QVICIF_TEMP_UNIT@QVICIFCommon@@XZ",
    L"?RequestGetClockFormat@QVICIFLocale@@QBA?AW4QVICIF_CLK_FMT@QVICIFCommon@@XZ",
    L"?RequestGetSpeedUnit@QVICIFLocale@@QBA?AW4QVICIF_SPD_UNIT@QVICIFCommon@@XZ"
  };
  for(int i=0;i<3;++i) {
    Unit read=load<Unit>(queries[i]);
    if(read) defaults.put(TEMP_UNIT+i,read(locale));
  }
}

// The system callback's two position arguments are deliberately unnamed and ignored.
// Static storage outlives any pending callback. No logging or UI calls on its thread.
static unsigned packed, generation;
static int listening;
static void ignore(void *) {}
static void moved(void *,int,int,unsigned both) {
  if(!__atomic_load_n(&listening,__ATOMIC_ACQUIRE)) return;
  __atomic_store_n(&packed,both,__ATOMIC_RELAXED);
  __atomic_fetch_add(&generation,1,__ATOMIC_RELEASE);
}
static void *const callbacks[]={(void*)ignore,(void*)ignore,(void*)ignore,(void*)moved,
  (void*)ignore,(void*)ignore,(void*)ignore,(void*)ignore};
static struct { void *const *table; } listener={callbacks};
static Listener drop;
static Notify notify;
static void *stat;
static unsigned seen;
static bool detached=true;
static void stop() {
  if(__atomic_exchange_n(&listening,0,__ATOMIC_ACQ_REL)) {
    notify(stat,0);
    detached=(drop(stat,&listener)&255)!=0;
  }
}
static void motion() {
  defaults.motionStatus=-1;
  if(!detached) return;
  Instance create=load<Instance>(L"?GetInstance@QVICIFCarStat@@SAPAV1@XZ");
  Init init=load<Init>(L"?Initialize@QVICIFCarStat@@QAAXXZ");
  Listener add=load<Listener>(L"?AddEventCallback@QVICIFCarStat@@QAA_NPBVAbstractQVICIFCarStatCallBack@@@Z");
  drop=load<Listener>(L"?DeleteEventCallback@QVICIFCarStat@@QAA_NPBVAbstractQVICIFCarStatCallBack@@@Z");
  notify=load<Notify>(L"?RequestNotificationSetCarStat@QVICIFCarStat@@QBAXW4QVICIF_NOTIFICATION_SET@1@@Z");
  if(!create||!init||!add||!drop||!notify) return;
  defaults.motionStatus=-2;
  if(!stat) {stat=create(); if(!stat) return; init(stat);}
  if(!(add(stat,&listener)&255)) return;
  seen=__atomic_load_n(&generation,__ATOMIC_ACQUIRE);
  __atomic_store_n(&listening,1,__ATOMIC_RELEASE);
  defaults.motionStatus=0;
  notify(stat,1);
}

// Do not interpret the alternating trip-computer average as a live signal.
// Use each fresh motion sample once, including a stationary reading.
// The km/h and tenths-of-a-degree scales follow Dash host/glue.c, uncalibrated here.
static int speedSum, speedCount, peak;
static int fuelState(int raw) {
  // 0 ambiguous zero, 1 nonzero raw (scale unknown), -1 outside display range
  return raw==0 ? 0 : raw>0 && raw<10000 ? 1 : -1;
}
static void derive(const Record &r, Extra &e) {
  e.put(FUEL_STATE,fuelState(r.currentFuel));
  e.put(MEAN_FUEL_STATE,fuelState(r.averageFuel));
  if(e.motionStatus==1 && e.has(SPEED)) {
    int speed=e.values[SPEED];
    if(speed>=0 && speed<360) {
      e.put(EST_SPEED,speed);
      if(speedCount>=500000) { speedCount/=2; speedSum/=2; }
      ++speedCount;
      speedSum+=speed;
      if(speed>peak) peak=speed;
    }
  }
  e.put(MOTION_COUNT,speedCount);
  if(speedCount) e.put(EST_PEAK,peak);
  if(speedCount>=2) e.put(EST_MEAN_X10,(10*speedSum+speedCount/2)/speedCount);
}
static bool first;
static void start() {
  stop(); defaults=Extra{}; first=true;
  speedSum=speedCount=peak=0;
}
static int setup() {
  if(status) return status;
  if(!lib) lib=LoadLibraryW(L"QtVictoriaIF.dll");
  if(!lib) return -1;
  Instance instance=load<Instance>(L"?GetInstance@QVICIFCarSignal@@SAPAV1@XZ");
  Init init=load<Init>(L"?Initialize@QVICIFCarSignal@@QAAXXZ");
  readInfo=load<Info>(L"?GetInfo@QVICIFCarSignal@@QBA?AUQVICIF_CarSignal_Info@@XZ");
  readExtension=load<Info>(L"?GetInfoExtension@QVICIFCarSignal@@QBA?AUQVICIF_CarSignal_Info_Extension@@XZ");
  if(!instance||!init||!readInfo) return status=-2;
  object=instance();
  if(!object) return -3;
  init(object);
  return status=1;
}
static bool bounded(Info read,unsigned char (&storage)[512],unsigned size) {
  memset(storage,0xa5,sizeof storage);
  read(object,storage);
  for(unsigned i=size;i<sizeof storage;++i) if(storage[i]!=0xa5) return false;
  return true;
}
static int snapshot(Record &out) {
  int rc=setup();
  if(rc!=1) return rc;
  alignas(8) unsigned char storage[512];
  if(!bounded(readInfo,storage,sizeof out)) return -4;
  for(unsigned i=12;i<sizeof out;i+=4) {
    unsigned word;
    memcpy(&word,storage+i,sizeof word);
    if(word==0xa5a5a5a5u) return -4;
  }
  memcpy(&out,storage,sizeof out);
  return 1;
}
static int sample(Record &out,Extra &extra) {
  int rc=snapshot(out);
  if(rc!=1) return rc;
  if(first) { first=false; units(); motion(); }
  extra=defaults;
  if((unsigned)out.light0!=0xa5a5a5a5u) extra.put(LIGHT0,out.light0);
  if(out.light4!=0xa5) extra.put(LIGHT4,out.light4);
  for(int i=0;i<4;i++) if(out.tyre[i]!=0xa5) extra.put(TYRE1+i,out.tyre[i]);
  extra.extensionStatus=-1;
  if(readExtension) {
    alignas(8) unsigned char storage[512];
    extra.extensionStatus=-4;
    if(bounded(readExtension,storage,sizeof(Extension))) {
      // Ignore the spare byte. A canary in a field is ambiguous, so omit that field.
      int filled=0;
      for(int i=0;i<13;++i) if(storage[i]!=0xa5) { extra.put(DOOR1+i,storage[i]); ++filled; }
      extra.extensionStatus=filled==13?1:filled?2:-4;
    }
  }
  unsigned g=__atomic_load_n(&generation,__ATOMIC_ACQUIRE);
  if(extra.motionStatus==0 && g!=seen) {
    unsigned v=__atomic_load_n(&packed,__ATOMIC_ACQUIRE);
    extra.put(SPEED,v>>16); extra.put(HEADING,v&65535);
    extra.motionStatus=1; seen=g;
  }
  derive(out,extra);
  return 1;
}
}

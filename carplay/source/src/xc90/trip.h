#pragma once
// Read-only IHU 3.2 app interface. Record layout adapted from
// Enzo-Amorim/sensus-apps, dash/host/car.c (MIT, see LICENSE-xc90.txt).
#include "readings.h"
namespace trip {
typedef void *(*Instance)();
typedef void (*Init)(void *);
typedef void *(*Info)(void *,void *);
static Info readInfo;
static void *object;
static int status;
static HANDLE lib;

template<typename T> static T load(const wchar_t *name) {
  return (T)GetProcAddressW(lib,name);
}
static int setup() {
  if(status) return status;
  if(!lib) lib=LoadLibraryW(L"QtVictoriaIF.dll");
  if(!lib) return -1;
  Instance instance=load<Instance>(L"?GetInstance@QVICIFCarSignal@@SAPAV1@XZ");
  Init init=load<Init>(L"?Initialize@QVICIFCarSignal@@QAAXXZ");
  readInfo=load<Info>(L"?GetInfo@QVICIFCarSignal@@QBA?AUQVICIF_CarSignal_Info@@XZ");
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
}

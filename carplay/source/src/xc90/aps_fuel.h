#pragma once
#include "readings.h"

// IHU 3.2 APS_UserDataSetting exports, independently of QtVictoriaIF.
// See the XC90 Dashboard docs/sensus.md for ABI evidence and the limits of these numbers.
namespace aps {
struct Api {
  void *(*construct)(void *);
  void (*destroy)(void *);
  int (*current)(void *);
  int (*average)(void *);
  unsigned char (*unit)(void *);
};
static Api api;
static int ready;
static int open() {
  HANDLE lib=LoadLibraryW(L"AppSettingLib.dll");
  if(!lib) return -1;
  api.construct=(decltype(api.construct))GetProcAddressW(lib,L"??0APS_UserDataSetting@@QAA@XZ");
  api.destroy=(decltype(api.destroy))GetProcAddressW(lib,L"??1APS_UserDataSetting@@UAA@XZ");
  api.current=(decltype(api.current))GetProcAddressW(lib,L"?GetCurrentFuelConsumption@APS_UserDataSetting@@QAAHXZ");
  api.average=(decltype(api.average))GetProcAddressW(lib,L"?GetAvgFuelConsumption@APS_UserDataSetting@@QAAHXZ");
  api.unit=(decltype(api.unit))GetProcAddressW(lib,L"?GetFuelConsumptionUnit@APS_UserDataSetting@@QAAEXZ");
  if(!api.construct || !api.destroy || (!api.current && !api.average)) return -2;
  return 1;
}

// The opaque object uses the aligned space reserved by sensus-slint for this class.
// Read on the GUI thread. Never substitute one source's units for another's.
static trip::Fuel poll() {
  trip::Fuel f={};
  if(ready!=1) { f.status=ready; return f; }
  alignas(8) static unsigned char storage[2048];
  memset(storage,0,sizeof storage);
  if(api.construct(storage)!=storage) { f.status=ready=-3; return f; }
  if(api.current) { f.current=api.current(storage); f.present|=trip::CURRENT; }
  if(api.average) { f.average=api.average(storage); f.present|=trip::AVERAGE; }
  if(api.unit) { f.unit=api.unit(storage); f.present|=trip::UNIT; }
  api.destroy(storage);
  f.status=1;
  return f;
}

// Keep one empty sentinel in this app's data folder over the first call only.
// On abnormal termination, skip this source on the next launch of this build.
static trip::Fuel read(const wchar_t *base) {
  if(ready) return poll();
  wchar_t file[320];
  wsprintfW(file,L"%sdata\\aps-" XC90_VERSION_W L".pending",base);
  if(GetFileAttributesW(file)!=INVALID_FILE_ATTRIBUTES) {
    ready=-4;
    return poll();
  }
  HANDLE mark=CreateFileW(file,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
  if(mark==INVALID_HANDLE_VALUE) { ready=-5; return poll(); }
  CloseHandle(mark);
  ready=open();
  trip::Fuel sample=poll();
  DeleteFileW(file);
  return sample;
}
}

#pragma once
// Read-only app interface. Record layout and calling convention based on
// Enzo-Amorim/sensus-apps, dash/host/car.c (MIT, see NOTICE.txt).
// No callbacks, GPS or vehicle network connection.
namespace trip {
struct Record {
  int unused[3];
  int fuelUnit, speedUnit, distanceUnit;
  int averageFuel, averageSpeed, currentFuel, range;
};
static_assert(sizeof(Record) == 40, "IHU 3.2 car signal record");
typedef void *(*Instance)();
typedef void (*Init)(void *);
typedef void *(*Info)(void *,void *);
static Info readInfo;
static void *object;
static int status;

static int sample(Record &out)
{
  if (!status) {
    HANDLE lib = LoadLibraryW(L"QtVictoriaIF.dll");
    if (!lib) return status = -1;
    Instance instance = (Instance)GetProcAddressW(lib,L"?GetInstance@QVICIFCarSignal@@SAPAV1@XZ");
    Init init = (Init)GetProcAddressW(lib,L"?Initialize@QVICIFCarSignal@@QAAXXZ");
    readInfo = (Info)GetProcAddressW(lib,L"?GetInfo@QVICIFCarSignal@@QBA?AUQVICIF_CarSignal_Info@@XZ");
    if (!instance || !init || !readInfo) return status = -2;
    object = instance();
    if (!object) return -3;
    init(object);
    status = 1;
  }
  if (status < 0) return status;
  // Accept only a complete record of the expected shape. Never use leftover bytes.
  alignas(8) unsigned char storage[512];
  memset(storage,0xa5,sizeof storage);
  readInfo(object, storage);
  for (unsigned i=sizeof out; i<sizeof storage; ++i)
    if (storage[i]!=0xa5) return -4;
  for (unsigned i=12; i<sizeof out; i+=4) {
    unsigned word;
    memcpy(&word,storage+i,sizeof word);
    if (word==0xa5a5a5a5u) return -4;
  }
  memcpy(&out,storage,sizeof out);
  return 1;
}
}

#pragma once
#include "version.h"
// Only the latest test, in RAM. No automatic writes, trip IDs or wall-clock times.
namespace testlog {
struct Sample {
  DWORD ms;
  int status;
  trip::Record trip;
  trip::Extra extra;
};
static Sample rows[12];
static unsigned count;
static DWORD start;
static int library;

// A file check only. This does not load the driver or subscribe to any events.
static int begin() {
  count = 0;
  DWORD attr = GetFileAttributesW(L"\\Windows\\NDeviceLib.dll");
  library = (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) ? 1 : -1;
  start = GetTickCount();
  return library;
}

static void record(int status, const trip::Record &r, const trip::Extra &extra) {
  if (count >= 12) return;
  Sample &s = rows[count++];
  s.ms = GetTickCount() - start;
  s.status = status;
  s.trip = r; s.extra=extra;
}
}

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

static unsigned formatCsv(char (&buf)[8192]) {
  const char header[] = "version,sample,elapsed_ms,status,current_fuel_raw,avg_fuel_raw,avg_speed_raw,range_raw,fuel_unit,speed_unit,range_unit,ndevicelib_file,af85_status,af86_status,extension_status,motion_status,light0_raw,light4_raw,tyre1_raw,tyre2_raw,tyre3_raw,tyre4_raw,door1_raw,door2_raw,door3_raw,door4_raw,tailgate_raw,window1_raw,window2_raw,window3_raw,window4_raw,roof_raw,climate1_raw,climate2_raw,air_raw,temp_unit,clock_format,locale_speed_unit,speed_raw,heading_raw,speed_kmh_est,test_avg_kmh_x10_est,test_peak_kmh_est,test_speed_samples,current_fuel_state,avg_fuel_state\r\n";
  unsigned used=sizeof header-1;
  memcpy(buf,header,used);
  for (unsigned i=0; i<count; ++i) {
    wchar_t line[512];
    const Sample &s = rows[i];
    int n = wsprintfW(line,XC90_VERSION_W L",%u,%u,%d,",i+1,s.ms,s.status);
    if (s.status == 1) {
      const trip::Record &r = s.trip;
      n += wsprintfW(line+n,L"%d,%d,%d,%d,%d,%d,%d,",r.currentFuel,r.averageFuel,r.averageSpeed,
                    r.range,r.fuelUnit,r.speedUnit,r.distanceUnit);
    } else n += wsprintfW(line+n,L",,,,,,,");
    n += wsprintfW(line+n,L"%s,no_reader,no_reader",library==1 ? L"visible" : L"not_visible");
    if (s.status==1) n+=wsprintfW(line+n,L",%d,%d",s.extra.extensionStatus,s.extra.motionStatus);
    else { line[n++]=','; line[n++]=','; }
    for (int j=0;j<trip::FIELDS;++j) {
      line[n++]=',';
      if(s.status==1 && s.extra.has(j)) n+=wsprintfW(line+n,L"%d",s.extra.values[j]);
    }
    line[n++]='\r'; line[n++]='\n';
    if (n<=0 || used+n>=sizeof buf) return 0;
    for (int j=0; j<n; ++j) buf[used++]=(char)line[j];
  }
  buf[used]=0;
  return used;
}
static bool writeCsv(HANDLE file) {
  char buf[8192];
  unsigned n=formatCsv(buf);
  DWORD put;
  return n && WriteFile(file,buf,n,&put,0) && put==n && FlushFileBuffers(file);
}

// Allow exactly one mounted UH<number> volume. CREATE_NEW never replaces a file.
static int save() {
  if (!count) return -4;
  WIN32_FIND_DATAW fd;
  wchar_t mount[12] = {};
  HANDLE h = FindFirstFileW(L"\\UH*", &fd);
  if (h == INVALID_HANDLE_VALUE) return -1;
  do {
    const wchar_t *s = fd.cFileName;
    if (s[0]!='U' || s[1]!='H') continue;
    int j=2;
    while (j<10 && s[j]>='0' && s[j]<='9') ++j;
    if (j==2 || s[j]) continue;
    wchar_t path[12];
    wsprintfW(path,L"\\%s",s);
    DWORD attr = GetFileAttributesW(path);
    if (attr==INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY)) continue;
    if (*mount) { FindClose(h); return -2; }
    wsprintfW(mount,L"%s",path);
  } while (FindNextFileW(h,&fd));
  FindClose(h);
  if (!*mount) return -1;
  for (int i=1; i<=99; ++i) {
    wchar_t path[64];
    wsprintfW(path,L"%s\\XC90-test-%d.csv",mount,i);
    HANDLE out = CreateFileW(path,GENERIC_WRITE,0,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);
    if (out == INVALID_HANDLE_VALUE) {
      DWORD err = GetLastError();
      if (err==80 || err==183) continue;
      return -3;
    }
    bool ok = writeCsv(out);
    if (!CloseHandle(out)) ok = false;
    if (ok) return i;
    DeleteFileW(path);
    return -3;
  }
  return -5;
}
}

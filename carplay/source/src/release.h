#pragma once
// The car's Bluetooth lets go of the phone while CarPlay is on, or the car treats a call as its own and keeps the voices'
// output and the microphone. The iPhone asks for it in each session ("disableBluetooth"). The radio's own CarPlay does it with
// two events for the HMI, which passes them on to the telephone's part: requestBTDeactive, and requestBTActive when the phone
// has gone. The same is done here. The HMI says so when it is done (wheel.h), about a second later; a call waits for that (voice.h). A mark in a file remembers it: should this program end badly, its next start gives it back.
namespace release {
static volatile unsigned asked;                           // the phone wants it (session.h)
static bool gone;                                         // the radio was told to let go
static wchar_t mark[320];
static bool marked() {
    HANDLE h=CreateFileW(mark,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
    if(h==INVALID_HANDLE_VALUE) return false;
    CloseHandle(h);
    return true;
}
static void begin(const wchar_t *folder) {
    unsigned n=0;
    while(folder[n] && n<290) { mark[n]=folder[n]; ++n; }
    const wchar_t *name=L"bluetooth-off";
    for(unsigned i=0;;i++) { mark[n+i]=name[i]; if(!name[i]) break; }
    gone=marked();
    if(gone) ihu_log(L"[release] the car's Bluetooth was not given back the last time");
}
static void back() {
    if(!gone || !tiles::ready()) return;
    if(!tiles::post(L"requestBTActive",0,tiles::Nothing)) return;
    gone=false; asked=0; shared::area->letting=0;
    DeleteFileW(mark);
}
// here: a session is on
static void step(bool here) {
    if(!here || !asked || gone || !tiles::ready()) return;
    // First the mark: without it nothing would give it back after a crash.
    HANDLE h=CreateFileW(mark,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
    if(h==INVALID_HANDLE_VALUE) { ihu_log(L"[release] no mark, error %u: the car's Bluetooth stays",GetLastError()); asked=0; return; }
    CloseHandle(h);
    if(tiles::post(L"requestBTDeactive",0,tiles::Nothing)) { gone=true; shared::area->letting=GetTickCount()|1; } else { DeleteFileW(mark); asked=0; }
}
}

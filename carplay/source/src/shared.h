#pragma once
// What the receiver and the app share: the pictures for the middle screen, the finger,
// and how far the receiver is. Both open it by name; it lives while one of them does.
#include "status.h"
#include "queue.h"
#include "xc90/preview.h"
namespace shared {
// Sound on its way: one side puts, the other takes. turn goes up with every new stream.
struct Sound { enum : unsigned { Size=1u<<16 }; unsigned turn,on,kind,call,rate,channels,in,out; short data[Size]; };    // kind: 1 music, 2 speech, 3 other
struct Area {
    enum : unsigned { MicSize=1u<<14 };
    unsigned queue[6]; unsigned char ring[projection::Queue::Capacity];      // as queue.h reads it
    unsigned stop,wantMain,fingers,finger[64];           // fingers: how many were put; x | y<<10 | down<<20
    unsigned keys,key[8];                                // the car's buttons for the phone, put like the fingers: 3 play or pause, 4 next, 5 previous
    unsigned guidance,guideAt; // advisory only. No road names or destination.
    unsigned hudPermit,hudState,hudBeat;
    check::Status status;
    Sound sound[2];                                      // the main one, and directions
    unsigned soundReady,soundError,source,taken,returned,gaps,cuts;      // source: what the car plays, as its own CarPlay is told (quiet.h). taken: how often another source took the car's sound away; returned: how often it came back on its own
    unsigned routed,asked;                               // route.h: the radio can be asked for CarPlay as its source; when it was, 0 never
    unsigned window;                                     // the last sign of the app's window: the radio may close it (reopen.h)
    unsigned seen;                                       // it is on the screen
    unsigned wantFull;                                   // goes up when the window shall come on the whole screen (reopen.h)
    unsigned letting;                                    // since when the car's Bluetooth is letting go of the phone, 0: it has, or nobody asked (release.h, wheel.h)
    unsigned serving;                                    // the last sign of the receiver that the radio has started (boot.h)
    unsigned opened,reloaded,regain;                     // when the window was opened anew after a choice, when the radio was told to read its tiles anew (reopen.h), 0 never; how often the source is to be asked back (voice.h)
    unsigned moved;                                      // when the window last came to a place on the screen (main.cpp)
    unsigned calls;                                      // that went to another output (voice.h)
    struct { unsigned stop,step,error,beat,done,hotspot,devices,knocks,tries,way,far; } blue; // CarPlay without a cable (bluetooth.h, hotspot.h)
    // on: the app wants it without a cable. The rest is what the phone is told of the receiver; known: it is there
    struct { unsigned on,known,port; char id[40],mac[18]; unsigned char number[6]; } air;
    unsigned micMode;                                     // the microphone is set up for a call (voice.h); to be undone
    unsigned micRate,micIn,micOut; short mic[MicSize];
    unsigned routeRetry; // request discovery only, never permission to project
    unsigned playerRequests; // UI-only. The audio thread interprets changes to keys as a request for sound.
    xc90::Preview preview;   // micRate: 0, the phone does not listen
};
static Area *area;
#ifndef TEST
static bool open() {
    if(area) return true;
    HANDLE lib=LoadLibraryW(L"coredll.dll");
    auto create=lib ? (HANDLE(*)(HANDLE,void*,DWORD,DWORD,DWORD,const wchar_t*))GetProcAddressW(lib,L"CreateFileMappingW") : 0;
    auto map=lib ? (void*(*)(HANDLE,DWORD,DWORD,DWORD,DWORD))GetProcAddressW(lib,L"MapViewOfFile") : 0;
    if(!create || !map) return false;
    HANDLE h=create(INVALID_HANDLE_VALUE,0,4,0,sizeof(Area),L"XC90CarPlayArea65");
    if(h && h!=INVALID_HANDLE_VALUE) area=(Area*)map(h,6,0,0,sizeof(Area));
    if(!area) ihu_log(L"[shared] no memory, error %u",GetLastError());
    return area!=0;
}
#else
static bool open();
#endif
// ---- the receiver's side of the queue
static void clear() {
    area->preview.stop();
    __atomic_store_n(&area->routeRetry,0u,__ATOMIC_RELEASE);
    __atomic_store_n(&area->hudPermit,0u,__ATOMIC_RELEASE);
    __atomic_store_n(&area->hudState,0u,__ATOMIC_RELEASE);
    __atomic_store_n(&area->hudBeat,0u,__ATOMIC_RELEASE);
    __atomic_store_n(&area->guidance,0u,__ATOMIC_RELEASE);
    __atomic_store_n(&area->queue[0],0u,__ATOMIC_RELEASE);
    unsigned *r=(unsigned*)area->ring;
    for(unsigned i=0;i<sizeof area->ring/4;i++) r[i]=0;    // an old picture would be found again
    for(unsigned i=1;i<6;i++) area->queue[i]=0;
    __atomic_store_n(&area->queue[0],(unsigned)projection::Queue::Magic,__ATOMIC_RELEASE);
}
// data: aligned to four bytes, the parts with their lengths in front
static bool put(const void *data,unsigned n) {
    using Word=unsigned __attribute__((may_alias));
    const unsigned most=projection::Queue::Capacity,words=(n+3)/4;
    if(n<5 || n>most/4) return false;
    unsigned at=area->queue[1]%most;
    auto word=[&](unsigned v) { *(Word*)(area->ring+at)=v; at+=4; if(at==most) at=0; };
    word(8); word(0); word(0); word(n);
    const Word *from=(const Word*)data;
    for(unsigned i=0;i<words;i++) word(from[i]);
    __atomic_store_n(&area->queue[1],at,__ATOMIC_RELEASE);
    return true;
}
// ---- the app's side of the finger
static inline void requestPlayer() {
    const unsigned n=__atomic_load_n(&area->playerRequests,__ATOMIC_RELAXED);
    __atomic_store_n(&area->playerRequests,n+1,__ATOMIC_RELEASE);
}
static void press(unsigned v) {
    const unsigned n=area->keys;
    area->key[n%8]=v;
    __atomic_store_n(&area->keys,n+1,__ATOMIC_RELEASE);
}
static void touch(unsigned v) {
    const unsigned n=area->fingers;
    area->finger[n%64]=v;
    __atomic_store_n(&area->fingers,n+1,__ATOMIC_RELEASE);
}
}

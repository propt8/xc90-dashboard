#pragma once
#include "tiles.h"
#include "release.h"
#include "home.h"
// The radio's own CarPlay tells the radio's HMI when it runs and when the phone has gone: only then is "Apple CarPlay"
// to be found among the sources. We tell the same while a phone is with us, through the radio's own library, and take
// it back at the end. The way was found by looking at how that program behaves; the code is our own.
namespace present {
enum : unsigned { App=12 };                               // CarPlay's number among the radio's programs
static void *(*instance)(),*(*make)(void*),*(*text)(void*,const wchar_t*); static int (*notify)(unsigned,const void*,int);
alignas(8) static unsigned face[512],name[16];            // objects of the radio's, with more room than they take
static volatile unsigned wanted,over,source,music;          // source: the car's is CarPlay; music: the phone plays (for tiles.h)
static unsigned on;                                       // what the radio was told last
static unsigned (*fourthTile)(bool seen);                 // fourth.h
static void (*list)(bool here,unsigned window,bool seen); // choice.h
// Told to read all its tiles, the HMI puts the one for media to "Loading" and starts nothing that would end it (logi40). Told to look at that
// tile alone, it also loads what belongs into it. The radio may take the sound for a moment then: voice.h asks it back, as after the tiles.
static const unsigned *mediaTile;                         // the app of that tile (fourth.h)
enum : unsigned { Mend=1500, Retell=1000 };               // ms: after all the tiles; until it hears again what plays
static unsigned mendAt,retellAt;
// The tile of an app like ours says "Loading" until the HMI hears that the app was opened: its number, 1 for good, and how it is shown. It says
// that to itself when it has opened one. Ours may run already, off the screen; then nobody says it (logi40), and we do. Two times, as it is not
// known when the tile listens; the HMI then only notes the app's name again.
static const unsigned *ourNumber;                         // fourth.h
static unsigned nameAt,named;
static void introduce() {
    const unsigned t=GetTickCount(),window=shared::area->window;
    if(!nameAt || (int)(t-nameAt)<0) return;
    nameAt=++named<2 ? (t+Mend)|1 : 0;
    if(!reopen::sleeps || !ourNumber || !*ourNumber || !window || (int)(t-window)>=1000) return;
    wchar_t s[24];
    wsprintfW(s,L"%u,1,1",*ourNumber);
    tiles::post(L"NotifyLaunchQtApp",*ourNumber,tiles::Text,s,L"FavouriteKey");
}
static void mend() {
    const unsigned t=GetTickCount();
    if(mendAt && (int)(t-mendAt)>=0) {
        mendAt=0;
        if(mediaTile && *mediaTile==0x64) return;         // an app like ours: this would do nothing
        tiles::post(L"NotifyUpdateHomeScreenWidgetOne",1,tiles::Number,0,L"FavouriteKey");
        shared::area->reloaded=t|1; retellAt=(t+Retell)|1;
    }
    if(retellAt && (int)(t-retellAt)>=0) { retellAt=0; tiles::media=tiles::Unknown; }
}
static bool library() {
    HANDLE i=LoadLibraryW(L"IPILib.dll"),s=LoadLibraryW(L"NStandardLib.dll");
    const struct { HANDLE from; void *to; const wchar_t *name; } all[]={
        {i,&instance,L"?GetInstance@IPI_ExternalInterface@@KAPAV1@XZ"},{i,&make,L"??_FIPI_ExternalInterface@@QAAXXZ"},{s,&text,L"??0NString@@QAA@PB_W@Z"},
        {i,&notify,L"?NotifyApplicationStateEvent@IPI_HMIManager@@SA?AW4IPI_RESULT@@W4IPI_HMI_APL_ID@@ABVNString@@H@Z"}};
    for(auto &a:all) { void *p=a.from ? (void*)GetProcAddressW(a.from,a.name) : 0; if(!p) { ihu_log(L"[present] the radio has no %s",a.name); return false; } memcpy(a.to,&p,sizeof p); }
    if(!instance()) make(face);
    if(!instance()) { ihu_log(L"[present] there is no way to tell"); return false; }
    text(name,L"CarPlay");
    return true;
}
static void tell(unsigned now) {
    const unsigned t=GetTickCount();
    const int e=notify(App,name,(int)now);
    ihu_log(L"[present] the radio is told that CarPlay %s: %d (0 is good), %u ms",now ? L"runs" : L"has ended",e,GetTickCount()-t);
    on=now;                                               // also after an error: once is enough
}
// On a thread of its own: nobody knows how long the radio takes.
static DWORD run(void*) {
    unsigned gone=0;
    bool ready=false;
    release::back();                                      // only if it was not given back the last time
    while(!over) {
        Sleep(100);
        if(wanted) {
            gone=0;
            if(!on) mendAt=retellAt=nameAt=0;
            if(!ready && !(ready=library())) return 1;
            if(!on) tell(1);
            if(list) list(true,shared::area->window,shared::area->seen!=0);
            if(reopen::step(shared::area->window,shared::area->seen!=0)) tiles::media=tiles::Unknown;      // the HMI was busy with its tiles
            shared::area->wantFull=reopen::full;
            const unsigned tile=fourthTile ? fourthTile(shared::area->seen!=0) : 0;
            if(tile==2) { tiles::post(L"NotifyUpdateHomeScreenWidgetAll",0,tiles::Nothing,0,L"FavouriteKey"); shared::area->reloaded=GetTickCount()|1; mendAt=nameAt=(GetTickCount()+Mend)|1; named=0; }
            else if(tile) tiles::post(L"NotifyUpdateHomeScreenWidgetOne",3,tiles::Number,0,L"FavouriteKey");
            mend();
            introduce();
            tiles::step(true,source!=0,music!=0);
            release::step(true);
            home::step(shared::area->seen!=0);
        } else if(on) {
            // A short break in the connection is not news.
            if(!gone) gone=GetTickCount()|1;
            else if(GetTickCount()-gone>3000) { if(list) list(false,0,false); tiles::step(false,false,false); release::back(); tell(0); gone=0; reopen::arrived=0; }
        } else if(list) list(false,0,false);              // left so by a bad end: put right once
    }
    release::back();
    if(on) { if(list) list(false,0,false); tiles::step(false,false,false); tell(0); }
    return 0;
}
}

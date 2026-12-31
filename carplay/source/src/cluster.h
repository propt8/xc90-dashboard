#pragma once
// What the driver display shows of the phone's map, as chosen in the settings. The app writes it down, the receiver reads it each time
// a phone asks what we are: so it counts from the next connection on, also for a receiver that has been waiting since the car started.
// The phone draws all of it. The names in the address are those LIVI uses, and maneuverLayout from what luka-dev/mib2q-carplay-rgi and
// harman-f/mhi2_altscreen_carplay have found out. Apple Maps and Google Maps follow the zoom, Waze does not.
namespace cluster {
enum : unsigned { View=0, Side=1, Eta=2, Size=3, Zoom=4, Count=5, Middle=5 };        // Zoom: 0 to 10, Middle is the app's own
static const unsigned char Most[Count]={3,3,1,2,10},Usual[Count]={3,0,1,0,Middle};
static unsigned char now[Count]={3,0,1,0,Middle};
// Centre keeps the phone on one screen. The turn banner is opt-in in the strip.
static bool enabled() { return now[View]!=3; }
static const wchar_t *home;                               // our folder in the radio; none: the usual
static const wchar_t *file() { static wchar_t w[340]; wsprintfW(w,L"%sdata\\map-view",home); return w; }
static bool usual() { for(unsigned i=0;i<Count;i++) if(now[i]!=Usual[i]) return false; return true; }
static void read() {
    for(unsigned i=0;i<Count;i++) now[i]=Usual[i];
    if(!home) return;
    HANDLE h=CreateFileW(file(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
    if(h==INVALID_HANDLE_VALUE) return;
    unsigned char got[Count]; DWORD n=0;
    const bool ok=ReadFile(h,got,Count,&n,0) && n==Count;
    CloseHandle(h);
    for(unsigned i=0;ok && i<Count;i++) if(got[i]>='A' && got[i]-'A'<=(int)Most[i]) now[i]=(unsigned char)(got[i]-'A');
}
// The app's side. False: it could not be written down, so it stays as it was
static bool set(unsigned what,unsigned value) {
    if(!home || what>=Count || value>Most[what]) return false;
    read();
    unsigned char all[Count]; DWORD n=0;
    for(unsigned i=0;i<Count;i++) all[i]=(unsigned char)('A'+(i==what ? value : now[i]));
    HANDLE h=CreateFileW(file(),GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
    if(h==INVALID_HANDLE_VALUE) return false;
    const bool ok=WriteFile(h,all,Count,&n,0) && n==Count && FlushFileBuffers(h);
    CloseHandle(h);
    if(ok) now[what]=(unsigned char)value;
    return ok;
}
// The phone draws this many points, and we make the 640 x 480 of the display out of them (plane.h): more points, smaller directions and
// more of the map. The millimetres grow with them, or the phone would only draw everything finer.
static unsigned width() { static const unsigned short w[]={640,720,800}; return w[now[Size]]; }
static unsigned of(unsigned v) { return (v*width()+320)/640; }
static const char *url() {
    if(!enabled()) return "";
    static char all[160];
    static const char *const view[]={"","/map","/instructioncard"},*const side[]={"","&maneuverLayout=leftAligned","&maneuverLayout=rightAligned","&maneuverLayout=topAligned"};
    unsigned n=0;
    const char *const parts[]={"maps:/car/instrumentcluster",view[now[View]],"?showCompass=no&showETA=",now[Eta] ? "yes" : "no","&showSpeedLimit=user",now[View] ? "" : side[now[Side]]};
    for(const char *part:parts) while(*part) all[n++]=*part++;
    all[n]=0;
    return all;
}
// ---- the zoom: the phone only knows steps, says nothing of where it stands, and begins with its own each time. Steps that come too early
// or too fast are lost (CrEaK/mh2p-cluster).
enum : unsigned { First=6000, Pace=600 };
static unsigned begun,lastStep,steps;
static bool asked;
static void restart() { begun=steps=0; asked=false; }
// 0: nothing to do, 1: the address once more, 2 nearer, 3 further away. pictures: how many of the map have come
static unsigned due(unsigned pictures,unsigned t) {
    if(!enabled() || !pictures) return 0;
    if(!begun) begun=t|1;
    if(!asked) { asked=true; if(now[View] || now[Side] || !now[Eta] || now[Size] || now[Zoom]!=Middle) return 1; }      // seen elsewhere: some phones take the choice only from this, not from the first address
    const unsigned all=now[Zoom]>Middle ? now[Zoom]-Middle : Middle-now[Zoom];
    if(steps>=all || (int)(t-begun)<(int)First || (steps && (int)(t-lastStep)<(int)Pace)) return 0;
    lastStep=t; ++steps;
    return now[Zoom]>Middle ? 2 : 3;
}
}

#pragma once
// The button "Copy programs to USB": the radio's programs that speak with the car's connectivity module, with what they have
// loaded, for the driver's stick. Before 1.0.13 it was the two that draw the tiles and the list of sources. They are read as they stand in memory, the way
// quiet.h reads DiPO.exe: no library is loaded for that and nothing is written into them. First into the app's own folder,
// then to the stick, slowly and behind everything else, because an earlier way (0.15.2) made the radio stand still. Each
// step is named in the report before it is taken. The libraries of DiPO.exe itself were fetched in this way with 0.15.3.
#include "programs.h"
namespace libraries {
enum { None, Working, Done, NoStick, Failed };
enum { Most=48u<<20, Room=120u<<20, Patience=600000 };     // bytes of one, bytes of all, ms for all
struct Part { wchar_t name[64]; DWORD base,bytes; HANDLE program; bool here; };
static unsigned state,finished;
static unsigned count,done,kept,copying;                  // for the window
static Part part[128];
static const wchar_t *base_;
static unsigned char piece[65536];
static const wchar_t *const target[]={L"Telematics.exe",L"WLAN.exe",L"Communication.exe",L"CommManager.exe"};
enum { Targets=sizeof target/sizeof *target };
static HANDLE program[Targets];
static BOOL (*readOf)(HANDLE,const void*,void*,DWORD,DWORD*);
static DWORD begun;
static bool late() { return GetTickCount()-begun>Patience; }
// Windows' own, and what DiPO.exe has loaded too and is known already
static bool plain(const wchar_t *name) {
    static const wchar_t *const all[]={L"coredll.dll",L"ole32.dll",L"oleaut32.dll",L"urlmon.dll",L"wininet.dll",L"shlwapi.dll",L"crypt32.dll",L"ws2.dll",L"wspm.dll",L"ssllsp.dll",L"rsaenh.dll",L"bcrypt.dll",
        L"msvcr90.dll",L"rpcrt4legacy.dll",L"lpcrt.dll",L"msasn1.dll",L"normalize.dll",L"locale.dll",L"sorting.dll",L"fpcrt.dll",L"iphlpapi.dll",L"toolhelp.dll",L"commctrl.dll",L"secur32.dll",L"mmtimer.dll",
        L"appsettinglib.dll",L"client_um.dll",L"cxport.dll",L"dnssd.dll",L"eblib.dll",L"fontengine.dll",L"fontlib.dll",L"graphicslib.dll",L"ipilib.dll",L"libegl.dll",L"libglesv2.dll",L"libimgegl.dll",L"ndevicelib.dll",
        L"neventbaselib.dll",L"nsi.dll",L"nstandardlib.dll",L"nstoragelib.dll",L"nsysteminfolib.dll",L"rncommlib.dll",L"rnloggeneratorlib.dll",L"rpcrt4.dll",L"uicommonlib.dll",L"usc.dll",L"waveapic.dll",L"winnsi.dll"};
    for(const wchar_t *n:all) if(programs::same(name,n)) return true;
    return false;
}
static void add(const wchar_t *name,DWORD base,DWORD bytes,HANDLE from) {
    if(count>=128 || !base || !bytes || bytes>Most) return;
    for(unsigned i=0;i<count;i++) if(programs::same(part[i].name,name)) return;
    Part &n=part[count++]; unsigned k=0;
    for(;k<63 && name[k];k++) n.name[k]=name[k];
    n.name[k]=0; n.base=base; n.bytes=bytes; n.program=from; n.here=false;
}
static bool page(HANDLE from,DWORD at) { DWORD got=0; return readOf(from,(const void*)(size_t)at,piece,4096,&got) && got==4096; }
// How long a program is: its header says so. Where that is not kept, up to a megabyte in which nothing can be read.
static DWORD extent(HANDLE from,DWORD base) {
    if(page(from,base) && piece[0]=='M' && piece[1]=='Z') {
        const DWORD at=programs::word(piece+60);
        if(at<4000) { const DWORD n=programs::word(piece+at+0x50); if(n>=4096 && n<=Most) return (n+4095)&~4095u; }
    }
    DWORD end=0;
    for(DWORD i=0;i<Most && i-end<(1u<<20) && !late();i+=4096) { if(page(from,base+i)) end=i+4096; if(!(i>>12&63)) Sleep(5); }
    return end;
}
static bool list() {
    static programs::Process p; static programs::Module m;
    HANDLE core=LoadLibraryW(L"coredll.dll"),lib=LoadLibraryW(L"toolhelp.dll");
    HANDLE (*openOf)(DWORD,BOOL,DWORD); HANDLE (*snapshot)(DWORD,DWORD); BOOL (*shut)(HANDLE),(*first)(HANDLE,void*),(*next)(HANDLE,void*),(*firstPart)(HANDLE,void*),(*nextPart)(HANDLE,void*);
    const struct { void *to; HANDLE from; const wchar_t *name; } all[]={{&readOf,core,L"ReadProcessMemory"},{&openOf,core,L"OpenProcess"},{&snapshot,lib,L"CreateToolhelp32Snapshot"},{&shut,lib,L"CloseToolhelp32Snapshot"},
        {&first,lib,L"Process32First"},{&next,lib,L"Process32Next"},{&firstPart,lib,L"Module32First"},{&nextPart,lib,L"Module32Next"}};
    for(auto &a:all) { void *f=a.from ? (void*)GetProcAddressW(a.from,a.name) : 0; if(!f) { ihu_log(L"[libraries] missing %s",a.name); return false; } memcpy(a.to,&f,sizeof f); }
    DWORD id[Targets]={},base[Targets]={};
    HANDLE h=snapshot(0x40000002,0);
    if(!h || h==INVALID_HANDLE_VALUE) { ihu_log(L"[libraries] the programs are not told, error %u",GetLastError()); return false; }
    p.size=sizeof p;
    if(first(h,&p)) do { for(int k=0;k<Targets;k++) if(programs::same(p.exe,target[k])) { id[k]=p.id; base[k]=p.base; } p.size=sizeof p; } while(next(h,&p));
    shut(h);
    for(int k=0;k<Targets;k++) {
        if(!id[k]) { ihu_log(L"[libraries] %s does not run",target[k]); continue; }
        if(!(program[k]=openOf(0,0,id[k])) && !(program[k]=openOf(0x1f0fff,0,id[k]))) { ihu_log(L"[libraries] %s cannot be opened, error %u",target[k],GetLastError()); continue; }
        if(!base[k]) base[k]=0x10000;
        ihu_log(L"[libraries] how long is %s, at %x?",target[k],base[k]);
        const DWORD n=extent(program[k],base[k]);
        ihu_log(L"[libraries] %u bytes; asking for its parts",n);
        add(target[k],base[k],n,program[k]);
    }
    // The programs themselves come before what they have loaded
    for(int k=0;k<Targets;k++) {
        if(!program[k]) continue;
        h=snapshot(0x40000008,id[k]);
        if(!h || h==INVALID_HANDLE_VALUE) { ihu_log(L"[libraries] the parts of %s are not told, error %u",target[k],GetLastError()); continue; }
        m.size=sizeof m;
        if(firstPart(h,&m)) do {
            ihu_log(L"[libraries] part %s, %x, %u bytes",m.name,m.base,m.bytes);
            if(!plain(m.name)) add(m.name,m.base,m.bytes,program[k]);
            m.size=sizeof m;
        } while(nextPart(h,&m));
        shut(h);
    }
    return count!=0;
}
// As it stands in memory: what cannot be read, often its first page, becomes zeros. 1 written, 0 nothing to read, -1 no room
static int read(const Part &n,const wchar_t *to) {
    HANDLE out=CreateFileW(to,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
    if(out==INVALID_HANDLE_VALUE) { ihu_log(L"[libraries] no file, error %u",GetLastError()); return -1; }
    unsigned good=0,bad=0,code=0; DWORD put=0; bool room=true;
    for(unsigned i=0;i<n.bytes && room && !late();i+=sizeof piece) {
        const unsigned now=n.bytes-i<sizeof piece ? n.bytes-i : (unsigned)sizeof piece;
        for(unsigned k=0;k<now;k+=4096) {
            const unsigned size=now-k<4096 ? now-k : 4096; DWORD got=0;
            if(readOf(n.program,(const void*)(size_t)(n.base+i+k),piece+k,size,&got) && got==size) ++good;
            else { if(!bad++) code=GetLastError(); memset(piece+k,0,size); }
        }
        room=WriteFile(out,piece,now,&put,0) && put==now;
        Sleep(20);
    }
    CloseHandle(out);
    ihu_log(L"[libraries] %s: %u pages read, %u not (error %u)%s",n.name,good,bad,code,room ? L"" : L", no room");
    if(room && good && !late()) return 1;
    DeleteFileW(to);
    return room ? 0 : -1;
}
static bool copy(const wchar_t *from,const wchar_t *to) {
    HANDLE in=CreateFileW(from,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
    if(in==INVALID_HANDLE_VALUE) return false;
    HANDLE out=CreateFileW(to,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
    bool ok=out!=INVALID_HANDLE_VALUE; DWORD n=0,put=0;
    while(ok) { if(late() || !ReadFile(in,piece,sizeof piece,&n,0)) ok=false; else if(!n) break; else { ok=WriteFile(out,piece,n,&put,0) && put==n; Sleep(20); } }
    if(out!=INVALID_HANDLE_VALUE) { ok=FlushFileBuffers(out) && ok; CloseHandle(out); }
    CloseHandle(in);
    return ok;
}
static void run() {
    static wchar_t own[340],there[400];
    begun=GetTickCount();
    if(!list()) return;
    ihu_log(L"[libraries] %u to read",count);
    unsigned all=0;
    for(unsigned i=0;i<count && !late();i++) {
        Part &n=part[i]; done=i;
        wsprintfW(own,L"%sdata\\%s-pamiec.bin",base_,n.name); wsprintfW(there,L"%s\\%s-pamiec.bin",stick::folder,n.name);
        if(programs::size(there)==n.bytes) continue;      // from an earlier run
        if(programs::size(own)==n.bytes) { n.here=true; continue; }
        if((all+=n.bytes)>Room) { ihu_log(L"[libraries] enough for one time"); break; }
        ihu_log(L"[libraries] reading %s",n.name);
        const int r=read(n,own);
        n.here=r>0;
        if(r<0) break;
    }
    for(HANDLE &h:program) { if(h) CloseHandle(h); h=0; }
    ihu_log(L"[libraries] now to the stick");
    done=0; copying=1;
    for(unsigned i=0;i<count;i++) {
        Part &n=part[i]; done=i;
        wsprintfW(own,L"%sdata\\%s-pamiec.bin",base_,n.name); wsprintfW(there,L"%s\\%s-pamiec.bin",stick::folder,n.name);
        if(programs::size(there)==n.bytes) { ++kept; DeleteFileW(own); continue; }
        if(!n.here) continue;
        ihu_log(L"[libraries] copying %s",n.name);
        if(!copy(own,there)) { ihu_log(L"[libraries] the stick does not take it, error %u%s",GetLastError(),late() ? L", time is up" : L""); DeleteFileW(there); break; }
        DeleteFileW(own); ++kept;
    }
    done=count;
    ihu_log(L"[libraries] %u of %u on the stick after %u ms",kept,count,GetTickCount()-begun);
}
static DWORD __stdcall work(void*) {
    auto set=(BOOL(*)(HANDLE,int))GetProcAddressW(LoadLibraryW(L"coredll.dll"),L"CeSetThreadPriority");
    if(set) set((HANDLE)(size_t)0x41,253);                // 0x41: this thread; behind the ordinary ones (251)
    run();
    __atomic_store_n(&finished,1,__ATOMIC_RELEASE);
    return 0;
}
static void start(const wchar_t *base) {
    if(state==Working) return;
    const unsigned found=stick::run(base);
    if(!stick::folder[0]) { state=found==2 ? NoStick : Failed; return; }
    base_=base; finished=count=done=kept=copying=0;
    HANDLE h=CreateThread(0,0,work,0,0,0);
    if(h) { CloseHandle(h); state=Working; } else { ihu_log(L"[libraries] no thread, error %u",GetLastError()); state=Failed; }
}
// Called by the window's clock: when the copying has ended, the report is saved anew, it names what was copied.
static void look() {
    if(state!=Working || !__atomic_load_n(&finished,__ATOMIC_ACQUIRE)) return;
    state=kept ? Done : Failed;
    stick::run(base_);
}
}

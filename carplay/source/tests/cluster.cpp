// src/cluster.h: what is kept, what the phone is told, and when the steps of the zoom go out
#include <ihu/ihu.h>
#include "../src/cluster.h"
static std::map<std::wstring,std::string> disk; static std::wstring at; static bool full;
int wsprintfW(wchar_t *o,const wchar_t *f,...) { std::wstring s(f); for(size_t i;(i=s.find(L"%s"))!=s.npos;) s.replace(i,2,L"%ls"); va_list v; va_start(v,f); int n=vswprintf(o,300,s.c_str(),v); va_end(v); return n; }
HANDLE CreateFileW(const wchar_t *n,DWORD,DWORD,void*,DWORD how,DWORD,HANDLE) { if(how==CREATE_ALWAYS) { if(full) return INVALID_HANDLE_VALUE; disk[n]=""; } else if(!disk.count(n)) return INVALID_HANDLE_VALUE; at=n; return (HANDLE)8; }
BOOL ReadFile(HANDLE,void *p,DWORD n,DWORD *g,void*) { auto &d=disk[at]; *g=n<d.size()?n:(DWORD)d.size(); memcpy(p,d.data(),*g); return 1; } BOOL WriteFile(HANDLE,const void *p,DWORD n,DWORD *g,void*) { disk[at].append((const char*)p,n); *g=n; return 1; }
BOOL CloseHandle(HANDLE) { return 1; } BOOL FlushFileBuffers(HANDLE) { return 1; }
using namespace cluster;
static std::string sent(unsigned from,unsigned ms) { std::string s; for(unsigned i=0;i<ms;i+=20) if(const unsigned w=due(1,from+i)) s+=std::to_string(w)+"@"+std::to_string(i)+" "; return s; }
int main() {
    const std::string first="maps:/car/instrumentcluster?showCompass=no&showETA=yes&showSpeedLimit=user";
    assert(!set(Zoom,1)); home=L"\\a\\"; read();
    // Nothing chosen: all as before there was a choice
    assert(usual() && !enabled() && !*url() && sent(100,20000).empty());
    assert(set(View,0) && enabled() && url()==first && width()==640 && of(480)==480 && of(88)==88 && of(110)==110 && of(83)==83);
    restart(); assert(sent(100,20000)=="");
    assert(set(Side,3) && url()==first+"&maneuverLayout=topAligned" && set(Eta,0) && set(View,1) && std::string(url())=="maps:/car/instrumentcluster/map?showCompass=no&showETA=no&showSpeedLimit=user");
    assert(set(View,2) && std::string(url()).find("cluster/instructioncard?")!=std::string::npos);
    assert(!set(View,4) && !set(Zoom,11) && !set(Count,0) && now[View]==2);
    assert(set(Size,2) && width()==800 && of(480)==600 && of(110)==138 && of(83)==104 && of(88)+of(464)<=800 && of(42)+of(370)<=600 && set(Size,1) && width()==720 && of(480)==540);
    // Kept; what cannot be written is not taken; a spoilt file counts as none
    now[View]=0; read(); assert(now[View]==2 && now[Side]==3 && now[Size]==1 && !usual());
    full=true; assert(!set(View,0) && now[View]==2); full=false;
    for(const char *bad:{"","A","ZZZZZ","\1\2\3\4\5"}) { disk[L"\\a\\data\\map-view"]=bad; read(); assert(usual()); }
    // The zoom: nothing before the first picture, then slowly, again in the next session, also when the clock of the radio starts over
    assert(set(View,0) && set(Zoom,3)); restart(); assert(!due(0,5) && sent(100,20000)=="1@0 3@6020 3@6620 "); assert(sent(30000,5000)=="");
    assert(set(Zoom,7)); restart(); assert(sent(0xfffff000u,20000)=="1@0 2@6020 2@6620 ");
    puts("OK");
}

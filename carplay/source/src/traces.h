#pragma once
// What the radio's own network does in the wireless test, for the report: its routes, its counters and who is at our door.
// Only read. It tells whether a phone that gets through does so by a route of the radio's or by something outside it. The rules of the connectivity module itself cannot be read from here.
// Addresses are told as a kind and their last number only.
#include "places.h"
namespace traces {
using U=unsigned;
static struct { U (*routes)(void*,U*,int),(*ip)(void*),(*tcp)(void*); } api;
static void load() {
    static bool tried;
    if(tried) return;
    tried=true;
    HANDLE d=LoadLibraryW(L"iphlpapi.dll");
    if(!d) return;
    *(void**)&api.routes=(void*)GetProcAddressW(d,L"GetIpForwardTable"); *(void**)&api.ip=(void*)GetProcAddressW(d,L"GetIpStatistics"); *(void**)&api.tcp=(void*)GetProcAddressW(d,L"GetTcpStatistics");
}
static U turned(U v) { return v>>24|(v>>8&0xff00)|(v&0xff00)<<8|v<<24; }        // as the network has it
static const wchar_t *kind(U a) {
    return !a ? L"any" : a>>8==(192u<<16|168u<<8|55u) ? L"hotspot" : places::inner(a) ? L"inside the car" : a>>24==127 ? L"itself" : a>>28==14 || a==~0u ? L"to many" : places::guests(a) ? L"private" : L"another";
}
static U bits(U mask) { U n=0; for(;mask&0x80000000u;mask<<=1) n++; return n; }
static void tell(const wchar_t *when) {
    static U t[1+14*64],s[64];
    load();
    places::look();
    U size=sizeof t;
    const U e=api.routes ? api.routes(t,&size,1) : ~0u;
    if(e) ihu_log(L"[traces] %s: no routes, %u",when,e);
    else {
        U sum=0,shown=0;
        for(U i=0;i<t[0] && i<64;i++) {
            const U *r=t+1+14*i,to=turned(r[0]),by=turned(r[3]);              // network, mask, -, next, card, type, ..., [9] cost
            sum=sum*31+r[0]; sum=sum*31+r[1]; sum=sum*31+r[3]; sum=sum*31+r[4]; sum=sum*31+r[9];
            if(to>>24==127 || to>>28==14 || to==~0u) continue;               // the same in every radio
            ++shown;
            ihu_log(L"[traces] %s: route to %s .%u/%u by %s .%u, card %u, type %u, cost %u",when,kind(to),to&255,bits(turned(r[1])),kind(by),by&255,r[4],r[5],r[9]);
        }
        ihu_log(L"[traces] %s: %u routes, %u shown, mark %x",when,t[0],shown,sum);   // the same mark: nothing has changed
    }
    memset(s,0,sizeof s);
    if(api.ip && !api.ip(s)) ihu_log(L"[traces] %s: packets: forwards %u (1 yes, 2 no), came %u, for others %u, sent on %u, thrown away %u, taken %u, no route %u",when,s[0],s[2],s[4],s[5],s[7],s[8],s[12]);
    memset(s,0,sizeof s);
    if(api.tcp && !api.tcp(s)) ihu_log(L"[traces] %s: connections: from here %u, to here %u, failed %u, open %u",when,s[4],s[5],s[6],s[8]);
}
// Who is at our door: each address once. A guest's own one: it was let through. A box's: an address was put in its place (NAT).
static void visitors(U port) {
    static U seen[8],n; static U t[1+5*256];
    U size=sizeof t;
    if(!places::links || places::links(t,&size,0)) return;
    for(U i=0;i<t[0] && i<256;i++) {
        const U *r=t+1+5*i;
        if((((r[2]>>8&255)|(r[2]&255)<<8)!=port) || (r[0]!=4 && r[0]!=5)) continue;
        bool known=false;
        for(U k=0;k<n;k++) known|=seen[k]==r[3];
        if(known || n>=8) continue;
        seen[n++]=r[3];
        const U a=turned(r[3]);
        ihu_log(L"[traces] at our door: %s .%u, state %u (4 begun, 5 open)",kind(a),a&255,r[0]);
    }
}
}

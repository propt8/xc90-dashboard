#pragma once
#include "net/net.h"
namespace weather {
struct Place { int lon,lat; const char *code; };
static const Place places[]={
#include "places.inc"
};
// Thousandths of an arcsecond to 1/10000 degree. A longitude degree here
// spans about 57% of a latitude degree. Ignore fixes outside the service area.
static const Place *nearest(int lon,int lat) {
    int x=lon/360,y=lat/360;
    if(x<208000 || x>269000 || y<538000 || y>565000) return nullptr;
    int best=1800*1800; // ~20 km
    const Place *picked=nullptr;
    for(const Place &p:places) {
        int dx=(p.lon-x)*57/100,dy=p.lat-y;
        if(dx<-1800 || dx>1800 || dy<-1800 || dy>1800) continue;
        int distance=dx*dx+dy*dy;
        if(distance<best) { best=distance; picked=&p; }
    }
    return picked;
}
struct Location {
    bool asked=false,active=false;
    unsigned seen=0;
    int state=0;
    DWORD last=0,attempt=0;
    const Place *place=nullptr;
    void stop() {
        if(active) gps_stop();
        *this=Location{};
    }
    bool sample(int *lon=nullptr,int *lat=nullptr,bool lookupPlace=true) {
        if(!asked || (!active && GetTickCount()-attempt>=15000)) {
            asked=true; attempt=GetTickCount(); active=gps_start()!=0;
        }
        if(!active) { state=-1; return false; }
        int x=0,y=0;
        unsigned n=gps_read(&x,&y);
        if(n && n!=seen && (x || y)) {
            seen=n; last=GetTickCount(); place=lookupPlace ? nearest(x,y) : nullptr;
            state=place?1:2;
            if(lon) *lon=x;
            if(lat) *lat=y;
            return true;
        } else if(GetTickCount()-(seen?last:attempt)>60000) {
            // Recover from a subscription accepted before positioning was ready.
            stop();
        }
        return false;
    }
};
}

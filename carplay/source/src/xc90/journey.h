#pragma once
namespace xc90 {
// One CarPlay connection, independent of dashboard pages and upload batches.
// Only the latest accepted GPS fix and total length are kept, in memory.
struct Journey {
    bool active=false,located=false;
    unsigned session=0,start=0,poll=0,last=0;
    int x=0,y=0;
    float length=0;
    bool due(unsigned id,unsigned now) {
        if(!active || session!=id) {
            *this=Journey{};
            session=id; active=true; start=now;
        } else if(now-poll<1000) return false;
        poll=now;
        return true;
    }
    int seconds(unsigned now) const { return (now-start)/1000; }
    int metres(unsigned now) const {
        return located && now-last<10000 ? (int)(length+0.5f) : -1;
    }
    void fix(int lon,int lat,unsigned now) {
        if((!lon && !lat) || lon<-648000000 || lon>648000000 || lat<-324000000 || lat>324000000) return;
        const unsigned dt=now-last;
        if(located && dt<10000) {
            // Local tangent plane. Thousandths of an arcsecond, latitude in radians.
            const float a=lat*(3.14159265f/648000000.f),z=a*a;
            const float c=1-z*(0.5f-z*(1.f/24-z*(1.f/720-z/40320)));
            const float dx=(lon-x)*0.03092f*c,dy=(lat-y)*0.03092f;
            const float d2=dx*dx+dy*dy;
            if(d2<64) { last=now; return; } // retain the anchor for slow movement
            const float limit=10+dt*0.07f;
            if(d2>limit*limit) return;
            // Freestanding ARM build has no sqrtf. Start within sqrt(2)
            // of the result, then refine the segment length in metres.
            const float east=dx<0?-dx:dx,north=dy<0?-dy:dy;
            float metres=east>north?east:north;
            for(int i=0;i<3;++i) metres=(metres+d2/metres)*0.5f;
            length+=metres;
        }
        x=lon; y=lat; last=now; located=true;
    }
};
}

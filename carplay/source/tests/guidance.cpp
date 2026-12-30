#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include "../src/xc90/guidance.h"
using namespace guidance;
using Bytes=std::vector<Byte>;
static Bytes turn(Byte k,Byte i=1) { return {0,6,0,1,0,i,0,5,0,3,k}; }
static Bytes active(Byte i=1) {
    return {0,5,0,1,1,0,6,0,13,0,i,0,8,0,10,0,0,1,144};
}
static U clockMs=0xfffff000u;
static U GetTickCount(){ return clockMs; }
namespace pairing {
static U certificate(const Byte *&){ assert(false); return 0; }
static U sign(const Byte *,Byte *,U){ assert(false); return 0; }
}
#include "../src/xc90/route_link.h"
static std::vector<Bytes> attempts;
static bool sendPacket(const Byte *p,U n) { attempts.emplace_back(p,p+n); return true; }
static void checkRecovery() {
    Link link{};
    link.start(clockMs,sendPacket);
    assert(attempts.size()==1);
    for(U i=1;i<=12;++i) {
        clockMs+=1000;
        const U sample=link.sample(clockMs);
        assert((sample&15)==(i<12 ? Negotiating : Invalid));
        assert(attempts.size()==(i<6 ? i+1 : 6));
    }
    assert(link.retryable() && link.sample(clockMs)==(Invalid|(1u<<8)));
    Bytes marker=attempts.front();
    // H01 does not discard a valid late reply. No new detection is sent.
    link.receive(marker.data(),2);
    link.receive(marker.data()+2,marker.size()-2);
    assert(attempts.size()==7 && link.phase==Link::Sync && link.route.sample(clockMs)==Waiting);
    clockMs+=12000;
    assert(link.sample(clockMs)==(Invalid|(2u<<8)));
    link.receive(marker.data(),marker.size());
    assert(link.phase==Link::Failed);
    link.start(clockMs,sendPacket);
    link.receive(marker.data(),marker.size());
    assert(link.phase==Link::Sync);
    const auto syn=attempts.back();
    clockMs+=500; link.sample(clockMs);
    assert(attempts.size()==10 && attempts.back()==syn);
    link.receive(marker.data(),marker.size());
    assert(link.phase==Link::Sync);
    clockMs+=12000;
    assert(link.sample(clockMs)==(Invalid|(2u<<8)) && link.retryable());
    link.start(clockMs,sendPacket);
    marker[0]=0;
    link.receive(marker.data(),marker.size());
    assert(!link.retryable() && (link.sample(clockMs)&15)==Invalid);
    const auto count=attempts.size();
    clockMs+=30000;
    link.sample(clockMs);
    assert(attempts.size()==count);
    link.close();
    assert(!link.retryable() && link.sample(clockMs)==Unavailable);
}
int main() {
    checkRecovery();
    Route r;
    auto update=[&](Bytes data,U t=1){ r.update(0x5201,data.data(),data.size(),t); };
    auto maneuver=[&](Bytes data){ r.update(0x5202,data.data(),data.size(),1); };
    const U left=(400<<8)|(12<<4)|Live;
    assert(r.sample(0)==Waiting);
    for(auto x:std::vector<std::pair<int,int>>{{1,12},{2,4},{3,0},{47,10},{48,6},{49,14},{50,2}}) {
        r.reset(Waiting); maneuver(turn(x.first)); update(active());
        assert(r.sample(2)==U((400<<8)|(x.second<<4)|Live));
    }
    r.reset(Waiting); update(active()); assert(r.sample(2)==Incomplete);
    maneuver(turn(1)); assert(r.sample(2)==left);
    maneuver(turn(2,2)); assert(r.sample(2)==left);
    update({0,6,0,13,0,2}); assert(r.sample(2)==Incomplete);
    update({0,8,0,10,0,0,0,20}); assert(r.sample(2)==((20<<8)|(4<<4)|Live));
    maneuver(turn(1,2)); assert(r.sample(2)==Incomplete);
    update({0,5,0,1,0}); assert(r.sample(2)==NoRoute);
    update(active()); assert(r.sample(2)==Incomplete);
    maneuver(turn(4)); assert(r.sample(2)==Unsupported);
    update({0,5,0,20,0}); assert(r.sample(2)==Unsupported);
    update(active(),0xfffffff0u); maneuver(turn(1)); assert(r.sample(5)==left);
    assert(r.sample(MaxAge)==Expired);
    update(active()); assert(r.sample(2)==Incomplete);
    maneuver(turn(1)); update({0,4,0,13}); assert(r.sample(2)==NoRoute);
    for(Bytes bad:std::vector<Bytes>{{0},{0,0,0,1},{0,5,0,1},{0,5,0,13,0},{0,5,0,1,1,0,5,0,1,0},{0,6,0,0,0,2}}) {
        update(active()); maneuver(turn(1)); update(bad); assert(r.sample(2)==Invalid);
    }
    update(active()); maneuver(turn(1)); update({0,8,0,10,255,255,255,255}); assert(r.sample(2)==Incomplete);
    for(U i=0;i<256;i++) {
        r.reset(Waiting); update(active()); maneuver(turn(i));
        if(direction(i)==Unknown) assert(r.sample(2)==Unsupported);
    }
    puts("PASS: guidance, distance binding, glyphs, expiry, wrap, end, malformed, unsupported");
}

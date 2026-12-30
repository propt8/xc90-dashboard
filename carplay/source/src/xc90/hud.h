#pragma once
#include "guidance.h"
namespace windshield {
enum Output : unsigned { Off, Armed, Rendering, Sent, Cleared, Unavailable, ClearFailed, Stopped, TimedOut };
constexpr unsigned RenderMs=2800,RefreshMs=800,WindowMs=1500;
// Only restart a silent discovery once per CarPlay session. The receiver
// rechecks for a late reply before consuming the request. This grants no permit.
struct DiscoveryRetry {
    unsigned since=0;
    bool waiting=false,used=false;
    bool due(unsigned now,bool selected,unsigned reading) {
        if(used) return false;
        if(!selected || (reading&15)!=guidance::Invalid || (reading>>8)!=1 || ((reading>>6)&3)==2) {
            waiting=false;
            return false;
        }
        if(!waiting) { waiting=true; since=now; }
        if(now-since<5000) return false;
        used=true;
        return true;
    }
};
inline bool usable(unsigned reading) {
    unsigned dir=(reading>>4)&15;
    return (reading&15)==guidance::Live && !(dir&1) && dir!=8 && (reading>>8)<guidance::Unknown;
}
inline bool mayWait(unsigned reading) {
    return reading==guidance::Waiting || reading==guidance::Incomplete ||
           reading==guidance::Expired || reading==guidance::NoRoute;
}
inline bool fault(unsigned state) {
    return state==ClearFailed || state==Unavailable || state==Stopped;
}
// No timer starts until a supported, live turn arrives. Never replace a stop,
// re-arm a failed output or carry an arrow across a lost session.
template<class Area> inline void automatic(Area &a,bool selected,bool visible,unsigned now) {
    if(!visible) {
        unsigned active=1;
        __atomic_compare_exchange_n(&a.hudPermit,&active,0u,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
        return;
    }
    if(!selected || __atomic_load_n(&a.hudPermit,__ATOMIC_ACQUIRE)!=0 ||
       fault(__atomic_load_n(&a.hudState,__ATOMIC_ACQUIRE))) return;
    const unsigned reading=__atomic_load_n(&a.guidance,__ATOMIC_ACQUIRE);
    if(!usable(reading) || now-__atomic_load_n(&a.guideAt,__ATOMIC_ACQUIRE)>=guidance::MaxAge) return;
    unsigned idle=0;
    __atomic_compare_exchange_n(&a.hudPermit,&idle,1u,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
}
// A permit is only issued from the visible app. It expires on lost focus, lost
// updates, or teardown. IPC acknowledgement does not prove optical output.
template<class Client> struct Driver {
    Client client{};
    unsigned state=Off,direction=16,begin=0,last=0;
    bool pending=false;
    unsigned stop(unsigned reason) {
        if(pending) {
            for(unsigned i=0;i<3 && pending;i++) pending=!client.clear();
            if(pending) return state=ClearFailed;
            if(reason==Off) reason=Cleared;
        }
        client.close(); direction=16;
        return state=reason;
    }
    unsigned tick(unsigned now,bool permit,unsigned beat,unsigned sample,unsigned at) {
        if(state==ClearFailed) return state;
        // The user can confirm while parked, then start a route on the phone.
        // Never open the car endpoint in this waiting period.
        if(permit && now-beat<WindowMs && direction==16 && !pending && mayWait(sample)) {
            if(state!=Armed) begin=now;
            return state=now-begin<60000 ? Armed : TimedOut;
        }
        if(!permit || now-beat>=WindowMs || !usable(sample) || now-at>=guidance::MaxAge) {
            if(state==Armed) return state=Off;
            if(pending || direction!=16) return stop(Off);
            return state;
        }
        const unsigned dir=(sample>>4)&15;
        if(dir!=direction) {
            if(pending && stop(Off)==ClearFailed) return state;
            if(!client.open() || !client.prepare(dir)) return stop(Unavailable);
            begin=now; direction=dir;
            return state=Rendering;
        }
        if(now-begin<RenderMs || (pending && now-last<RefreshMs)) return state;
        pending=true; // even a lost acknowledgement may have shown an arrow
        if(!client.show(dir,sample>>8)) return stop(Unavailable);
        last=now;
        return state=Sent;
    }
};
}

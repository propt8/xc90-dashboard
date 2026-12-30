#pragma once
#include "readings.h"
#include "testlog.h"
#include "sync.h"

namespace xc90 {
// One batch per visible CarPlay session. Switching between the map and
// details does not reset collection or take ownership of the audio session.
struct Collector {
    trip::Change change{};
    bool active=false, pending=false;
    unsigned submitted=0, last=0;
    int range=-1, miles=0, current=-1, mean=-1, unit=-1;
    void begin() {
        *this=Collector{};
        active=true;
        testlog::begin();
    }
    void end() {
        active=false;
        hook::tripLog.hide();
    }
    bool due() const { return active && (!testlog::count || GetTickCount()-last>=1000); }
    void sample(int status,const trip::Record &r,const trip::Fuel &a) {
        last=GetTickCount();
        range=status==1 && r.range>=0 && r.range<10000 &&
              (r.distanceUnit==0 || r.distanceUnit==1) ? r.range : -1;
        miles=r.distanceUnit==1;
        current=a.has(trip::CURRENT) ? a.current : -1;
        mean=a.has(trip::AVERAGE) ? a.average : -1;
        unit=a.has(trip::UNIT) ? a.unit : -1;
        if(testlog::count<12) {
            testlog::record(status,r,a);
            if(testlog::count==1 || testlog::count==12) pending=true;
            change.before=a;
        } else change.observe(a,last-testlog::start);
    }
    void send() {
        if(!active || hook::busy()) return;
        if(pending) {
            pending=false;
            submitted=testlog::count;
            hook::upload();
        } else if(change.pending && !change.done && submitted==12 && hook::tripLog.state==hook::SENT) {
            hook::upload(&change);
            change.done=true;
            change.pending=false;
        }
    }
    unsigned reported() const { return hook::tripLog.state==hook::SENT ? submitted : 0; }
};
}

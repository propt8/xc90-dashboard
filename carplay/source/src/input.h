#pragma once
#include "queue.h"
// Turns the pictures in the queue into units for the decoder. Starts
// at a picture that can stand alone and gives it the stream's settings.
namespace projection {
class LiveInput {
public:
    enum : unsigned { Room=1024 };
    Queue queue;
    unsigned char *data=nullptr;       // the prepared unit, valid while prepared
    unsigned size=0;
    bool prepared=false;
    int w=0,h=0;
    unsigned total=0,old=0,keys=0,bytes=0;    // old: were in the ring already
    constexpr explicit LiveInput(unsigned char *memory) : work(memory) {}   // Room+Capacity bytes
    void attach(const void *memory) {
        queue.attach(memory);
        w=h=0; total=old=keys=bytes=0; config=0;
        prepared=false;
        restart();
    }
    // The next unit must be one that decoding can start from.
    void restart() { waiting=true; searched=false; pending=false; }
    bool searching() const { return waiting; }
    // Takes at most one picture. True when a unit is prepared.
    bool step(unsigned now) {
        if(prepared) return true;
        if(now-last>=2) { last=now; queue.poll(now); }
        if(!queue.valid()) return false;
        if(waiting && !searched) {
            searched=true;
            if(unsigned n=queue.rewind(config!=0)) replay=n;
        }
        unsigned n=0,before=queue.lost;
        if(queue.next(work+Room,n)!=Queue::Ready) {
            // A gap: start again from a key picture if there is one, otherwise go on.
            if(queue.lost!=before && !waiting && queue.rewind(config!=0)) replay=0;
            return false;
        }
        if(replay) { --replay; ++old; } else { ++total; bytes+=n; }
        Nals nals=inspect(work+Room,n);
        const bool picture=(nals.mask&(NalSlice|NalKey))!=0;
        if(nals.mask&NalKey) ++keys;
        if(nals.mask&NalSps) {
            Size s=pictureSize(work+Room,n);
            w=s.w; h=s.h;
            config=0;
            keep(n,nals.config);
            pending=!picture;
        } else if((nals.mask&NalPps) && !picture) { keep(n,nals.config); pending=true; }
        if(!picture) return false;
        const bool own=(nals.mask&NalSps)!=0;
        if(waiting && !own && !(config && (pending || (nals.mask&NalKey)))) return false;
        unsigned extra=!own && config && (waiting || pending) ? config : 0;
        data=work+Room-extra;
        for(unsigned i=0;i<extra;i++) data[i]=settings[i];
        size=n+extra;
        waiting=pending=false;
        return prepared=true;
    }
private:
    unsigned char *work;
    unsigned char settings[Room]={};
    unsigned config=0,replay=0,last=0;
    bool waiting=true,searched=false,pending=false;
    void keep(unsigned n,unsigned length) {
        if(length>n || length>Room-config) return;
        for(unsigned i=0;i<length;i++) settings[config+i]=work[Room+i];
        config+=length;
    }
};
}

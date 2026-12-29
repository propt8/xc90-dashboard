#pragma once
namespace xc90 {
// One non-blocking NV12 mailbox between our own two processes. The producer
// never waits for the dashboard. 0 empty, 1 writing, 2 ready, 3 reading.
struct Preview {
    enum : unsigned { Width=640,Height=480,Bytes=Width*Height*3/2 };
    unsigned state,stamp;
    alignas(8) unsigned char pixels[Bytes];
    bool take(unsigned from,unsigned to) {
        return __atomic_compare_exchange_n(&state,&from,to,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
    }
    void publish(const unsigned char *p,unsigned w,unsigned h,unsigned now) {
        if(w!=Width || h!=Height || (!take(0,1) && !take(2,1))) return;
        memcpy(pixels,p,Bytes);
        stamp=now;
        __atomic_store_n(&state,2u,__ATOMIC_RELEASE);
    }
    bool ready() const { return __atomic_load_n(&state,__ATOMIC_ACQUIRE)==2; }
    void done() { __atomic_store_n(&state,0u,__ATOMIC_RELEASE); }
};
}

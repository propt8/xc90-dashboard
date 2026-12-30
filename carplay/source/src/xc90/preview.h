#pragma once
namespace xc90 {
// Main GL thread -> driver display. One NV12 frame, never a playback queue.
// The last 132 rows of the portrait projection contain the app dock.
struct Preview {
    enum : unsigned { Width=748,Height=676,Bytes=Width*Height*3/2,MaxAge=1500 };
    unsigned state,stamp,epoch,ticket;
    alignas(8) unsigned char pixels[Bytes];
    unsigned generation() const { return __atomic_load_n(&epoch,__ATOMIC_ACQUIRE); }
    bool enabled() const { return generation()&1u; }
    void start() { __atomic_fetch_or(&epoch,1u,__ATOMIC_ACQ_REL); }
    void stop() {
        unsigned e=generation();
        if(e&1u) __atomic_compare_exchange_n(&epoch,&e,e+1,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
    }
    bool take(unsigned from,unsigned to) {
        return __atomic_compare_exchange_n(&state,&from,to,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
    }
    void publish(const unsigned char *p,unsigned w,unsigned h,unsigned now) {
        const unsigned e=generation();
        if(!(e&1u) || w!=Width || h!=808 || (!take(0,1) && !take(2,1))) return;
        // Transfer luma and chroma without scaling or copying the dock.
        memcpy(pixels,p,Width*Height);
        memcpy(pixels+Width*Height,p+w*h,Width*Height/2);
        stamp=now; ticket=e;
        __atomic_store_n(&state,2u,__ATOMIC_RELEASE);
    }
    bool valid(unsigned now) const { return (ticket&1u) && generation()==ticket && now-stamp<MaxAge; }
    // Fit the complete upper region between the gauges, preserving aspect ratio.
    // The destination is a persistent 640x480 NV12 surface with black borders.
    void fit(unsigned char *dst) const {
        enum : unsigned { Left=110, Top=34, Wide=420, High=380 };
        unsigned short x[Wide];
        for(unsigned i=0;i<Wide;++i) x[i]=(i*Width+Width/2)/Wide;
        for(unsigned y=0;y<High;++y) {
            unsigned row=(y*Height+Height/2)/High;
            const auto *src=pixels+row*Width;
            auto *out=dst+(Top+y)*640+Left;
            for(unsigned i=0;i<Wide;++i) out[i]=src[x[i]];
            if(y&1) continue;
            src=pixels+Width*Height+(row/2)*Width;
            out=dst+640*480+((Top+y)/2)*640+Left;
            for(unsigned i=0;i<Wide;i+=2) {
                unsigned pair=x[i]&~1u;
                out[i]=src[pair]; out[i+1]=src[pair+1];
            }
        }
    }
    bool ready() const { return __atomic_load_n(&state,__ATOMIC_ACQUIRE)==2; }
    void done() { __atomic_store_n(&state,0u,__ATOMIC_RELEASE); }
};
}

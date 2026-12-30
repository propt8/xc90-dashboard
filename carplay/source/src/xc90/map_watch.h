#pragma once
namespace xc90 {
// Decoder thread only. Refresh on decoded map video, never on audio, control
// or centre-screen traffic. Bound repeats even when the stream stays open.
struct MapWatch {
    enum : unsigned { Quiet=3000, Frozen=8000 };
    unsigned changed=0;
    bool seen=false;
    unsigned char reference[80*60];
    static bool live(unsigned now,unsigned stamp) { return now-stamp<Quiet; }
    unsigned frame(const unsigned char *p,unsigned w,unsigned h,unsigned now) {
        // Compare a small luma grid against the last meaningful change.
        // Ignore small decoder fluctuations and single-pixel noise.
        unsigned differences=0;
        for(unsigned j=0;j<60;++j) {
            const unsigned char *row=p+(j*h/60)*w;
            for(unsigned i=0;i<80;++i) {
                int delta=row[i*w/80]-reference[j*80+i];
                if(delta>12 || delta<-12) ++differences;
            }
        }
        if(!seen || differences>=8) {
            for(unsigned j=0;j<60;++j)
                for(unsigned i=0;i<80;++i) reference[j*80+i]=p[(j*h/60)*w+i*w/80];
            seen=true; changed=now;
        }
        // Both preview and driver display already expire stamps after Quiet.
        return now-changed<Frozen-Quiet ? now : changed+(Frozen-Quiet);
    }
};
}

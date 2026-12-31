#pragma once
#include "../shared.h"

namespace xc90 {
// The Qt callback owns input. Only the render thread also reads this flag.
struct Display {
    enum Mode : unsigned { Strip=1, Details=3 };
    unsigned layout=Strip;
    unsigned mode() const { return __atomic_load_n(&layout,__ATOMIC_ACQUIRE); }
    template<class Rect> static Rect viewport(Rect place,unsigned) {
        place.h-=48;
        return place;
    }
    bool showVideo() const { return mode()==Strip; }
    void close() {
        if(shared::area) shared::area->preview.stop();
        __atomic_store_n(&layout,Strip,__ATOMIC_RELEASE);
    }
    bool command(int what,bool playing) {
        if(what==11 || what==13) {
            __atomic_store_n(&layout,playing && what==11 ? Details : Strip,__ATOMIC_RELEASE);
            return true;
        }
        if(what==33 || what==34) {
            unsigned before=what==33 ? 1u : 2u;
            if(shared::area && playing)
                __atomic_compare_exchange_n(&shared::area->nativeMap,&before,3u-before,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
            return true;
        }
        if(what==25 || what==26) {
            if(shared::area) {
                if(what==25 && playing && showVideo() && !__atomic_load_n(&shared::area->nativeMap,__ATOMIC_ACQUIRE)) {
                    shared::area->preview.start();
                    shared::area->wantMain=1;
                } else shared::area->preview.stop();
            }
            return true;
        }
        if(what<0x1000000) return false;
        if(shared::area && playing && showVideo()) {
            // The phone does not identify its foreground app. Disarm before
            // forwarding any touch that might leave the selected navigation.
            shared::area->preview.stop();
            shared::touch((unsigned)what&0xffffff);
        }
        return true;
    }
};
static Display display;
}

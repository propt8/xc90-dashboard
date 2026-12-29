#pragma once
#include "../shared.h"

namespace xc90 {
// The Qt callback owns input. Only the render thread also reads this flag.
struct Display {
    enum Mode : unsigned { Dashboard=0, Strip, Wide, Details };
    unsigned layout=Dashboard,zoom=0;
    unsigned mode() const { return __atomic_load_n(&layout,__ATOMIC_ACQUIRE); }
    // Pixel edges are rounded exactly as in TripPanel.qml. GL starts at bottom left.
    template<class Rect> static Rect viewport(Rect place,unsigned mode) {
        const int h=place.h;
        if(mode==Dashboard) {
            place.h=(h*484+428)/856;
            place.y+=h-place.h;
        } else if(mode==Strip) place.h-=48;
        else if(mode==Wide) { place.h-=24; place.y+=24; }
        return place;
    }
    bool showVideo() const { return mode()!=Details; }
    void close() { __atomic_store_n(&zoom,0u,__ATOMIC_RELEASE); __atomic_store_n(&layout,0u,__ATOMIC_RELEASE); }
    bool command(int what,bool playing) {
        if(what>=11 && what<=14) {
            unsigned next=what==11?Details:what==13?Strip:what==14?Wide:Dashboard;
            __atomic_store_n(&layout,playing?next:0u,__ATOMIC_RELEASE);
            return true;
        }
        if(what==18 || what==19) {
            __atomic_store_n(&zoom,what==18 && playing?1u:0u,__ATOMIC_RELEASE);
            return true;
        }
        if(what==15 || what==16) {
            if(shared::area && playing && mode()==Dashboard) {
                if(what==15) shared::press(3);
                else shared::requestPlayer();
            }
            return true;
        }
        if(what<0x1000000) return false;
        if(shared::area && playing && (mode()==Wide || mode()==Strip)) shared::touch((unsigned)what&0xffffff);
        return true;
    }
};
static Display display;
}

#pragma once
#include "hud.h"
#include "hud_client.h"
namespace windshield {
static unsigned quitting;
static Driver<Channel> driver;
static DWORD run(void*) {
    auto &a=*shared::area;
    while(!__atomic_load_n(&quitting,__ATOMIC_ACQUIRE)) {
        const unsigned permit=__atomic_load_n(&a.hudPermit,__ATOMIC_ACQUIRE);
        const unsigned beat=__atomic_load_n(&a.hudBeat,__ATOMIC_ACQUIRE);
        const unsigned reading=__atomic_load_n(&a.guidance,__ATOMIC_ACQUIRE);
        const unsigned at=__atomic_load_n(&a.guideAt,__ATOMIC_ACQUIRE);
        unsigned previous=driver.state;
        if(permit==2) {
            driver.stop(Off);
        } else if(permit || driver.pending || driver.state==Armed || driver.direction!=16) {
            driver.tick(GetTickCount(),permit==1,beat,reading,at);
        }
        if(previous!=driver.state) {
            __atomic_store_n(&a.hudState,driver.state,__ATOMIC_RELEASE);
            ihu_log(L"[hud] output state %u",driver.state);
        }
        // Publish faults before releasing the permit. Preserve a new stop
        // request if the operator pressed Stop during a slow call.
        if(permit && driver.state!=Armed && driver.state!=Rendering && driver.state!=Sent) {
            unsigned expected=permit;
            __atomic_compare_exchange_n(&a.hudPermit,&expected,0u,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
        }
        Sleep(80);
    }
    __atomic_store_n(&a.hudState,driver.stop(Off),__ATOMIC_RELEASE);
    driver.client.close();
    return 0;
}
static HANDLE start() {
    __atomic_store_n(&quitting,0u,__ATOMIC_RELEASE);
    HANDLE h=CreateThread(0,0,run,0,0,0);
    if(!h) __atomic_store_n(&shared::area->hudState,(unsigned)Stopped,__ATOMIC_RELEASE);
    return h;
}
static void finish(HANDLE h) {
    if(!h) return;
    __atomic_store_n(&quitting,1u,__ATOMIC_RELEASE);
    if(WaitForSingleObject(h,6000)) ihu_log(L"[hud] stop unconfirmed");
    CloseHandle(h);
}
}

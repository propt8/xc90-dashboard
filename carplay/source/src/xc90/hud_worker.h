#pragma once
#include "hud.h"
#include "hud_client.h"
namespace windshield {
// Use the same single writer as route guidance. A single fixed right arrow,
// no refresh or retry of the show command. The GUI cannot prolong its lifetime.
struct ParkedTest {
    unsigned since=0;
    bool owns=false;
    template<class Client,class Area> bool step(Driver<Client> &d,Area &a,unsigned now) {
        unsigned phase=__atomic_load_n(&a.hudTrial,__ATOMIC_ACQUIRE);
        if(!trialActive(phase)) return false;
        const unsigned beat=__atomic_load_n(&a.hudTrialBeat,__ATOMIC_ACQUIRE);
        const unsigned permit=__atomic_load_n(&a.hudPermit,__ATOMIC_ACQUIRE);
        unsigned result=TestCanceled;
        const bool safe=!permit && disconnected(a,now) && !a.stop && (int)(now-beat)<(int)WindowMs &&
                        phase!=TestStopping;
        if(safe && phase==TestRequested && !owns && !d.pending && d.direction==16 &&
           d.state!=Armed && d.state!=ClearFailed) {
            owns=true;
            since=now;
            result=d.tick(now,true,now,guidance::Live|(4u<<4)|(100u<<8),now)==Rendering ?
                   TestPreparing : TestFailed;
        } else if(safe && owns && phase==TestPreparing && now-since<RenderMs+WindowMs) {
            if(now-since<RenderMs) return true;
            since=now;
            result=d.tick(now,true,now,guidance::Live|(4u<<4)|(100u<<8),now)==Sent ?
                   TestShown : TestFailed;
        } else if(safe && owns && phase==TestShown) {
            if(now-since<3000) return true;
            result=TestDone;
        }
        if(trialActive(result)) {
            if(__atomic_compare_exchange_n(&a.hudTrial,&phase,result,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))
                return true;
            result=TestCanceled; // Stop pressed while an IPC call was in progress.
        }
        if(owns) {
            if(d.state==ClearFailed || d.stop(Off)==ClearFailed) result=TestClearFailed;
            owns=false;
        }
        __atomic_store_n(&a.hudTrial,result,__ATOMIC_RELEASE);
        return true;
    }
};
static unsigned quitting;
static Driver<Channel> driver;
static DWORD run(void*) {
    auto &a=*shared::area;
    ParkedTest trial{};
    while(!__atomic_load_n(&quitting,__ATOMIC_ACQUIRE)) {
        const unsigned permit=__atomic_load_n(&a.hudPermit,__ATOMIC_ACQUIRE);
        const unsigned beat=__atomic_load_n(&a.hudBeat,__ATOMIC_ACQUIRE);
        const unsigned reading=__atomic_load_n(&a.guidance,__ATOMIC_ACQUIRE);
        const unsigned at=__atomic_load_n(&a.guideAt,__ATOMIC_ACQUIRE);
        unsigned previous=driver.state;
        if(!trial.step(driver,a,GetTickCount())) {
            if(permit==2) driver.stop(Off);
            else if(permit || driver.pending || driver.state==Armed || driver.direction!=16)
                driver.tick(GetTickCount(),permit==1,beat,reading,at);
        }
        if(previous!=driver.state) {
            __atomic_store_n(&a.hudState,driver.state,__ATOMIC_RELEASE);
            ihu_log(L"[hud] output state %u",driver.state);
        }
        // Publish faults before releasing the permit. Preserve a new stop
        // request if the operator pressed Stop during a slow call.
        if(!trial.owns && permit && driver.state!=Armed && driver.state!=Rendering && driver.state!=Sent) {
            unsigned expected=permit;
            __atomic_compare_exchange_n(&a.hudPermit,&expected,0u,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
        }
        Sleep(80);
    }
    __atomic_store_n(&a.hudState,driver.stop(Off),__ATOMIC_RELEASE);
    if(trialActive(__atomic_load_n(&a.hudTrial,__ATOMIC_ACQUIRE)))
        __atomic_store_n(&a.hudTrial,driver.state==ClearFailed ? TestClearFailed : TestCanceled,__ATOMIC_RELEASE);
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

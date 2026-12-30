// The actual channel against a fake IHU 3.2 service. No car, sockets or hardware.
#include <ihu/ihu.h>
#include "../src/xc90/hud.h"
static HANDLE CreateFileMappingW(HANDLE,void*,DWORD,DWORD,DWORD,const wchar_t*);
static void *MapViewOfFile(HANDLE,DWORD,DWORD,DWORD,DWORD);
static BOOL UnmapViewOfFile(const void*);
static BOOL ReleaseMutex(HANDLE);
static HANDLE CreateEventW(void*,BOOL,BOOL,const wchar_t*);
static BOOL SetEvent(HANDLE);
namespace shared {
struct Data { unsigned hudPermit,hudState,hudBeat,guidance,guideAt;
    unsigned hudTrial=0,hudTrialBeat=0,stop=0,hudIdle=0;
    struct { unsigned now=0; } status{}; } data,*area=&data;
}
#include "../src/xc90/hud_worker.h"
using namespace windshield;
static unsigned timeMs,error,absent,handles,mode,attempts;
static bool held;
static DWORD mem[wire::MappingSize/4];
using Words=std::vector<DWORD>;
static std::vector<Words> sent;
static HANDLE handle(unsigned id){error=absent==id?0:183;handles++; return (HANDLE)(size_t)id;}
static HANDLE CreateFileMappingW(HANDLE,void*,DWORD,DWORD,DWORD n,const wchar_t* name) {
    assert(!wcscmp(name,wire::QUEUE_NAME) && n==sizeof mem); return handle(1);
}
static void *MapViewOfFile(HANDLE,DWORD,DWORD,DWORD,DWORD n){ assert(n==sizeof mem);return mem; }
static BOOL UnmapViewOfFile(const void *p){ assert(p==mem);return true; }
static BOOL ReleaseMutex(HANDLE){ assert(held);held=false;return true; }
HANDLE CreateMutexW(void*,BOOL,const wchar_t* n){assert(!wcscmp(n,wire::SYNC_NAME));return handle(2);}
static HANDLE CreateEventW(void*,BOOL,BOOL,const wchar_t* name){
    if(!wcscmp(name,wire::FUNCWAIT_NAME))return handle(3);
    assert(!wcscmp(name,wire::WAKE));return handle(4);
}
BOOL CloseHandle(HANDLE){assert(handles);handles--;return true;}
DWORD GetLastError(){return error;}
DWORD GetTickCount(){return timeMs;}
DWORD WaitForSingleObject(HANDLE,DWORD){assert(!held);if(mode==1)return 258;held=true;return 0;}
static BOOL SetEvent(HANDLE h) {
    if(h==(HANDLE)3){assert(!held && (mem[wire::State]==0 || mode==4));return true;}
    assert(held);
    assert(h==(HANDLE)4 && mem[wire::State]==1 && mem[wire::Read]==0);
    attempts++;
    if(mode==2)return false;
    if(mode==3)return true;
    if(mode==4 || mode==6){mem[wire::State]=2;return true;}
    sent.emplace_back(mem+wire::Data,mem+wire::Data+mem[wire::Write]/4);
    mem[wire::State]=mode==5?0:4;
    return true;
}
void ihu_log(const wchar_t*,...){}
static unsigned sample(unsigned meters,unsigned dir) {return meters<<8|dir<<4|guidance::Live;}
static unsigned steps;
static bool autoSession,parkedSession;
void Sleep(DWORD n){
    timeMs+=n;
    if(n!=80){
        if(mode==6 && timeMs>=1000) { mem[wire::Write]=0;mem[wire::State]=4; }
        return;
    }
    auto &a=shared::data;
    if(parkedSession){
        ++steps;
        assert(!a.hudPermit && !a.guidance && !a.guideAt && steps<100);
        a.hudIdle=a.hudTrialBeat=timeMs;
        if(steps==1)a.hudTrial=TestRequested;
        if(steps==39)assert(a.hudTrial==TestShown && sent.size()==2);
        if(steps==80){assert(a.hudTrial==TestDone && sent.size()==3);quitting=1;}
        return;
    }
    a.hudBeat=timeMs;
    if(autoSession) {
        ++steps;
        if(steps<=820) assert(sent.empty() && !handles && a.hudPermit==0);
        if(steps==820){a.guidance=sample(400,12);a.guideAt=timeMs;}
        if(steps==858){assert(a.hudState==Sent);a.guidance=guidance::NoRoute;}
        if(steps==860){assert(a.hudState==Cleared);a.guidance=guidance::Unavailable;}
        if(steps==865){a.guidance=sample(50,4);a.guideAt=timeMs;}
        if(steps==904){assert(a.hudState==Sent);a.hudPermit=2;}
        automatic(a,steps<904,true,timeMs);
        if(steps==905) assert(a.hudState==Cleared && !a.hudPermit);
        if(steps==918) quitting=1;
        assert(steps<=918);
        return;
    }
    if(++steps==1){assert(sent.empty());a.hudPermit=1;}
    if(steps==40){assert(a.hudState==Sent);a.hudPermit=0;}
    if(steps==42){assert(a.hudState==Cleared);quitting=1;}
    assert(steps<=42);
}
static void reset(){
    assert(!held && !handles);
    sent.clear();std::fill_n(mem,sizeof mem/4,0);absent=mode=attempts=0;
}
static void check_clear(const Words &w){
    assert(w.at(0)==0xe0004 && w.at(2)==0 && w.at(4)==0 && w.at(w.size()-4)==0xffffffff);
}
static void check_arrow(const Words &w,unsigned key,unsigned meters){
    assert(w.at(0)==0xe0004 && w.at(2)==1 && w.at(4)==10 && w.at(w.size()-5)==key);
    assert(w.at(w.size()-4)==1 && w.at(w.size()-2)==0);
    unsigned at=102;
    for(unsigned i=0;i<16;i++){
        unsigned n=w.at(at++); std::string label;
        for(unsigned j=0;j<n;j++)label+=char(w.at(at+j/2)>>(16*(j%2)));
        if(i==1 || i==7)assert(label==std::to_string(meters)+" m");
        else if(i!=0)assert(label.empty());
        at+=(n+1)/2;
    }
    assert(at==w.size()-5);
}
static void trialTests(){
    for(unsigned scenario=0;scenario<9;scenario++){
        reset();
        Driver<Channel> d;
        ParkedTest test{};
        shared::Data a{};
        unsigned start=0xffffff00u;
        a.hudTrial=TestRequested; a.hudTrialBeat=start; a.hudIdle=scenario==8?0:start;
        if(scenario==1)a.status.now=1;
        if(scenario==2)a.hudPermit=1;
        if(scenario==3)absent=1;
        assert(test.step(d,a,start));
        assert(a.guidance==0 && !a.guideAt && a.hudPermit==(scenario==2?1u:0u));
        if((scenario>=1 && scenario<=3) || scenario==8){
            assert(a.hudTrial==(scenario==3?TestFailed:TestCanceled) && sent.empty() && !handles);
            continue;
        }
        assert(sent.size()==1 && sent.front().at(72)==4 && a.hudTrial==TestPreparing);
        if(scenario==4){
            test.step(d,a,start+1600);
            assert(a.hudTrial==TestCanceled && sent.size()==1 && !handles);
            continue;
        }
        for(unsigned t=80;t<2800;t+=80)test.step(d,a,a.hudTrialBeat=a.hudIdle=start+t);
        assert(sent.size()==1);
        test.step(d,a,a.hudTrialBeat=a.hudIdle=start+2800);
        assert(a.hudTrial==TestShown && sent.size()==2);
        check_arrow(sent[1],sent[0][68],100);
        for(unsigned t=2880;t<5800;t+=80){
            if(scenario==5)a.hudTrial=TestStopping;
            if(scenario==6)a.status.now=1;
            if(scenario==7){mode=2;a.stop=1;}
            test.step(d,a,a.hudTrialBeat=a.hudIdle=start+t);
            if(scenario)break;
            assert(a.hudTrial==TestShown);
        }
        if(!scenario)test.step(d,a,a.hudTrialBeat=a.hudIdle=start+5800);
        if(scenario==7){
            assert(a.hudTrial==TestClearFailed && d.state==ClearFailed);
            mode=0;d.stop(Off);
        } else assert(a.hudTrial==(scenario?TestCanceled:TestDone));
        assert(!test.step(d,a,start+6000) && sent.size()==3 && !handles);
        check_clear(sent[2]);
    }
    puts("PASS: parked HUD trial without phone, timeout, cancellation, connection, rejected output and cleanup");
}
int main(){
    trialTests();reset();
    TrialControl ctl{};
    shared::Data sim{};
    ctl.start(10);
    assert(ctl.poll(sim,30,false,true)==TestStarting && !sim.hudTrial);
    assert(ctl.poll(sim,60,true,true)==TestRequested && sim.hudTrialBeat==60);
    sim.hudTrial=TestShown;
    assert(ctl.poll(sim,70,true,false)==TestStopping && sim.hudTrial==TestStopping);
    sim.hudTrial=TestCanceled;
    assert(ctl.poll(sim,80,true,false)==TestCanceled);
    ctl.start(200);
    assert(ctl.poll(sim,8400,true,true)==TestLost && sim.hudTrial==TestCanceled);
    ctl.start(9000);
    sim.hudPermit=1;
    assert(ctl.poll(sim,9010,true,true)==TestCanceled && sim.hudPermit==1);
    sim.hudPermit=0;
    ctl.start(9200);
    assert(ctl.poll(sim,9210,true,true)==TestRequested);
    assert(ctl.poll(sim,11000,true,true)==TestStopping && sim.hudTrialBeat==9210);
    assert(ctl.poll(sim,23000,true,true)==TestLost);
    assert(sim.hudTrial==TestStopping);
    puts("PASS: cold start, stop, stale view, existing permit and unresponsive receiver");
    const unsigned left=sample(400,12);
    Driver<Channel> wait;
    assert(wait.tick(1,true,1,guidance::Waiting,0)==Armed);
    assert(wait.tick(60001,true,60001,guidance::NoRoute,0)==TimedOut);
    assert(wait.tick(61000,true,61000,guidance::Incomplete,0)==Armed);
    assert(!handles && sent.empty());
    assert(wait.tick(61100,true,61100,left,61100)==Rendering);
    assert(wait.tick(61200,false,61200,left,61100)==Off);
    assert(sent.size()==1 && !handles);
    for(unsigned id=1;id<=4;id++){
        reset();absent=id;Driver<Channel> d;
        assert(d.tick(1,true,1,left,1)==Unavailable && !attempts);
    }
    for(unsigned m=1;m<=4;m++){
        reset();mode=m;Driver<Channel> d;
        assert(d.tick(1,true,1,left,1)==Unavailable && sent.empty());
        assert(mem[wire::State]==(m==4?2u:0u));
    }
    reset();timeMs=0;mode=6;
    Driver<Channel> slow;
    assert(slow.tick(0,true,0,left,0)==Rendering && mem[wire::State]==0);
    slow.stop(Off);
    reset();mem[wire::State]=1;mem[wire::Data]=7;
    Driver<Channel> busy;
    assert(busy.tick(0,true,0,left,0)==Unavailable && mem[wire::Data]==7 && !attempts);
    std::map<unsigned,unsigned> keys;
    for(unsigned dir:{0,2,4,6,10,12,14}){
        reset();Driver<Channel> d;
        unsigned now=0xffffff00u;
        assert(d.tick(now,false,now,left,now)==Off && sent.empty());
        for(unsigned bad:{0u,7u,8u,sample(10,8),sample(10,3),sample(65535,0)})
            assert(d.tick(now,true,now,bad,now)==(bad==guidance::NoRoute ? Armed : Off) && sent.empty() && !handles);
        assert(d.tick(now,true,now,sample(400,dir),now)==Rendering);
        const Words &g=sent.at(0);
        unsigned key=g.at(68);
        assert(g.at(0)==0xe000d && g.at(72)==dir && g.at(76)==dir/2 && g.at(292)==0);
        assert(keys.emplace(key,dir).second);
        assert(d.tick(now+2799,true,now+2799,sample(300,dir),now)==Rendering && sent.size()==1);
        assert(d.tick(now+2800,true,now+2800,sample(251,dir),now)==Sent);
        check_arrow(sent.at(1),key,251);
        assert(d.tick(now+3600,true,now+3600,sample(13,dir),now)==Sent);
        check_arrow(sent.at(2),key,13);
        assert(d.tick(now+4000,true,now+4000,sample(13,dir),now)==Cleared);
        check_clear(sent.at(3));
    }
    for(unsigned reason=0;reason<=5;reason++){
        reset();Driver<Channel> d;mode=5;
        d.tick(0,true,0,left,0);d.tick(2800,true,2800,left,0);
        if(reason==4)mode=2;
        unsigned result=d.tick(3100,reason!=0,reason==1?0:3100,reason==2?8:reason==3?sample(40,4):reason==5?0:guidance::Unsupported,0);
        if(reason==4){
            assert(result==ClearFailed && attempts==5 && d.pending);
            mode=0;assert(d.stop(Off)==Cleared);
        } else if(reason==3){
            assert(result==Rendering && sent.at(3).at(72)==4);
            d.stop(Off);
        } else assert(result==Cleared);
        check_clear(sent.at(2));
    }
    reset();timeMs=100;shared::data={0,0,100,left,100};
    run(nullptr);
    assert(sent.size()==3 && !handles);check_arrow(sent.at(1),sent.at(0)[68],400);check_clear(sent.at(2));
    reset();steps=0;quitting=0;autoSession=true;
    shared::data={0,0,timeMs,guidance::Waiting,0};
    run(nullptr);
    assert(sent.size()==6 && !handles);
    check_arrow(sent.at(1),sent.at(0)[68],400);check_clear(sent.at(2));
    check_arrow(sent.at(4),sent.at(3)[68],50);check_clear(sent.at(5));
    reset();steps=0;quitting=0;autoSession=false;parkedSession=true;
    shared::data={};
    run(nullptr);
    assert(sent.size()==3 && !handles && shared::data.hudTrial==TestDone);
    check_arrow(sent.at(1),sent.at(0)[68],100);check_clear(sent.at(2));
    shared::Data a{0,Off,100,left,100};
    automatic(a,false,true,100); assert(!a.hudPermit);
    automatic(a,true,true,4100); assert(!a.hudPermit);
    for(unsigned s:{Unavailable,ClearFailed,Stopped}) {
        a.hudState=s; automatic(a,true,true,150); assert(!a.hudPermit);
    }
    a.hudState=Off; a.hudPermit=2;
    automatic(a,true,true,150); assert(a.hudPermit==2);
    a.hudPermit=0;automatic(a,true,true,150);assert(a.hudPermit==1);
    automatic(a,true,false,150);assert(!a.hudPermit);
    puts("PASS: auto HUD waits over 60s, two routes, disconnect, stop, stale, error and visibility");
    puts("PASS: IHU opt-in, 7 directions, latest distance, stop, expiry, wrap, busy, missing, timeout, clear retry, worker");
}

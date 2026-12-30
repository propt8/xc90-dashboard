#include <ihu/ihu.h>
#define INVALID_FILE_ATTRIBUTES 0xffffffffu
#define XC90_INBOX "test-only"
static unsigned now=0xfffff000u;
DWORD GetTickCount(){ return now; }
DWORD GetFileAttributesW(const wchar_t*){ return INVALID_FILE_ATTRIBUTES; }
#include "../src/xc90/collector.h"
#include "../src/xc90/hud_log.h"
static bool offline=false,claimed=false;
static std::vector<std::string> requests;
extern "C" int net_ask(const char *h) {assert(!strcmp(h,"test-only.webhook.cool")); assert(!claimed); claimed=true; return 1;}
extern "C" void net_give_back(){assert(claimed);claimed=false;}
extern "C" int net_answer(){return 0;}
extern "C" int host_thread(DWORD (*f)(void *),void *arg) { f(arg); return 1; }
extern "C" int hook_https(const char *,const char *req,char *res,unsigned cap){
    assert(claimed); requests.emplace_back(req);
    if(offline) return -1;
    return snprintf(res,cap,"HTTP/1.1 204 No Content\r\n\r\n");
}
int main(){
    xc90::Collector t;
    trip::Record r={}; r.range=340;
    trip::Fuel a={1,32,28,0,7};
    t.begin();
    for(int i=0;i<12;i++){
        assert(t.due());
        t.sample(1,r,a);
        assert(!t.due());
        t.send(); hook::tick(); hook::tick();
        assert(t.reported()==(i<11?1:12));
        now+=1000;
    }
    assert(t.range==340 && t.current==32 && t.mean==28);
    assert(requests.size()==2 && requests[0].find("aps_current_raw\":32")!=std::string::npos);
    assert(requests[1].find("elapsed_ms\":11000")!=std::string::npos);
    a.current=46;
    t.sample(-1,{},a); t.send(); hook::tick(); hook::tick();
    assert(t.range==-1 && t.current==46 && requests.size()==3);
    assert(requests[2].find("aps_change")!=std::string::npos);
    t.sample(-1,{},{}); t.send();
    assert(t.current==-1 && t.mean==-1 && requests.size()==3);
    t.end(); t.begin();
    assert(t.reported()==0 && t.due());
    xc90::HudLog hud{};
    auto flush=[&]{hud.send(); hook::tick(); hook::tick();};
    const unsigned live=(23456u<<8)|(12u<<4)|guidance::Live;
    hud.begin();
    for(unsigned value:{0u,1u,2u,3u,live,8u}) hud.observe(value,0,false,0);
    flush(); assert(requests.size()==3 && hud.status()==hook::OFF);
    for(unsigned i=1;i<=8;++i) {
        hud.observe((i<<8)|7,0,false,i*1000);
        hud.observe((i<<8)|7,0,false,i*1000+20);
        flush(); flush();
        assert(requests.size()==3+i);
        const auto &req=requests.back();
        const auto body=req.substr(req.find("\r\n\r\n")+4);
        assert(body.find("\"kind\":\"hud_error\",\"code\":\"H0"+std::to_string(i)+"\"")!=std::string::npos);
        assert(req.find("Content-Length: "+std::to_string(body.size())+"\r\n\r\n")!=std::string::npos);
        assert(hud.status()==hook::SENT);
    }
    hud.begin();
    for(int i=0;i<12;++i) { t.sample(1,r,a); now+=1000; }
    t.send();
    hud.observe(live,windshield::ClearFailed,true,4500);
    hud.send(); assert(requests.size()==11);
    hook::tick(); hook::tick();
    assert(t.reported()==12 && requests.size()==12);
    hook::weatherActive=true; flush(); assert(!claimed);
    hook::weatherActive=false; offline=true; flush();
    assert(hud.status()==hook::RETRY && t.reported()==12 && !claimed);
    const auto failed=requests.back();
    assert(failed.substr(failed.find("\r\n\r\n")+4)==
        "{\"version\":\"" XC90_VERSION "\",\"kind\":\"hud_error\",\"code\":\"clear_failed\",\"elapsed_ms\":4500,\"auto_hud\":1,\"guide_state\":6,\"output_state\":6}");
    // A different fault arrives during backoff. Do not lose or overwrite either.
    hud.observe(263,0,false,5000);
    now+=3999; flush(); assert(requests.size()==13);
    offline=false; ++now; hook::tick(); hook::tick(); hook::tick();
    assert(requests.size()==14 && requests.back()==failed);
    flush(); assert(requests.size()==15 && requests.back().find("H01")!=std::string::npos);
    assert(requests.back().find("\"iap_reply\":0")!=std::string::npos);
    assert(t.reported()==12);
    hud.observe(0,0,false,6000); hud.observe(0,0,false,10999);
    flush(); assert(requests.size()==15);
    hud.observe(0,0,false,11000); flush();
    assert(requests.back().find("no_iap2")!=std::string::npos);
    for(unsigned output:{5u,7u,8u}) { hud.observe(2,output,true,13000); flush(); }
    assert(requests.size()==19);
    hud.observe(5,0,true,15000); offline=true; flush();
    for(unsigned delay:{4000u,10000u,20000u}) {now+=delay;hook::tick();hook::tick();hook::tick();}
    assert(hud.status()==hook::FAILED && t.reported()==12 && requests.size()==23 && !claimed);
    // A trip retry must keep its own payload while a HUD report goes out.
    hud.begin(); hook::upload(); hook::tick(); hook::tick();
    assert(hook::tripLog.state==hook::RETRY);
    const auto tripReport=requests.back();
    offline=false;
    hud.observe(263|(6u<<4),0,true,12000); flush();
    assert(requests.back().find("\"iap_stream\":2")!=std::string::npos);
    assert(requests.back().find("\"iap_reply\":1")!=std::string::npos);
    assert(hud.status()==hook::SENT && hook::tripLog.state==hook::RETRY);
    assert(requests.back().find("H01")!=std::string::npos);
    now+=4000; hook::tick(); hook::tick(); hook::tick();
    assert(t.reported()==12 && requests.back()==tripReport && !claimed);
    // Auto HUD retries an unanswered discovery once, never a rejection or an active link.
    windshield::DiscoveryRetry recovery{};
    const unsigned silent=263u|(4u<<4);
    assert(!recovery.due(0xfffffff0u,true,silent));
    assert(!recovery.due(4983,true,silent));
    assert(recovery.due(4984,true,silent));
    assert(!recovery.due(60000,true,silent));
    recovery={};
    for(unsigned other:{263u|(8u<<4),519u,live,0u}) {
        assert(!recovery.due(0,true,other));
        assert(!recovery.due(6000,true,other));
    }
    assert(!recovery.due(7000,false,silent));
    assert(!recovery.due(14000,true,silent));
    assert(!recovery.due(20000,true,live));
    assert(!recovery.due(30000,true,silent));
    assert(recovery.due(35000,true,silent));

    hud.begin();
    const auto base=requests.size();
    hud.observe(2,0,false,0); hud.observe(2,0,true,61000);
    hud.observe(2,0,true,120999); flush(); assert(requests.size()==base);
    hud.observe(2,0,true,121000); flush();
    assert(requests.back().find("\"code\":\"waiting\"")!=std::string::npos);
    hud.observe(2,0,true,192000); flush(); assert(requests.size()==base+1);
    // Blank glass can be reported even if the output service acknowledged a turn.
    hud.blank(live,windshield::Sent,true,201000);
    hud.blank(live,windshield::Sent,true,201001);
    flush(); flush(); assert(requests.size()==base+2);
    assert(requests.back().substr(requests.back().find("\r\n\r\n")+4)==
        "{\"version\":\"" XC90_VERSION "\",\"kind\":\"hud_error\",\"code\":\"blank\",\"elapsed_ms\":201000,\"auto_hud\":1,\"guide_state\":6,\"output_state\":3}");
    offline=true;
    hud.blank(silent,0,true,240000); flush();
    for(unsigned delay:{4000u,10000u,20000u}) {now+=delay;hook::tick();hook::tick();hook::tick();}
    assert(hud.status()==hook::FAILED);
    offline=false;
    hud.blank(silent,0,true,280000); flush();
    assert(hud.status()==hook::SENT);
    assert(requests.back().find("\"reason\":1,\"iap_stream\":0,\"iap_reply\":1")!=std::string::npos);
    hud.trial(windshield::TestFailed,5020);flush();
    assert(requests.back().find("test_failed")!=std::string::npos);
    hud.trial(windshield::TestClearFailed,6100);flush();
    assert(requests.back().find("test_clear_failed")!=std::string::npos);
    hud.trial(windshield::TestDone,7000);flush(); // driver's explicit blank report
    assert(requests.back().find("test_blank")!=std::string::npos);
    puts("PASS: HUD faults, deduplication, privacy, interleaving and bounded retry");
    puts("PASS: missing sources, automatic first + 12 + change, rollover, session reset");
}

#include <ihu/ihu.h>
#define INVALID_FILE_ATTRIBUTES 0xffffffffu
#define XC90_INBOX "test-only"
static unsigned now=0xfffff000u;
DWORD GetTickCount(){ return now; }
DWORD GetFileAttributesW(const wchar_t*){ return INVALID_FILE_ATTRIBUTES; }
#include "../src/xc90/collector.h"
static std::vector<std::string> requests;
extern "C" int net_ask(const char *h) {assert(!strcmp(h,"test-only.webhook.cool")); return 1;}
extern "C" void net_give_back(){}
extern "C" int net_answer(){return 0;}
extern "C" int host_thread(DWORD (*f)(void *),void *arg) { f(arg); return 1; }
extern "C" int hook_https(const char *,const char *req,char *res,unsigned cap){
    requests.emplace_back(req);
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
    puts("PASS: missing sources, automatic first + 12 + change, rollover, session reset");
}

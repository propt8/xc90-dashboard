#pragma once
#include "sync.h"
#include "location.h"

// One network route. A forecast may run between telemetry attempts.
namespace weather {
static const char host[]="api.meteo.lt";
// HTTP/1.0 requests a close-delimited body. JSON is validated by Qt.
static hook::Message request;
static const char suffix[]="/forecasts/long-term HTTP/1.0\r\n"
    "Host: api.meteo.lt\r\nAccept: application/json\r\nAccept-Encoding: identity\r\n"
    "User-Agent: SensusCarPlay-XC90/" XC90_VERSION "\r\nConnection: close\r\n\r\n";
static char reply[65536];
static int result,error;
static DWORD since;
static bool working,successful;
static const Place *requested,*loaded;
static const char *body(const char *s,int n) {
    if(n<18 || n>=(int)sizeof reply || (memcmp(s,"HTTP/1.0 200 ",13) && memcmp(s,"HTTP/1.1 200 ",13))) return nullptr;
    for(int i=13;i+4<n;++i) {
        if(memcmp(s+i,"\r\n\r\n",4)) continue;
        const char *json=s+i+4;
        if(*json!='{' || strlen(json)!=(unsigned)(n-i-4)) return nullptr;
        return json;
    }
    return nullptr;
}
static DWORD get(void*) {
    int n=hook_https(host,request.data,reply,sizeof reply);
    __atomic_store_n(&result,n,__ATOMIC_RELEASE);
    return 0;
}
static void release() {
    net_give_back();
    working=hook::weatherActive=false;
}
// Returns a completed JSON response once. A failed refresh leaves the previous
// forecast available only for its own valid hours.
static const char *tick(bool visible,bool canStart,const Place *place) {
    DWORD elapsed=GetTickCount()-since;
    if(!hook::weatherActive) {
        if(!visible || !canStart || !place || hook::state==hook::SENDING) return nullptr;
        if(requested && elapsed<(place!=requested?5000u:successful?900000u:15000u)) return nullptr;
        requested=place; since=GetTickCount(); successful=false;
        request.n=0; request.bad=false;
        request.add("GET /v1/places/"); request.add(place->code); request.add(suffix);
        if(request.bad) { error=3; return nullptr; }
        hook::weatherActive=net_ask(host)!=0;
        error=hook::weatherActive?0:4;
        return nullptr;
    }
    if(working) {
        int n=__atomic_load_n(&result,__ATOMIC_ACQUIRE);
        if(n==-99) return nullptr;
        release();
        const char *json=body(reply,n);
        successful=json!=nullptr;
        error=successful?0:n==-1?1:n==-2?2:3;
        if(successful) loaded=requested;
        return json;
    }
    int answer=net_answer();
    if(!visible || answer>0) { error=visible?4:0; release(); return nullptr; }
    if(answer<0 && elapsed<2000) return nullptr;
    __atomic_store_n(&result,-99,__ATOMIC_RELEASE);
    working=true;
    if(!host_thread(get,nullptr)) { error=1; release(); }
    return nullptr;
}
}

#include <ihu/ihu.h>
#define INVALID_FILE_ATTRIBUTES 0xffffffffu
#define XC90_INBOX "test-only"
static DWORD now=0xfffff000u;
DWORD GetTickCount(){return now;}
DWORD GetFileAttributesW(const wchar_t*){return INVALID_FILE_ATTRIBUTES;}
#include "../src/xc90/collector.h"
#include "../src/xc90/weather.h"
#include "../src/xc90/preview.h"
static int x=0,y=0;
static unsigned fixes=0;
static bool registered=false;
static bool gpsAvailable=true;
extern "C" int gps_start(){return gpsAvailable;}
extern "C" void gps_stop(){}
extern "C" unsigned gps_read(int *a,int *b){*a=x;*b=y;return fixes;}
extern "C" int net_ask(const char *h) {assert(!registered&&!strcmp(h,"api.meteo.lt")); registered=true; return 1;}
extern "C" void net_give_back(){assert(registered);registered=false;}
extern "C" int net_answer(){return 0;}
extern "C" int host_thread(DWORD (*f)(void *),void *arg) { f(arg); return 1; }
extern "C" int hook_https(const char *h,const char *r,char *res,unsigned cap){
    assert(!strcmp(h,"api.meteo.lt"));
    assert(std::string(r).find("GET /v1/places/kaunas/forecasts/long-term HTTP/1.0")==0);
    assert(!strstr(r,"webhook")&&!strstr(r,"latitude"));
    return snprintf(res,cap,"HTTP/1.0 200 OK\r\n\r\n{}");
}
int main() {
    using namespace weather;
    Location loc{};
    loc.sample();assert(!loc.place && !tick(true,true,loc.place) && !registered);
    assert(!nearest(0,0)&&!nearest(2147483647,-2147483647));
    x=91018476;y=196873380;++fixes;loc.sample();
    assert(loc.place && !strcmp(loc.place->code,"vilnius"));
    x=239045*360;y=548982*360;++fixes;loc.sample();
    assert(loc.place && !strcmp(loc.place->code,"kaunas"));
    hook::state=hook::SENDING;
    assert(!tick(true,true,loc.place)&&!registered);
    hook::state=hook::RETRY; hook::retries=3; hook::since=now-3900;
    assert(!tick(true,true,loc.place)&&registered&&hook::busy());
    assert(!tick(true,true,loc.place));
    now+=200; hook::tick();
    assert(hook::state==hook::RETRY && hook::retries==3);
    const char *answer=tick(true,true,loc.place);
    assert(answer&&!strcmp(answer,"{}")&&!registered&&!hook::weatherActive && hook::state==hook::RETRY);
    assert(!tick(true,true,loc.place)&&!registered);
    hook::state=hook::SENT;
    now+=61000;loc.sample();assert(!loc.place);
    loc.stop();assert(!loc.active);
    gpsAvailable=false; loc.sample();assert(!loc.active);
    gpsAvailable=true; now+=16000; ++fixes; loc.sample();
    assert(loc.active && loc.place && !strcmp(loc.place->code,"kaunas"));
    loc.stop();
    static xc90::Preview map{};
    static unsigned char pixels[xc90::Preview::Bytes]={1};
    map.publish(pixels,640,512,now); assert(!map.ready());
    map.publish(pixels,640,480,now); assert(map.ready()&&map.take(2,3));
    pixels[0]=2; map.publish(pixels,640,480,now+1);
    assert(map.pixels[0]==1&&map.stamp==now);
    map.done();map.publish(pixels,640,480,now+2);
    assert(map.take(2,3)&&map.pixels[0]==2);map.done();
    puts("PASS: location, timeout, weather route isolation and nonblocking map preview");
}

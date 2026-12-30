#include <ihu/ihu.h>
#define INVALID_FILE_ATTRIBUTES 0xffffffffu
#define XC90_INBOX "test-only"
static DWORD now=0xfffff000u;
DWORD GetTickCount(){return now;}
DWORD GetFileAttributesW(const wchar_t*){return INVALID_FILE_ATTRIBUTES;}
#include "../src/xc90/collector.h"
#include "../src/xc90/weather.h"
#include "../src/xc90/preview.h"
#include "../src/xc90/journey.h"
#include "../src/xc90/map_watch.h"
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
    xc90::Journey trip{};
    unsigned start=0xfffff000u;
    assert(trip.due(1,start) && trip.metres(start)==-1);
    const int lon=91018476,lat=196873380;
    trip.fix(lon,lat,start);
    assert(trip.metres(start)==0 && !trip.due(1,start+990));
    trip.fix(lon+50,lat+40,start+1000); // stationary drift
    assert(trip.metres(start+1000)==0);
    trip.fix(lon,lat+1000,start+2000);
    trip.fix(lon+2000,lat+1000,start+3000);
    assert(trip.metres(start+3000)>=65 && trip.metres(start+3000)<=67);
    trip.fix(0,0,start+4000);
    trip.fix(lon+3000000,lat,start+5000); // impossible jump
    trip.fix(lon+2000,lat+1000,start+6000);
    assert(trip.metres(start+6000)<=67 && trip.seconds(start+6000)==6);
    assert(trip.metres(start+18000)==-1);
    trip.fix(lon,lat+300000,start+18000); // no straight line across GPS loss
    assert(trip.metres(start+18000)<=67 && trip.seconds(start+18000)==18);
    assert(trip.due(2,start+19000) && trip.seconds(start+19000)==0 && trip.metres(start+19000)==-1);
    static xc90::MapWatch watch{};
    static unsigned char still[640*480]={};
    unsigned at=watch.frame(still,640,480,start);
    assert(watch.live(start+2999,at) && !watch.live(start+3000,at));
    for(unsigned t=1;t<=9;++t) {
        at=watch.frame(still,640,480,start+t*1000);
        assert(watch.live(start+t*1000,at)==(t<8));
    }
    memset(still+640*80,230,640*20);
    at=watch.frame(still,640,480,start+10000);
    assert(watch.live(start+10000,at));

    Location loc{};
    loc.sample();assert(!loc.place && !tick(true,true,loc.place) && !registered);
    assert(!nearest(0,0)&&!nearest(2147483647,-2147483647));
    x=91018476;y=196873380;++fixes;
    int lng=0,latitude=0;
    assert(loc.sample(&lng,&latitude) && lng==lon && latitude==lat);
    assert(!loc.sample(&lng,&latitude));
    assert(loc.place && !strcmp(loc.place->code,"vilnius"));
    x=239045*360;y=548982*360;++fixes;loc.sample();
    assert(loc.place && !strcmp(loc.place->code,"kaunas"));
    hook::tripLog.state=hook::SENDING;
    assert(!tick(true,true,loc.place)&&!registered);
    hook::tripLog.state=hook::RETRY; hook::tripLog.retries=3; hook::tripLog.since=now-3900;
    assert(!tick(true,true,loc.place)&&registered&&hook::busy());
    assert(!tick(true,true,loc.place));
    now+=200; hook::tick();
    assert(hook::tripLog.state==hook::RETRY && hook::tripLog.retries==3);
    const char *answer=tick(true,true,loc.place);
    assert(answer&&!strcmp(answer,"{}")&&!registered&&!hook::weatherActive && hook::tripLog.state==hook::RETRY);
    assert(!tick(true,true,loc.place)&&!registered);
    hook::tripLog.state=hook::SENT;
    now+=61000;loc.sample();assert(!loc.place);
    loc.stop();assert(!loc.active);
    gpsAvailable=false; loc.sample();assert(!loc.active);
    gpsAvailable=true; now+=16000; ++fixes; loc.sample();
    assert(loc.active && loc.place && !strcmp(loc.place->code,"kaunas"));
    loc.stop();
    static xc90::Preview map{};
    static unsigned char pixels[748*808*3/2]={1};
    pixels[748*808]=128; pixels[748*676]=55;
    map.publish(pixels,748,808,now); assert(!map.ready());
    map.start();
    map.publish(pixels,640,480,now); assert(!map.ready());
    map.publish(pixels,748,808,now); assert(map.ready());
    pixels[0]=2; map.publish(pixels,748,808,now+1);
    assert(map.take(2,3) && map.pixels[0]==2 && map.pixels[748*676]==128);
    pixels[0]=3; map.publish(pixels,748,808,now+2);
    assert(map.pixels[0]==2 && map.stamp==now+1);
    map.done(); map.publish(pixels,748,808,now+3);
    assert(map.valid(now+4) && !map.valid(now+1600));
    static unsigned char fitted[640*480*3/2];
    memset(pixels,78,748*676); memset(pixels+748*808,135,748*338);
    map.publish(pixels,748,808,now+3);
    assert(map.take(2,3)); map.fit(fitted); map.done();
    assert(fitted[34*640+110]==78 && fitted[413*640+529]==78);
    assert(!fitted[34*640+109] && !fitted[414*640+110]);
    assert(fitted[480*640+17*640+110]==135 && fitted[480*640+206*640+529]==135);
    map.stop(); map.start(); assert(!map.valid(now+4));
    map.publish(pixels,748,808,0xfffffff0); assert(map.valid(5));
    puts("PASS: session distance, map freeze and recovery, location, timeout, weather route isolation and nonblocking map preview");
}

// The session on this computer, for tests/phone.py. A real key plays the chip.
#define HOST
#define TEST
#include <ihu/ihu.h>
#include "../src/session.h"
#include "../src/input.h"
#include "../src/xc90/hud.h"
#include "../src/xc90/hud_frames.h"
struct DisplaySink {
    windshield::wire::Frame f{};
    bool open() { return true; }
    void close() {}
    bool prepare(unsigned dir) {
        f.prepare(dir); printf("TEST_GLASS guide %u\n",f.data[72]);return true;
    }
    bool show(unsigned dir,unsigned m) {
        f.arrow(dir,m);
        if(f.data[2]==1 && f.data[f.size-5]==f.key(dir))
            printf("TEST_GLASS arrow %u %u\n",dir,m);
        return true;
    }
    bool clear() {
        f.clear(); if(!f.data[2] && !f.data[4]) puts("TEST_GLASS clear");return true;
    }
};
#include <csignal>
#include <cstdlib>
#include <fstream>
#include <iterator>
static std::string dir;
static std::string slurp(const std::string &p) { std::ifstream f(p,std::ios::binary); return std::string(std::istreambuf_iterator<char>(f),{}); }
DWORD GetTickCount() { static const auto zero=std::chrono::steady_clock::now(); return 4294960000u+(DWORD)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-zero).count(); }
void Sleep(DWORD ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
void ihu_log(const wchar_t *f,...) {
    va_list v; va_start(v,f); std::string o;
    for(;*f;f++) { if(*f!='%') { o+=(char)*f; continue; } switch(*++f) { case 's': for(auto s=va_arg(v,const wchar_t*);*s;s++) o+=(char)*s; break; case 'u': o+=std::to_string(va_arg(v,unsigned)); break; case 'd': o+=std::to_string(va_arg(v,int)); break; case 'x': { char b[16]; snprintf(b,16,"%x",va_arg(v,unsigned)); o+=b; break; } default: abort(); } }
    va_end(v); puts(o.c_str()); fflush(stdout);
}
extern "C" int cr_random(void *o,unsigned n) { arc4random_buf(o,n); return 1; }
namespace pairing {
bool load(const char *n,void *to,unsigned k) { const std::string s=slurp(dir+"/"+n); if(s.size()!=k) return false; memcpy(to,s.data(),k); return true; }
void save(const char *n,const void *p,unsigned k) { std::ofstream(dir+"/"+n,std::ios::binary).write((const char*)p,k); }
unsigned certificate(const u8 *&at) { static std::string c; c=slurp(dir+"/cert.p7b"); at=(const u8*)c.data(); return (unsigned)c.size(); }
unsigned sign(const u8 d[20],u8 *to,unsigned room) {
    std::ofstream(dir+"/hash",std::ios::binary).write((const char*)d,20);
    if(system(("openssl pkeyutl -sign -inkey "+dir+"/key.pem -in "+dir+"/hash -out "+dir+"/sig -pkeyopt digest:sha1").c_str())) return 0;
    const std::string s=slurp(dir+"/sig"); if(s.size()>room) return 0; memcpy(to,s.data(),s.size()); return (unsigned)s.size();
}
}
int main(int,char **a) {
    static check::Status s; signal(SIGPIPE,SIG_IGN);
    dir=a[1];
    sock::four=getenv("FOUR")!=0;
    if(!pairing::begin() || !session::openDoors()) return 2;
    shared::area=new shared::Area(); shared::clear();
    session::begin(s);
    printf("port %u\n",session::port[0]); fflush(stdout);
    windshield::Driver<DisplaySink> glass;
    const unsigned begun=GetTickCount();
    while(GetTickCount()-begun<(unsigned)atoi(a[2])*1000) { session::step(20);
        unsigned ms=GetTickCount();
        windshield::automatic(*shared::area,true,s.now!=0,ms);
        glass.tick(ms,shared::area->hudPermit==1,ms,shared::area->guidance,shared::area->guideAt);
        static unsigned previous=0;
        if(shared::area->guidance!=previous) {
            previous=shared::area->guidance;
            printf("TEST_HUD %u\n",previous);
        }
        if(s.main && !shared::area->fingers) { for(unsigned v:{100u|200u<<10|1u<<20,300u|500u<<10|3u<<20,310u|510u<<10|3u<<20,310u|510u<<10}) shared::touch(v); shared::area->wantMain=1; for(unsigned k:{3u,4u,5u}) shared::press(k); shared::requestPlayer(); } auto &a=*shared::area; if(a.micRate==44100 && !a.micIn) { for(unsigned i=0;i<1000;i++) a.mic[i]=(short)i; a.micIn=1000; a.taken=1; session::patience=700; }  static unsigned since_; if(a.taken==1 && !a.returned) { if(!since_) since_=GetTickCount(); if(GetTickCount()-since_>300) a.returned=1; } if(a.returned==1 && a.taken==1 && session::sound_==session::Theirs) a.taken=2; if(a.taken==2 && session::sound_==session::Taken) { a.taken=3; shared::press(3); } if(FILE *f=fopen((dir+"/stop").c_str(),"r")) { fclose(f); break; } }
    session::finish();
    std::ofstream(dir+"/sound",std::ios::binary).write((const char*)shared::area->sound[0].data,7680);
    // What the two decoders would be given
    { std::ofstream o(dir+"/map.h264",std::ios::binary); unsigned n; while(const u8 *p=session::flow.peek(n)) { o.write((const char*)p,n); session::flow.pop(); } }
    { std::ofstream o(dir+"/main.h264",std::ios::binary); static u8 work[projection::LiveInput::Room+projection::Queue::Capacity]; static projection::LiveInput in(work); in.attach(shared::area);
      for(unsigned t=0;t<4000;t+=2) if(in.step(t)) { o.write((const char*)in.data,in.size); in.prepared=false; } printf("main input %d x %d, lost %u\n",in.w,in.h,in.queue.lost); }
    printf("status paired %u verified %u chip %x session %u offers %u live %u events %u main %u %ux%u map %u %ux%u broken %u audio %u ended %u clock %u\n",
        s.paired,s.verified,s.chip,s.session,s.offers,s.live,s.events,s.main,s.mainWidth,s.mainHeight,s.map,s.mapWidth,s.mapHeight,s.broken,s.audio,s.ended,session::clock_.set);
}

// src/decoder.h against a pretended decoder: pictures in, pictures out, a slow screen, another size, a pause.
#include <ihu/ihu.h>
#include "../src/decoder.h"
#include "../src/flow.h"
#include <deque>
using namespace hw;
DWORD GetTickCount() { static const auto z=std::chrono::steady_clock::now(); return 1000+(DWORD)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-z).count(); }
void Sleep(DWORD ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
void ihu_log(const wchar_t *f,...) { va_list v; va_start(v,f); vwprintf(f,v); va_end(v); wprintf(L"\n"); }
static std::mutex m; static U st=1; static std::deque<Buffer*> in,out; static int buffers,opened,closed; static U ww,hh; static std::atomic<bool> alive{true};
static U o_command(Component *c,U k,U p,void*) { assert(k==0); { std::lock_guard<std::mutex> l(m); if(p<3 && st==3) { while(!in.empty()) { auto b=in.front(); in.pop_front(); callbacks.input(c,0,b); } while(!out.empty()) { auto b=out.front(); out.pop_front(); callbacks.output(c,0,b); } } st=p; } std::thread([=]{ Sleep(15); callbacks.notify(c,0,0,0,p,0); }).detach(); return 0; }
static U o_get(Component*,U k,void *v) { U *p=(U*)v; if(k==0x01000004) { p[2]=2; p[3]=0; } else if(k==0x02000001) { const U i=p[2]; p[4]=i?4:3; p[6]=i?((ww+31)&~31u)*((hh+31)&~31u)*3/2:5000; if(i) { p[14]=(ww+31)&~31u; p[15]=(hh+31)&~31u; p[20]=0x15; } } return 0; }
static U o_set(Component*,U k,void *v) { U *p=(U*)v; if(k==0x02000001 && !p[2]) { ww=p[12]; hh=p[13]; } return 0; }
static U o_alloc(Component*,Buffer **b,U port,void*,U n) { *b=new Buffer(); (*b)->data=new Byte[n]; (*b)->capacity=n; (*b)->inPort=port; ++buffers; return 0; }
static U o_free(Component*,U,Buffer *b) { delete[] b->data; delete b; --buffers; return 0; }
static U o_submit(Component*,Buffer *b) { std::lock_guard<std::mutex> l(m); in.push_back(b); return 0; }
static U o_receive(Component*,Buffer *b) { std::lock_guard<std::mutex> l(m); assert(!b->length); out.push_back(b); return 0; }
static Component comp; static std::vector<Byte> whole;
// A unit is: number, size/8 of the picture, then its number again and again. The picture is of its number.
static void engine() { while(alive) { Buffer *i=0,*o=0; { std::lock_guard<std::mutex> l(m); if(st==3 && !in.empty() && !out.empty()) { i=in.front(); in.pop_front(); } } if(!i) { Sleep(1); continue; }
    whole.insert(whole.end(),i->data,i->data+i->length); const bool end=i->flags&0x10; const U t=i->timeLo; callbacks.input(&comp,0,i); if(!end) continue;
    for(Byte b:whole) assert(b==whole[0]); const Byte n=whole[0]; whole.clear(); Sleep(3);
    { std::lock_guard<std::mutex> l(m); if(out.empty()) continue; o=out.front(); out.pop_front(); } const U s=(ww+31)&~31u,r=(hh+31)&~31u; memset(o->data,0xEE,o->capacity); for(U y=0;y<hh;y++) memset(o->data+s*y,n,ww); for(U y=0;y<hh/2;y++) memset(o->data+s*(r+y),n^0x80,ww); o->length=o->capacity; o->timeLo=t; callbacks.output(&comp,0,o); } }
static U o_init() { return 0; } static U o_open(Component **c,const char *n,void*,void*) { assert(!strcmp(n,"OMX.RENESAS.VIDEO.DECODER.H264")); comp.command=o_command; comp.get=o_get; comp.set=o_set; comp.alloc=o_alloc; comp.release=o_free; comp.submit=o_submit; comp.receive=o_receive; *c=&comp; ++opened; std::lock_guard<std::mutex> l(m); st=1; whole.clear(); return 0; } static U o_close(Component*) { ++closed; return 0; }
HANDLE LoadLibraryW(const wchar_t*) { return (HANDLE)1; }
void *GetProcAddressW(HANDLE,const wchar_t *n) { std::wstring s=n; return s==L"OMX_GetHandle"?(void*)o_open:s==L"OMX_FreeHandle"?(void*)o_close:(void*)o_init; }
// ---- the source
struct Unit { std::vector<Byte> d; U w,h; }; static std::deque<Unit> q; static std::mutex qm; static std::atomic<bool> stop{false},pause_{false}; static std::atomic<int> wants;
static bool s_over() { return stop; } static bool s_pause() { return pause_; } static void s_want() { ++wants; }
static bool partial=false;
static const Byte *s_peek(U &n,U &w,U &h,bool boundary) { if(!boundary) partial=true; std::lock_guard<std::mutex> l(qm); if(q.empty()) return 0; n=(U)q.front().d.size(); w=q.front().w; h=q.front().h; return q.front().d.data(); }
static void s_pop() { std::lock_guard<std::mutex> l(qm); q.pop_front(); }
static void put(Byte n,U size,U w=0,U h=0) { std::lock_guard<std::mutex> l(qm); q.push_back({std::vector<Byte>(size,n),w,h}); }
static std::atomic<int> shown{-1},count; static std::atomic<U> shownW,delay{1};
static void screen() { while(alive) { if(!motion.takes.get() || !motion.ready.get()) { Sleep(1); continue; } const U w=motion.vw,h=motion.vh; const Byte n=motion.pixels[0]; for(U i=0;i<w*h*3/2;i++) assert(motion.pixels[i]==(i<w*h?n:(Byte)(n^0x80))); Sleep(delay); shownW=w; shown=n; ++count; motion.ready.put(0); } }
static void until(int n) { for(int i=0;i<4000 && shown!=n;i++) Sleep(1); assert(shown==n); }
static void checkCluster() {
    // Padded decoder output, distinct turn panel, map and chroma.
    static Byte src[800*(592+288)]={};
    for(unsigned y=0;y<576;y++) memset(src+y*800,y<120?20:215,768);
    for(unsigned y=0;y<288;y++) for(unsigned x=0;x<768;x+=2) {
        src[(592+y)*800+x]=95; src[(592+y)*800+x+1]=160;
    }
    Buffer f{}; f.data=src; f.length=f.capacity=sizeof src;
    motion.vw=768; motion.vh=576;
    previewFrame=[](const Byte *p,U w,U h){
        assert(w==640 && h==480);
        assert(p[99*w]==20 && p[100*w]==215 && p[w*h-1]==215);
        for(U i=w*h;i<w*h*3/2;i+=2) assert(p[i]==95 && p[i+1]==160);
    };
    assert(motion.copy(&f,800,592));
    motion.ready.put(0);
    for(unsigned y=100;y<120;y++) memset(src+y*800,215,640);
    motion.vw=640; motion.vh=480;
    assert(!motion.compact() && motion.copy(&f,800,592));
    motion.ready.put(0); previewFrame=nullptr;
}
static void checkMapQueue() {
    projection::Flow<128> q{};
    U n=0;
    auto put=[&](U value,U time,bool independent=false) {
        alignas(4) Byte frame[8]={(Byte)value};
        assert(q.put(frame,sizeof frame,time,independent));
    };
    auto first=[&](){ const auto p=q.peek(n); assert(p && n==8); return *p; };
    put(1,0,true); put(2,32); put(3,64,true);
    assert(!q.catchUp(0xfffffffe) && first()==1); // producer advanced after sampling now
    assert(!q.catchUp(100) && first()==1); // keep smooth playback
    put(4,96); put(5,128,true); put(6,160);
    assert(!q.catchUp(180) && first()==5); // newest complete restart point
    q.pop(); assert(first()==6);
    put(7,194); put(8,230); put(9,280);
    assert(q.catchUp(400) && first()==6); // ask, never drop dependent frames
    put(10,412,true);
    assert(!q.catchUp(420) && first()==10); // key frame after ring wrap
    q.pop(); assert(!q.peek(n) && !q.catchUp(600));
    put(11,0xffffffb0); put(12,40,true);
    assert(!q.catchUp(120) && first()==12); // tick rollover
    assert(!q.catchUp(800) && first()==12); // an idle map is not a backlog
}
int main() {
    checkMapQueue();
    checkCluster();
    source={s_over,s_pause,s_peek,s_pop,s_want}; motion.takes.put(1);
    std::thread e(engine),s(screen),d([]{ run(0); });
    put(9,40); for(int i=0;i<200 && !wants;i++) Sleep(1); Sleep(30); assert(wants && !opened);            // no beginning: left out, a whole picture asked for
    put(1,12000,64,48); for(Byte i=2;i<=40;i++) put(i,(U)i*301); until(40); assert(opened==1 && shownW==64);
    delay=60; const int before=count; for(Byte i=41;i<=80;i++) put(i,900); until(80); assert(count-before<20 && motion.skipped.get()>10); delay=1;   // a slow screen still ends on the last
    put(90,5000,748,856); put(91,5001); until(91); assert(opened==2 && closed==1 && shownW==748);          // another size
    pause_=true; Sleep(120); assert(closed==2 && !buffers); pause_=false; put(92,30); put(93,77,748,856); until(93); assert(opened==3);
    fault.put(5); Sleep(400); put(94,77,748,856); until(94); assert(opened==4 && !ended.get());              // it goes on after an error
    put(95,77,2000,856); Sleep(100); fault.put(5); Sleep(600);
    stop=true; d.join(); alive=false; e.join(); s.join(); assert(partial && !buffers && opened==closed); puts("OK");
}

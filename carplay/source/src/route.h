#pragma once
// While the phone plays music, the radio's source is to be CarPlay, as with the radio's own: only then does choosing
// the radio stop the phone. The radio's programs send each other messages in named queues; this is the one with which
// DiPO.exe asks for its source. DiPO.exe itself then answers the radio's question whether it can start: it runs all
// the time. The way was found by looking at how these programs behave; the code is our own. Nothing else is changed,
// and the source that played before is asked for again when the phone has gone.
namespace route {
enum : unsigned { DiPO=0x40, Manager=9, Site=2, Call=0x24, Change=0x09020001, CarPlay=0x5d, Patience=4000 };
static void *(*make)(void*); static int (*connect)(void*,const wchar_t*),(*send)(void*,const unsigned char*,unsigned,unsigned short),(*leave)(void*);
alignas(8) static unsigned box[64];                       // the radio's object, with more room than it takes
static volatile unsigned over;
static unsigned before;                                   // what to go back to
static unsigned number() { return quiet::source&255; }
static bool library() {
    HANDLE s=LoadLibraryW(L"NStandardLib.dll");
    const struct { void *to; const wchar_t *name; } all[]={{&make,L"??0NProcMsgForwarder@@QAA@XZ"},{&connect,L"?Connect@NProcMsgForwarder@@QAAHPB_W@Z"},
        {&send,L"?SendMsg@NProcMsgForwarder@@QAA?AW4NPROC_MSG_RESULT@@PBEKG@Z"},{&leave,L"?Disconnect@NProcMsgForwarder@@QAAHXZ"}};
    for(auto &a:all) { void *p=s ? (void*)GetProcAddressW(s,a.name) : 0; if(!p) { ihu_log(L"[route] the radio has no %s",a.name); return false; } memcpy(a.to,&p,sizeof p); }
    make(box);
    return true;
}
// from, to, a call, 0, 0, a running number, the function (its upper bytes first), then: the first place, the source, 0
static unsigned pack(unsigned char *m,unsigned source) {
    static unsigned short count;
    const unsigned char all[17]={DiPO,Manager,Call,0,0,(unsigned char)count,(unsigned char)(count>>8),Change>>24,Change>>16&255,Change&255,Change>>8&255,1,(unsigned char)source,0,0,0,0};
    ++count;
    memcpy(m,all,sizeof all);
    return sizeof all;
}
static bool ask(unsigned source) {
    unsigned char m[20]; wchar_t name[32];
    const unsigned t=GetTickCount(),n=pack(m,source);
    wsprintfW(name,L"RN_Communication_%d",(int)Site);
    ihu_log(L"[route] asking for source %x, it is %x",source,number());
    const int met=connect(box,name);
    const int e=met ? send(box,m,n,0) : -1;
    if(met) leave(box);
    ihu_log(L"[route] connected %d, sent %d (0 is good), %u ms",met,e,GetTickCount()-t);
    return !e;
}
static bool reached(unsigned source,unsigned ms) {
    const unsigned t=GetTickCount();
    while(number()!=source && GetTickCount()-t<ms) Sleep(50);
    const bool good=number()==source;
    ihu_log(L"[route] after %u ms the source is %x",GetTickCount()-t,number());
    return good;
}
static void back() {
    if(before && number()==CarPlay && ask(before)) reached(before,1500);
    before=0;
}
static DWORD run(void*) {
    unsigned seen=session::played,failed=0,gone=0,again=shared::area->regain;
    if(!library()) return 1;
    while(!over) {
        Sleep(50);
        // Without knowing what plays nothing is asked for.
        __atomic_store_n(&shared::area->routed,quiet::source && failed<2 ? 1u : 0u,__ATOMIC_RELEASE);
        const unsigned now=session::played;
        if(seen!=now) {
            seen=now;
            if(quiet::source && failed<2 && number()!=CarPlay) {
                const unsigned old=number();
                __atomic_store_n(&shared::area->asked,GetTickCount()|1,__ATOMIC_RELEASE);
                if(ask(CarPlay) && reached(CarPlay,Patience)) { before=old; failed=0; } else ++failed;
            }
        }
        // The radio has given the sound away while it opened our app: that was not the driver (voice.h)
        const unsigned back_=__atomic_load_n(&shared::area->regain,__ATOMIC_ACQUIRE);
        if(again!=back_) {
            again=back_;
            if(quiet::source && failed<2 && number()!=CarPlay) { __atomic_store_n(&shared::area->asked,GetTickCount()|1,__ATOMIC_RELEASE); if(ask(CarPlay)) reached(CarPlay,Patience); }
        }
        // The radio may go back on its own when the phone is unplugged: a moment for that.
        if(quiet::wanted || !before) gone=0;
        else if(!gone) gone=GetTickCount()|1;
        else if(GetTickCount()-gone>2000) { back(); gone=0; }
    }
    back();
    shared::area->routed=0;
    return 0;
}
}

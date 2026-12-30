#pragma once
// Included in session, after the event writer. Reuse its authenticated command path.
// As in LIVI, iAP replies can arrive by command or on the phone's optional data stream.
static guidance::Link navigation;
static bool routeOffered;
static bool sendNavigation(const u8 *p,unsigned n) {
    if(events.line==None || !events.c.on || !status->now) return false;
    w.clear();
    Node *args=w.dict();
    w.set(args,"data",w.data(p,n));
    return command("iAPSendMessage",args);
}
static void routeCommand(const plist::Reader &p) {
    if(!routeOffered || !status->now || !events.c.on || !p.is(p.get(p.root(),"type"),"iAPSendMessage")) return;
    unsigned n=0;
    const u8 *data=p.bytes(p.get(p.get(p.root(),"params"),"data"),n);
    navigation.receive(data,n);
}
static void routeEvent(const Request &r) {
    if(!routeOffered || !ends(r.path,r.pathSize,"/command")) return;
    plist::Reader p;
    if(p.open(r.body,r.size)) routeCommand(p);
}
struct RouteData {
    S line=None;
    bool wanted=false;
    pairing::Cipher cipher;
    u8 box[32768],plain[49152];
    unsigned n=0,pn=0;
    void close() {
        if(wanted && line!=None) sock::close(line);
        line=None; n=pn=0; wanted=false; cipher.on=false;
    }
    void stop() { close(); navigation.fail(guidance::Link::StreamLost); }
    void prepare(const u8 *shared,const char *seed) {
        char salt[48]="DataStream-Salt";
        memcpy(salt+15,seed,plist::length(seed)+1);
        cipher.begin(shared,salt,"DataStream-Output-Encryption-Key","DataStream-Input-Encryption-Key");
        wanted=true; line=None; n=pn=0;
    }
    void read() {
        int got=sock::receive(line,box+n,sizeof box-n);
        if(got<=0) return stop();
        n+=(unsigned)got;
        if(!cipher.open(box,n,plain,pn,sizeof plain)) return stop();
        unsigned at=0;
        while(pn-at>=32) {
            unsigned k=guidance::number(plain+at);
            if(k<32 || k>8224) return stop();
            if(k>pn-at) break;
            if(!memcmp(plain+at+16,"comm",4)) navigation.receive(plain+at+32,k-32);
            at+=k;
        }
        pn-=at; memmove(plain,plain+at,pn);
    }
};
static RouteData routeData;
static void routeEnd() {
    routeData.close(); navigation.close(); routeOffered=false;
    if(shared::area) __atomic_store_n(&shared::area->routeRetry,0u,__ATOMIC_RELEASE);
    if(shared::area) __atomic_store_n(&shared::area->hudPermit,0u,__ATOMIC_RELEASE);
    if(shared::area) __atomic_store_n(&shared::area->guidance,0u,__ATOMIC_RELEASE);
}
static void routeTick(unsigned now) {
    const bool retry=__atomic_exchange_n(&shared::area->routeRetry,0u,__ATOMIC_ACQ_REL)!=0;
    if(routeOffered && status->now && events.line!=None && events.c.on &&
       (navigation.phase==guidance::Link::Off || (retry && navigation.retryable())))
        navigation.start(now,sendNavigation);
    const unsigned sample=navigation.sample(now);
    __atomic_store_n(&shared::area->guideAt,navigation.route.at,__ATOMIC_RELEASE);
    __atomic_store_n(&shared::area->guidance,sample,__ATOMIC_RELEASE);
}

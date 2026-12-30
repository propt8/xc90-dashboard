#pragma once
// Included in session, after the event writer. Reuse its authenticated command path.
// As in LIVI, iAP replies can arrive by command or on the phone's optional data stream.
static guidance::Link navigation;
static bool routeOffered, waitForStream;
static unsigned detectSeq, detectReply;
static void routeResponse(const Request &r) {
    // Match only the latest detection request, never a map or media reply.
    if(!detectSeq || !r.cseqSize || r.cseqSize>10 || r.pathSize!=3) return;
    unsigned seq=0;
    for(unsigned i=0;i<r.cseqSize;++i) {
        char c=r.cseqText[i];
        if(c<'0' || c>'9' || seq>(~0u-unsigned(c-'0'))/10) return;
        seq=seq*10+unsigned(c-'0');
    }
    if(seq!=detectSeq) return;
    detectSeq=0;
    detectReply=r.path[0]=='2' ? 1 : 2;
}
static bool sendNavigation(const u8 *p,unsigned n) {
    if(events.line==None || !events.c.on || !status->now) return false;
    w.clear();
    Node *args=w.dict();
    w.set(args,"data",w.data(p,n));
    if(!command("iAPSendMessage",args)) return false;
    if(n==6 && p[0]==255 && p[1]==85) detectSeq=events.cseq;
    return true;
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
static void routeStreamUp(S s) {
    routeData.line=s;
    waitForStream=false;
    // A return channel can appear after the last probe. Only reopen an
    // unanswered discovery, never interrupt a partial packet or a live link.
    if((navigation.error==guidance::Link::Silent ||
       (navigation.phase==guidance::Link::Detect && navigation.tries>=6)) && !navigation.have)
        navigation.close();
}
static void routeEnd(bool streamOnly) {
    routeData.close(); navigation.close();
    if(!streamOnly) routeOffered=false;
    waitForStream=streamOnly;
    detectSeq=detectReply=0;
    if(shared::area) __atomic_store_n(&shared::area->routeRetry,0u,__ATOMIC_RELEASE);
    if(shared::area) __atomic_store_n(&shared::area->hudPermit,0u,__ATOMIC_RELEASE);
    if(shared::area) __atomic_store_n(&shared::area->guidance,0u,__ATOMIC_RELEASE);
}
static void routeTick(unsigned now) {
    const unsigned request=__atomic_exchange_n(&shared::area->routeRetry,0u,__ATOMIC_ACQ_REL);
    const bool retry=request==1 || (request==2 && navigation.error==guidance::Link::Silent &&
                                      !navigation.have && detectReply!=2);
    if(routeOffered && !waitForStream && status->now && events.line!=None && events.c.on &&
       (navigation.phase==guidance::Link::Off || (retry && navigation.retryable()))) {
        detectSeq=detectReply=0;
        navigation.start(now,sendNavigation);
    }
    unsigned sample=navigation.sample(now);
    // Only H01 uses the otherwise unused direction nibble for transport status.
    if(navigation.error==guidance::Link::Silent) {
        const unsigned stream=!routeData.wanted ? 0 : routeData.line==None ? 1 : 2;
        sample|=(stream|(detectReply<<2))<<4;
    }
    __atomic_store_n(&shared::area->guideAt,navigation.route.at,__ATOMIC_RELEASE);
    __atomic_store_n(&shared::area->guidance,sample,__ATOMIC_RELEASE);
}

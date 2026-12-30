#pragma once
#include "guidance.h"
// iAP2 over the authenticated CarPlay event connection. The USB accessory may already own
// this service, so negotiate only when offered and never restart or take over the USB link.
namespace guidance {
struct Link {
    using Write=bool(*)(const Byte*,U);
    Write write=nullptr;
    Route route;
    enum Phase { Off, Detect, Sync, Open, Ready, Failed } phase=Off;
    // Only unanswered discovery and sync are safe to restart in this session.
    enum Error : U { None=0, Silent, NoSync, SetupTimeout, BadPacket, Refused, SendError, StreamLost, BadRoute } error=None;
    U lastTry=0,tries=0;
    bool peerSync=false,oursAcked=false;
    bool identified=false,accepted=false,certSent=false,proofSent=false;
    Byte incoming[8192],control[8192],packet[2080],body[2080];
    Byte sent=0,seen=0;
    U have=0,used=0,n=0,started=0,limit=2048;
    static U checksum(const Byte *p,U count) {
        U x=0;
        while(count--) x-=*p++;
        return x&255;
    }
    static void put(Byte *p,U v) { p[0]=Byte(v>>8); p[1]=Byte(v); }
    void close() {
        error=None; peerSync=oursAcked=false; tries=0;
        phase=Off; have=used=sent=seen=0; limit=2048;
        identified=accepted=certSent=proofSent=false;
        route.reset(Waiting);
    }
    void fail(Error why=BadPacket) {
        if(phase==Failed) return;
        error=why; phase=Failed; route.discard();
    }
    bool retryable() const { return phase==Failed && (error==Silent || error==NoSync); }
    void attempt(U now) {
        lastTry=now; ++tries;
        if(phase==Detect) {
            static const Byte detect[]={255,85,2,0,238,16};
            if(!write(detect,sizeof detect)) fail(SendError);
        } else if(phase==Sync) {
            static const Byte syn[]={1,4,0x10,0,5,220,0,100,5,2,10,0,2};
            send(128,0,syn,sizeof syn);
        }
    }
    void start(U now,Write sink) {
        close(); started=now; write=sink; phase=Detect;
        attempt(now);
    }
    U sample(U now) {
        if(phase==Off) return Unavailable;
        if(phase==Ready) {
            const U value=route.sample(now);
            return value==Invalid ? Invalid|(BadRoute<<8) : value;
        }
        if(phase!=Failed && now-started>=12000)
            fail(phase==Detect ? Silent : phase==Sync ? NoSync : SetupTimeout);
        if((phase==Detect || phase==Sync) && tries<6 && !have &&
           now-lastTry>=(phase==Detect?1000u:500u)) attempt(now);
        return phase==Failed ? Invalid|(error<<8) : Negotiating;
    }
    void send(U flags,U session,const Byte *p=nullptr,U size=0) {
        if(phase==Failed) return;
        const U len=size ? size+10 : 9;
        if(len>sizeof packet || size>limit) return fail();
        packet[0]=255; packet[1]=90; put(packet+2,len); packet[4]=Byte(flags);
        packet[5]=sent; packet[6]=seen; packet[7]=Byte(session);
        packet[8]=Byte(checksum(packet,8));
        if(size) { memcpy(packet+9,p,size); packet[len-1]=Byte(checksum(p,size)); }
        if(!write(packet,len)) fail(SendError);
    }
    void message(U id) { body[0]=body[1]=64; put(body+4,id); n=6; }
    void field(U id,const void *p,U size) {
        if(n>sizeof body-4 || size>sizeof body-n-4) return fail();
        put(body+n,size+4); put(body+n+2,id);
        if(size) memcpy(body+n+4,p,size);
        n+=4+size;
    }
    void finish() {
        put(body+2,n);
        for(U i=0;i<n && phase!=Failed;i+=limit) {
            ++sent; send(64,10,body+i,n-i<limit?n-i:limit);
        }
    }
    void identify() {
        static const Byte tx[]={0x52,0,0x52,3},rx[]={0x52,1,0x52,2};
        static const Byte display[]={0,6,0,0,0,0, 0,8,0,1,'H','U','D',0, 0,6,0,6,0,16};
        static const Byte zero[]={0,0};
        message(0x1d01);
        field(0,"XC90 CarPlay",13); field(1,"XC90",5); field(2,"SensusPlay",11);
        field(3,"0123456",8); field(4,"1.0",4); field(5,"1.0",4);
        field(6,tx,sizeof tx); field(7,rx,sizeof rx); field(8,zero,1); field(9,zero,2);
        field(12,"en",3); field(13,"en",3); field(30,display,sizeof display);
        finish();
    }
    void dispatch(const Byte *p,U size) {
        const U id=word(p+4);
        if(phase==Ready) {
            if(id==0x5201 || id==0x5202) route.update(id,p+6,size-6,GetTickCount());
            else if(id==0xaa04 || id==0x1d03 || id==0x1d00) fail(Refused);
            return;
        }
        // Use the car's existing platform provider for the standard accessory exchange.
        if(id==0x1d00 && !identified) identify();
        else if(id==0x1d02) identified=true;
        else if(id==0x1d03 || id==0xaa04) return fail(Refused);
        else if(id==0xaa00 && !certSent) {
            const Byte *cert=nullptr;
            const U len=pairing::certificate(cert);
            if(!cert || !len || len>sizeof body-10) return fail();
            certSent=true;
            message(0xaa01); field(0,cert,len); finish();
        } else if(id==0xaa02 && certSent && !proofSent) {
            if(size!=30 || word(p+6)!=24 || word(p+8)!=0) return fail();
            Byte proof[512];
            const U len=pairing::sign(p+10,proof,sizeof proof);
            if(!len || len>sizeof proof) return fail();
            proofSent=true; message(0xaa03); field(0,proof,len); finish();
        } else if(id==0xaa05 && proofSent) accepted=true;
        if(phase==Open && identified && accepted) {
            phase=Ready; message(0x5200);
            // Ask whether the source supports route guidance, without requesting a name.
            field(2,nullptr,0); finish();
        }
    }
    void receive(const Byte *data,U length) {
        // A late reply on this same authenticated connection can finish
        // detection. Never revive sync failures, refusals or a closed link.
        if(phase==Off || (phase==Failed && error!=Silent)) return;
        if(phase==Failed) {
            phase=Detect; started=GetTickCount(); error=None; route.reset(Waiting);
        }
        if(!data || !length || length>sizeof incoming-have) return fail();
        memcpy(incoming+have,data,length); have+=length;
        static const Byte detect[]={255,85,2,0,238,16};
        if(phase==Detect) {
            if(have<sizeof detect) return;
            if(memcmp(incoming,detect,sizeof detect)) return fail();
            have-=sizeof detect; memmove(incoming,incoming+sizeof detect,have);
            phase=Sync; tries=0; started=GetTickCount(); attempt(started);
        }
        U at=0;
        // A delayed response to a previous probe can precede the sync frame.
        while(phase==Sync && have-at>=sizeof detect && !memcmp(incoming+at,detect,sizeof detect))
            at+=sizeof detect;
        while(have-at>=9 && phase!=Failed) {
            const Byte *p=incoming+at;
            U len=word(p+2);
            if(word(p)!=0xff5a || len<9 || len==10 || len>4096 || checksum(p,9)) return fail();
            if(have-at<len) break;
            at+=len;
            if((p[4]&16) || (len>9 && checksum(p+9,len-9))) return fail();
            if(phase==Sync) {
                // The peer can acknowledge our SYN separately from its own.
                if(p[7] || !(p[4]&192) || (p[4]&63)) return fail();
                if(p[4]&64) {
                    if(p[6]!=sent) return fail();
                    oursAcked=true;
                }
                if(p[4]&128) {
                    if(len<20 || p[9]!=1 || word(p+11)<522) return fail();
                    seen=p[5]; limit=word(p+11)-10; if(limit>2048) limit=2048;
                    peerSync=true; send(64,0);
                } else if(len!=9) return fail();
                if(phase==Sync && peerSync && oursAcked) { phase=Open; started=GetTickCount(); }
                continue;
            }
            if(len==9) continue;
            if(p[5]==seen) { send(64,0); continue; }
            if(Byte(seen+1)!=p[5] || p[7]!=10 || (p[4]&0xa0)) return fail();
            seen=p[5]; send(64,0);
            if(phase==Failed || len-10>sizeof control-used) return fail();
            memcpy(control+used,p+9,len-10); used+=len-10;
            U done=0;
            while(used-done>=6 && phase!=Failed) {
                U k=word(control+done+2);
                if(word(control+done)!=0x4040 || k<6 || k>sizeof control) return fail();
                if(used-done<k) break;
                dispatch(control+done,k); done+=k;
            }
            used-=done; memmove(control,control+done,used);
        }
        have-=at; memmove(incoming,incoming+at,have);
    }
};
}

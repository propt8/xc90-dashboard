#pragma once
// iAP2 route guidance only. No strings, coordinates, destinations or raw messages leave this reader.
// Field definitions: LIVI iap2-csm route_guidance.rs and livi-core projection/nav_text.rs.
namespace guidance {
using Byte=unsigned char;
using U=unsigned;
inline U word(const Byte *b) { return U(b[0])<<8|b[1]; }
inline U number(const Byte *b) { return word(b)<<16|word(b+2); }
enum : U { Unavailable=0, Negotiating, Waiting, Incomplete, Unsupported, Expired, Live, Invalid, NoRoute, MaxAge=4000 };
enum : U { Unknown=65535 };
// Only directions for which there is a matching Sensus glyph. Never turn a U-turn into a left/right.
inline U direction(U kind) {
    switch(kind) {
    case 1:return 12;
    case 2:return 4;
    case 3:return 0;
    case 47:return 10;
    case 48:return 6;
    case 49:return 14;
    case 50:return 2;
    default:return Unknown;
    }
}
// Single-word snapshot. Zero is unavailable. Direction zero is a valid straight arrow.
struct Route {
    struct Turn { U index,kind; };
    Turn turns[16]{};
    U used=0,slot=0,index=Unknown,meters=Unknown,at=0,state=Waiting;
    bool active=false;
    void reset(U reason) { used=slot=0; index=meters=Unknown; active=false; state=reason; }
    void discard() { reset(Invalid); }
    U find(U i) const {
        for(U j=0;j<used;j++) if(turns[j].index==i) return j;
        return Unknown;
    }
    void update(U id,const Byte *p,U n,U now) {
        const bool route=id==0x5201;
        if(!route && id!=0x5202) return;
        U next=Unknown,kind=Unknown,dist=Unknown,phase=Unknown,seen=0;
        bool clear=false;
        while(n) {
            if(n<4) return discard();
            const U len=word(p),tag=word(p+2);
            if(len<4 || len>n) return discard();
            const Byte *v=p+4;
            n-=len; p+=len;
            if(tag>21) continue;
            const U bit=1u<<tag;
            // Junction angles are repeatable.
            if(seen&bit && (route || tag!=10)) return discard();
            seen|=bit;
            if(tag==0) { if(len!=6 || word(v)!=0) return discard(); }
            if(route) {
                if(tag==1) { if(len!=5) return discard(); phase=*v; }
                if(tag==10) { if(len!=8) return discard(); dist=number(v); }
                if(tag==13) {
                    if(len%2) return discard();
                    if(len>4) next=word(v);
                }
                if(tag==20) { if(len!=5) return discard(); clear=!*v; }
            } else {
                if(tag==1) { if(len!=6) return discard(); next=word(v); }
                if(tag==3) { if(len!=5) return discard(); kind=*v; }
            }
        }
        if(!route) {
            if(next==Unknown || kind==Unknown) return discard();
            U i=find(next);
            if(i==Unknown) {
                if(used<16) i=used++;
                else { i=slot++%16; if(turns[i].index==index) i=slot++%16; }
            } else if(turns[i].kind!=kind && next==index) meters=Unknown;
            turns[i]={next,kind};
            return;
        }
        if(clear || (phase!=Unknown && phase!=1)) return reset(phase==0 ? NoRoute : Unsupported);
        if(phase==1) active=true;
        if(!active) return;
        if(seen&(1u<<13)) {
            if(index!=next) meters=Unknown;
            index=next;
            if(index==Unknown) return reset(NoRoute);
        }
        if(seen&(1u<<10)) {
            meters=index!=Unknown && dist<Unknown ? dist : Unknown;
            at=now;
        }
        state=Incomplete;
    }
    U sample(U now) {
        if(!active) return state;
        if(meters==Unknown || index==Unknown) return Incomplete;
        if(now-at>=MaxAge) { reset(Expired); return Expired; }
        U i=find(index);
        if(i==Unknown) return Incomplete;
        const U glyph=direction(turns[i].kind);
        if(glyph==Unknown) return Unsupported;
        return (meters<<8)|(glyph<<4)|Live;
    }
};
}

#pragma once
// Just enough H.264 (Annex B) to find a starting point and the picture size.
namespace projection {
struct Nals { unsigned mask,config; };       // types seen, bytes of leading SPS/PPS
inline Nals inspect(const unsigned char *p,unsigned n) {
    Nals r={0,0};
    bool leading=true;
    for(unsigned i=0;i+3<n;i++) {
        if(p[i] || p[i+1] || p[i+2]!=1) continue;
        unsigned type=p[i+3]&31;
        if(leading && type!=7 && type!=8 && type!=9) { leading=false; r.config=i && !p[i-1] ? i-1 : i; }
        r.mask|=1u<<type;
        if(type==1 || type==5) break;         // the picture itself needs no search
        i+=3;
    }
    if(leading) r.config=n;
    return r;
}
// The factory program puts the length of each part in front of it, four bytes,
// highest first. The decoder wants a start code there, which is as long. n may
// be only the beginning of a picture of the given size. False: neither format.
inline bool startCodes(unsigned char *p,unsigned n,unsigned size) {
    if(n<5) return false;
    // Lengths come first: 256 to 511 bytes look like a short start code. Only a
    // chain that ends exactly with the picture counts, before anything is changed.
    for(int change=0;change<2;change++) {
        unsigned at=0;
        while(at+4<=n) {
            const unsigned length=(unsigned(p[at])<<24)|(unsigned(p[at+1])<<16)|(unsigned(p[at+2])<<8)|p[at+3];
            if(!length || length>size-at-4) return !p[0] && !p[1] && (p[2]==1 || (!p[2] && p[3]==1));
            if(change) { p[at]=p[at+1]=p[at+2]=0; p[at+3]=1; }
            at+=4+length;
        }
        if(n==size && at!=size) return !p[0] && !p[1] && (p[2]==1 || (!p[2] && p[3]==1));
    }
    return true;
}
enum : unsigned { NalSlice=1u<<1, NalKey=1u<<5, NalSps=1u<<7, NalPps=1u<<8 };

class Bits {
public:
    Bits(const unsigned char *d,unsigned n) : p(d),size(n) {}
    unsigned bit() {
        if(at>=size) { bad=true; return 0; }
        if(!shift && zeros>=2 && p[at]==3) { zeros=0; if(++at>=size) { bad=true; return 0; } }
        unsigned v=(p[at]>>(7-shift))&1;
        if(++shift==8) { shift=0; zeros=p[at]?0:zeros+1; ++at; }
        return v;
    }
    unsigned read(unsigned n) { unsigned v=0; while(n--) v=v*2+bit(); return v; }
    unsigned ue() {
        unsigned n=0;
        while(!bad && !bit()) if(++n>31) { bad=true; return 0; }
        return n ? (1u<<n)-1+read(n) : 0;
    }
    int se() { unsigned v=ue(); return v&1 ? (int)(v/2+1) : -(int)(v/2); }
    bool bad=false;
private:
    const unsigned char *p;
    unsigned size,at=0,shift=0,zeros=0;
};
struct Size { int w,h; };
// Finds the first SPS and returns its cropped size, or zero.
inline Size pictureSize(const unsigned char *p,unsigned n) {
    unsigned i=0;
    for(;;i++) {
        if(i+4>=n) return {0,0};
        if(!p[i] && !p[i+1] && p[i+2]==1 && (p[i+3]&31)==7) break;
    }
    Bits b(p+i+4,n-i-4);
    unsigned profile=b.read(8),chroma=1;
    b.read(16); b.ue();
    if(profile==100 || profile==110 || profile==122 || profile==244 || profile==44 ||
       profile==83 || profile==86 || profile==118 || profile==128) {
        chroma=b.ue();
        if(chroma==3) b.bit();
        b.ue(); b.ue(); b.bit();
        if(b.bit()) for(unsigned k=0;k<(chroma==3?12u:8u) && !b.bad;k++) if(b.bit()) {
            int last=8,next=8;
            for(unsigned j=0;j<(k<6?16u:64u) && !b.bad;j++) {
                if(next) next=(last+b.se()+256)%256;
                if(next) last=next;
            }
        }
    }
    b.ue();
    unsigned order=b.ue();
    if(order==0) b.ue();
    else if(order==1) {
        b.bit(); b.se(); b.se();
        unsigned cycle=b.ue();
        while(cycle-- && !b.bad) b.se();
    }
    b.ue(); b.bit();
    unsigned w=(b.ue()+1)*16,rows=b.ue()+1,frame=b.bit(),h=rows*16*(2-frame);
    if(!frame) b.bit();
    b.bit();
    if(b.bit()) {
        unsigned x=chroma==1||chroma==2?2:1,y=(chroma==1?2:1)*(2-frame);
        unsigned l=b.ue(),r=b.ue(),t=b.ue(),d=b.ue();
        if((l+r)*x>=w || (t+d)*y>=h) return {0,0};
        w-=(l+r)*x; h-=(t+d)*y;
    }
    if(b.bad || w>4096 || h>4096) return {0,0};
    return {(int)w,(int)h};
}
}

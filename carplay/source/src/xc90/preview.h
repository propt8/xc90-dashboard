#pragma once
namespace xc90 {
// Main GL thread -> driver display. One NV12 frame, never a playback queue.
// Only the top of the projection can contain the turn panel. Selection and
// scaling stay on the cluster thread, away from the touchscreen renderer.
struct Preview {
    enum : unsigned { Width=748,Height=320,Bytes=Width*Height*3/2,MaxAge=1500 };
    unsigned state,stamp,epoch,ticket;
    alignas(8) unsigned char pixels[Bytes];
    unsigned generation() const { return __atomic_load_n(&epoch,__ATOMIC_ACQUIRE); }
    bool enabled() const { return generation()&1u; }
    void start() { __atomic_fetch_or(&epoch,1u,__ATOMIC_ACQ_REL); }
    void stop() {
        unsigned e=generation();
        if(e&1u) __atomic_compare_exchange_n(&epoch,&e,e+1,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
    }
    bool take(unsigned from,unsigned to) {
        return __atomic_compare_exchange_n(&state,&from,to,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
    }
    void publish(const unsigned char *p,unsigned w,unsigned h,unsigned now,const unsigned char *uv=nullptr,unsigned stride=0) {
        const unsigned e=generation();
        if(!(e&1u) || (w!=Width && w!=912) || h!=808 || (!take(0,1) && !take(2,1))) return;
        // Transfer luma and chroma without scaling or copying the dock.
        if(!uv) { stride=w; uv=p+w*h; }
        if(stride==Width) {
            memcpy(pixels,p,Width*Height);
            memcpy(pixels+Width*Height,uv,Width*Height/2);
        } else {
            // Live tile capable phones may still encode a padded canvas in full view.
            for(unsigned y=0;y<Height;++y) memcpy(pixels+y*Width,p+y*stride,Width);
            for(unsigned y=0;y<Height/2;++y) memcpy(pixels+(Height+y)*Width,uv+y*stride,Width);
        }
        stamp=now; ticket=e;
        __atomic_store_n(&state,2u,__ATOMIC_RELEASE);
    }
    bool valid(unsigned now) const { return (ticket&1u) && generation()==ticket && now-stamp<MaxAge; }
    struct Colour { int y,u,v; };
    Colour at(unsigned x,unsigned y) const {
        const auto *c=pixels+Width*Height+(y/2)*Width+(x&~1u);
        return {pixels[y*Width+x],c[0],c[1]};
    }
    static bool near(Colour a,Colour b) {
        const int y=a.y-b.y,u=a.u-b.u,v=a.v-b.v;
        return y>=-18 && y<=18 && u>=-16 && u<=16 && v>=-16 && v<=16;
    }
    // Locate the upper-left banner by its uniform background, not by reading
    // or rebuilding the route. No stored templates, strings or street names.
    struct Card { unsigned x,y,w,h; };
    bool find(Card &card) const {
        Colour bg{};
        unsigned votes=0;
        for(unsigned y=30;y<=74;y+=4) for(unsigned x=36;x<212;x+=6) {
            Colour c=at(x,y);
            if(!votes) { bg=c; votes=1; }
            else if(near(bg,c)) ++votes;
            else --votes;
        }
        if(!votes || bg.y>174) return false;
        auto column=[&](unsigned x) {
            unsigned n=0;
            for(unsigned y=32;y<80;y+=2) n+=near(bg,at(x,y));
            return n>=8;
        };
        unsigned left=0,right=0;
        for(unsigned x=0;x<=40;x+=2) if(column(x)) { left=x; break; }
        if(!column(left)) return false;
        // Tolerate a vertical stroke of text. Search back from the first
        // sustained break in the card, keeping the complete street line.
        unsigned gap=0;
        for(unsigned x=200;x<540;x+=2) {
            gap=column(x)?0:gap+2;
            if(gap==24) { right=x+2-gap; break; }
        }
        if(right<left+210 || right>left+496) return false;
        auto row=[&](unsigned y) {
            unsigned n=0,ink=0;
            for(unsigned i=1;i<=32;++i) {
                Colour c=at(left+(right-left)*i/33,y);
                n+=near(bg,c);
                ink+=c.y>bg.y+44 && c.y>172;
            }
            return n>=12 || (n>=4 && n+ink>=28);
        };
        unsigned top=0,bottom=0;
        for(unsigned y=0;y<=36;y+=2) if(row(y)) { top=y; break; }
        if(!row(top)) return false;
        gap=0;
        for(unsigned y=top+72;y<Height;y+=2) {
            gap=row(y)?0:gap+2;
            if(gap==8) { bottom=y+2-gap; break; }
        }
        if(bottom<top+80 || bottom>top+284) return false;
        // Demand bright foreground in both the symbol and instruction areas.
        unsigned symbol=0,text=0,background=0,total=0;
        for(unsigned y=top+8;y<bottom-6;y+=3) for(unsigned x=left+8;x<right-8;x+=3) {
            Colour c=at(x,y);
            ++total;
            background+=near(bg,c);
            if(c.y>bg.y+44 && c.y>172) {
                if(x<left+(right-left)/3) ++symbol;
                else ++text;
            }
        }
        if(background*2<total || symbol<14 || text<22) return false;
        card={left,top,right-left,bottom-top};
        return true;
    }
    // Enlarge a single turn inside the 464 x 380 gauge opening. Clear the
    // full plane between sizes. Interpolate luma for letters, keep UV pairs.
    bool fit(unsigned char *dst) const {
        Card c{};
        if(!find(c)) return false;
        unsigned wide=464,high=(wide*c.h/c.w)&~1u;
        if(high>380) { high=380; wide=(high*c.w/c.h)&~1u; }
        const unsigned left=(320-wide/2)&~1u,top=(224-high/2)&~1u;
        memset(dst,0,640*480);
        memset(dst+640*480,128,640*240);
        unsigned short xs[464];
        for(unsigned i=0;i<wide;++i) xs[i]=(i*(c.w-1)*64)/(wide-1);
        for(unsigned j=0;j<high;++j) {
            const unsigned fy=j*(c.h-1)*64/(high-1),y=fy>>6,b=fy&63;
            const auto *r=pixels+(c.y+y)*Width+c.x;
            const auto *s=y+1<c.h ? r+Width : r;
            auto *out=dst+(top+j)*640+left;
            for(unsigned i=0;i<wide;++i) {
                unsigned x=xs[i]>>6,a=xs[i]&63,k=x+1<c.w ? x+1 : x;
                unsigned p=r[x]*(64-a)+r[k]*a,q=s[x]*(64-a)+s[k]*a;
                out[i]=(p*(64-b)+q*b+2048)>>12;
            }
            if(j&1) continue;
            const auto *uv=pixels+Width*Height+((c.y+y)/2)*Width+c.x;
            out=dst+640*480+((top+j)/2)*640+left;
            for(unsigned i=0;i<wide;i+=2) {
                unsigned x=(xs[i]>>6)&~1u;
                out[i]=uv[x]; out[i+1]=uv[x+1];
            }
        }
        return true;
    }
    bool ready() const { return __atomic_load_n(&state,__ATOMIC_ACQUIRE)==2; }
    void done() { __atomic_store_n(&state,0u,__ATOMIC_RELEASE); }
};
}

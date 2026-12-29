#pragma once
// The little of DNS that it takes to ask a phone for its CarPlay service, and to read what it says.
namespace dns {
using u8=unsigned char; using U=unsigned;
struct Found { char name[256]; U port; };                 // name: of the service; port 0: it was not told
static U question(u8 *to,U room,const char *name,U kind) {
    U n=0; while(name[n]) n++;
    if(n>250 || n+18>room) return 0;
    memset(to,0,12); to[1]=1; to[5]=1;                    // one question; the answer comes back to our port
    U at=12,from=0;
    for(U i=0;i<=n;i++) if(i==n || name[i]=='.') { if(i==from || i-from>63) return 0; to[at++]=(u8)(i-from); memcpy(to+at,name+from,i-from); at+=i-from; from=i+1; }
    to[at++]=0; to[at++]=0; to[at++]=(u8)kind; to[at++]=0; to[at++]=1;
    return at;
}
// The name at `at`, which is moved behind it. False: broken, or too long for us.
static bool name(const u8 *p,U n,U &at,char out[256]) {
    U i=at,o=0,jumps=0; bool moved=false;
    for(;;) {
        if(i>=n) return false;
        const U k=p[i];
        if(k>=0xc0) { if(i+1>=n || ++jumps>16) return false; if(!moved) at=i+2; moved=true; i=(k&63)<<8|p[i+1]; continue; }
        if(k>63) return false;
        ++i;
        if(!k) break;
        if(i+k>n || o+k+1>254) return false;
        if(o) out[o++]='.';
        memcpy(out+o,p+i,k); o+=k; i+=k;
    }
    out[o]=0;
    if(!moved) at=i;
    return true;
}
static bool service(const char *s) {
    static const char end[]="_carplay-ctrl._tcp.local";
    U n=0; while(s[n]) n++;
    const U k=sizeof end-1;
    return n>k+1 && s[n-k-1]=='.' && !memcmp(s+n-k,end,k);
}
static bool read(const u8 *p,U n,Found &f) {
    static char s[256];
    f.name[0]=0; f.port=0;
    if(n<12 || !(p[2]&0x80)) return false;
    U at=12,count=0;
    for(U q=p[4]<<8|p[5];q;q--) { if(!name(p,n,at,s) || at+4>n) return false; at+=4; }
    for(int i=6;i<12;i+=2) count+=p[i]<<8|p[i+1];
    for(;count;count--) {
        if(!name(p,n,at,s) || at+10>n) break;
        const U kind=p[at]<<8|p[at+1],size=p[at+8]<<8|p[at+9],data=at+10;
        const bool alive=p[at+4]|p[at+5]|p[at+6]|p[at+7];
        if(data+size>n) break;
        if(kind==12 && alive && !f.name[0]) { U to=data; static char target[256]; if(name(p,n,to,target) && service(target)) memcpy(f.name,target,sizeof target); }
        if(kind==33 && alive && size>=7 && service(s)) { memcpy(f.name,s,sizeof s); f.port=p[data+4]<<8|p[data+5]; }
        at=data+size;
    }
    return f.name[0]!=0;
}
}

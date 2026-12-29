#pragma once
// Pairing with the iPhone and proving with the Apple chip that this is a car. After LIVI
// (pair_setup.rs, pair_verify.rs, auth_setup.rs, tlv8.rs, control_cipher.rs).
#include "crypto.h"
namespace pairing {
// Given by the platform: small files of the app, and the chip.
bool load(const char *name,void *to,unsigned n);
void save(const char *name,const void *from,unsigned n);
unsigned certificate(const u8 *&at);                      // its size, 0: the chip is silent
unsigned sign(const u8 digest[20],u8 *to,unsigned room);  // the size of the signature

struct Me { unsigned magic; u8 seed[32],pk[32]; char id[40]; u8 mac[6]; };
struct Phone { char id[64]; unsigned idSize; u8 pk[32]; };
struct Phones { unsigned magic,count; Phone p[4]; };
static Me me;
static Phones phones;
static void hex(char *to,const u8 *b,unsigned n) { const char *h="0123456789abcdef"; for(unsigned i=0;i<n;i++) { *to++=h[b[i]>>4]; *to++=h[b[i]&15]; } *to=0; }
// The car's own long-term key and names, made once.
static bool begin() {
    if(!load("phones.bin",&phones,sizeof phones) || phones.magic!=0x31485043 || phones.count>4) { memset(&phones,0,sizeof phones); phones.magic=0x31485043; }
    if(load("identity.bin",&me,sizeof me) && me.magic==0x31444943) return true;
    u8 r[22];
    if(!cr_random(me.seed,32) || !cr_random(r,22)) return false;
    me.magic=0x31444943;
    cr_ed_public(me.pk,me.seed);
    r[6]=(r[6]&15)|0x40; r[8]=(r[8]&63)|0x80;
    char all[33];
    hex(all,r,16);
    unsigned o=0;
    for(unsigned i=0;i<32;i++) { if(i==8 || i==12 || i==16 || i==20) me.id[o++]='-'; me.id[o++]=all[i]; }
    me.id[o]=0;
    memcpy(me.mac,r+16,6);
    me.mac[0]=(me.mac[0]&0xfc)|2;
    save("identity.bin",&me,sizeof me);
    return true;
}
enum Tag : u8 { Identifier=1, Salt=2, PublicKey=3, Proof=4, Sealed=5, State=6, Error=7, Signature=10 };
struct Item { const u8 *p; unsigned n; };
// One field, put together from its pieces of 255 bytes at most. 0: it is not there or too long.
static unsigned field(const u8 *b,unsigned n,u8 tag,u8 *to,unsigned room) {
    unsigned got=0; bool on=false;
    for(unsigned at=0;at+2<=n;) {
        const unsigned size=b[at+1];
        if(at+2+size>n) return 0;
        if(b[at]==tag) { if(got+size>room) return 0; memcpy(to+got,b+at+2,size); got+=size; on=true; if(size<255) return got; }
        else if(on) return got;
        at+=2+size;
    }
    return got;
}
struct Out {
    u8 *b; unsigned n;
    void put(u8 tag,const void *p,unsigned size) {
        const u8 *s=(const u8*)p;
        do { const unsigned k=size<255?size:255; b[n++]=tag; b[n++]=(u8)k; memcpy(b+n,s,k); n+=k; s+=k; size-=k; } while(size);
    }
    void put(u8 tag,u8 v) { put(tag,&v,1); }
};
static unsigned refuse(Out o,u8 state) { o.put(State,state); o.put(Error,2); return o.n; }
static void derive(u8 out[32],const u8 *key,unsigned n,const char *salt,const char *info) { cr_hkdf(out,key,n,salt,plist::length(salt),info); }
static const u8 *label(const char *s) { return (const u8*)s; }
enum { Room=1024 };                                       // of an answer

struct Setup {
    cr_srp srp; u8 key[64]; bool open;
    unsigned handle(const u8 *b,unsigned n,u8 *to,bool &paired) {
        static u8 a[512],box[512];
        u8 state=0,proof[64],enc[32],sk[32],pk[32],sig[64];
        char id[64];
        Out o={to,0};
        field(b,n,State,&state,1);
        if(state==1) {
            open=false;
            if(!cr_srp_start(&srp,"Pair-Setup","3939")) return refuse(o,2);
            o.put(State,2); o.put(PublicKey,srp.pub,384); o.put(Salt,srp.salt,16);
            return o.n;
        }
        if(state==3) {
            u8 answer[64];
            const unsigned an=field(b,n,PublicKey,a,sizeof a),pn=field(b,n,Proof,proof,64);
            if(!cr_srp_verify(&srp,"Pair-Setup",a,an,proof,pn,key,answer)) return refuse(o,4);
            open=true;
            o.put(State,4); o.put(Proof,answer,64);
            return o.n;
        }
        if(state!=5 || !open) return refuse(o,state==5?6:state);
        unsigned bn=field(b,n,Sealed,box,sizeof box);
        derive(enc,key,64,"Pair-Setup-Encrypt-Salt","Pair-Setup-Encrypt-Info");
        if(bn<16 || !cr_open(enc,label("PS-Msg05"),0,0,box,bn-16,box+bn-16)) return refuse(o,5);
        bn-=16;
        const unsigned in=field(box,bn,Identifier,(u8*)id,sizeof id);
        if(!in || field(box,bn,PublicKey,pk,32)!=32 || field(box,bn,Signature,sig,64)!=64) return refuse(o,6);
        derive(sk,key,64,"Pair-Setup-Controller-Sign-Salt","Pair-Setup-Controller-Sign-Info");
        const cr_part said[3]={{sk,32},{id,in},{pk,32}};
        if(!cr_ed_verify(sig,said,3,pk)) return refuse(o,6);
        unsigned i=0;
        while(i<phones.count && !(phones.p[i].idSize==in && !memcmp(phones.p[i].id,id,in))) i++;
        if(i==4) { memmove(phones.p,phones.p+1,3*sizeof(Phone)); i=3; }
        memcpy(phones.p[i].id,id,in); phones.p[i].idSize=in; memcpy(phones.p[i].pk,pk,32);
        if(phones.count<i+1) phones.count=i+1;
        save("phones.bin",&phones,sizeof phones);
        const unsigned mine=plist::length(me.id);
        derive(sk,key,64,"Pair-Setup-Accessory-Sign-Salt","Pair-Setup-Accessory-Sign-Info");
        const cr_part say[3]={{sk,32},{me.id,mine},{me.pk,32}};
        cr_ed_sign(sig,say,3,me.seed,me.pk);
        Out s={box,0};
        s.put(Identifier,me.id,mine); s.put(PublicKey,me.pk,32); s.put(Signature,sig,64);
        cr_seal(enc,label("PS-Msg06"),0,0,box,s.n,box+s.n);
        o.put(State,6); o.put(Sealed,box,s.n+16);
        paired=true;
        return o.n;
    }
};
struct Verify {
    u8 mine[32],theirs[32],shared[32],enc[32]; bool open;
    unsigned handle(const u8 *b,unsigned n,u8 *to,bool &good) {
        u8 state=0,box[256],sig[64];
        char id[64];
        Out o={to,0};
        field(b,n,State,&state,1);
        if(state==1) {
            u8 secret[32];
            open=false;
            if(field(b,n,PublicKey,theirs,32)!=32) return refuse(o,2);
            if(!cr_random(secret,32)) return refuse(o,2);
            cr_x_public(mine,secret);
            if(!cr_x_shared(shared,secret,theirs)) return refuse(o,1);
            derive(enc,shared,32,"Pair-Verify-Encrypt-Salt","Pair-Verify-Encrypt-Info");
            const unsigned size=plist::length(me.id);
            const cr_part say[3]={{mine,32},{me.id,size},{theirs,32}};
            cr_ed_sign(sig,say,3,me.seed,me.pk);
            Out s={box,0};
            s.put(Identifier,me.id,size); s.put(Signature,sig,64);
            cr_seal(enc,label("PV-Msg02"),0,0,box,s.n,box+s.n);
            o.put(State,2); o.put(PublicKey,mine,32); o.put(Sealed,box,s.n+16);
            open=true;
            return o.n;
        }
        if(state!=3 || !open) return refuse(o,state==3?4:state);
        unsigned bn=field(b,n,Sealed,box,sizeof box);
        if(bn<16 || !cr_open(enc,label("PV-Msg03"),0,0,box,bn-16,box+bn-16)) return refuse(o,3);
        bn-=16;
        const unsigned in=field(box,bn,Identifier,(u8*)id,sizeof id);
        if(!in || field(box,bn,Signature,sig,64)!=64) return refuse(o,4);
        for(unsigned i=0;i<phones.count;i++) {
            const Phone &p=phones.p[i];
            const cr_part said[3]={{theirs,32},{id,in},{mine,32}};
            if(p.idSize!=in || memcmp(p.id,id,in) || !cr_ed_verify(sig,said,3,p.pk)) continue;
            o.put(State,4);
            good=true;
            return o.n;
        }
        return refuse(o,4);
    }
};
// The chip signs both keys, and the phone checks its certificate. 0: it cannot be done.
static unsigned prove(const u8 *b,unsigned n,u8 *to,unsigned room) {
    u8 secret[32],shared[32],digest[20],key[20],iv[20],signature[256];
    const u8 *cert=0;
    if(n!=33 || b[0]!=1 || !cr_random(secret,32)) return 0;
    cr_x_public(to,secret);
    if(!cr_x_shared(shared,secret,b+1)) return 0;
    const cr_part both[2]={{to,32},{b+1,32}},kp[2]={{"AES-KEY",7},{shared,32}},ip[2]={{"AES-IV",6},{shared,32}};
    cr_sha1(digest,both,2); cr_sha1(key,kp,2); cr_sha1(iv,ip,2);
    const unsigned cn=certificate(cert),sn=cn ? sign(digest,signature,sizeof signature) : 0;
    if(!cn || !sn || 40+cn+sn>room) return 0;
    cr_ctr(key,iv,signature,sn);
    unsigned at=32;
    auto size=[&](unsigned v) { for(int i=24;i>=0;i-=8) to[at++]=(u8)(v>>i); };
    size(cn); memcpy(to+at,cert,cn); at+=cn;
    size(sn); memcpy(to+at,signature,sn);
    return at+sn;
}
static void counter(u8 nonce[8],unsigned long long n) { for(int i=0;i<8;i++) nonce[i]=(u8)(n>>(8*i)); }
// The two encrypted lines: records of two bytes of size, the text, and a tag of 16.
struct Cipher {
    u8 read[32],write[32]; unsigned long long in,out; bool on;
    void begin(const u8 *shared,const char *salt,const char *r,const char *w) { derive(read,shared,32,salt,r); derive(write,shared,32,salt,w); in=out=0; on=true; }
    // Moves the whole records of box to the end of plain. false: somebody else's, or no room.
    bool open(u8 *box,unsigned &n,u8 *plain,unsigned &pn,unsigned room) {
        unsigned at=0;
        while(at+2<=n) {
            const unsigned size=box[at]|box[at+1]<<8;
            if(at+2+size+16>n) break;
            u8 nonce[8];
            counter(nonce,in++);
            if(pn+size>room || !cr_open(read,nonce,box+at,2,box+at+2,size,box+at+2+size)) return false;
            memcpy(plain+pn,box+at+2,size); pn+=size;
            at+=2+size+16;
        }
        memmove(box,box+at,n-at); n-=at;
        return true;
    }
    bool send(sock::S s,const u8 *p,unsigned n) {
        static u8 record[2+0x4000+16];
        while(n) {
            const unsigned k=n<0x4000?n:0x4000;
            u8 nonce[8];
            counter(nonce,out++);
            record[0]=(u8)k; record[1]=(u8)(k>>8);
            memcpy(record+2,p,k);
            cr_seal(write,nonce,record,2,record+2,k,record+2+k);
            if(!sock::putAll(s,record,2+k+16)) return false;
            p+=k; n-=k;
        }
        return true;
    }
};
}

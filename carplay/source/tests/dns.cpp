// What a phone says of its CarPlay service. With an address and a port: asks a real Bonjour there.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include "../src/dns.h"
using Bytes=std::vector<unsigned char>;
static void add(Bytes &b,std::initializer_list<int> v) { for(int i:v) b.push_back((unsigned char)i); }
static void add(Bytes &b,const std::string &s) { b.push_back((unsigned char)s.size()); b.insert(b.end(),s.begin(),s.end()); }
static bool ask(int s,const sockaddr_in &to,const char *name,unsigned kind,dns::Found &f) {
    unsigned char b[1600]; const unsigned n=dns::question(b,sizeof b,name,kind); assert(n);
    sendto(s,b,n,0,(const sockaddr*)&to,sizeof to);
    const int k=(int)recv(s,b,sizeof b,0);
    return k>0 && dns::read(b,(unsigned)k,f);
}
int main(int c,char **v) {
    static dns::Found f;
    if(c>2) {
        const int s=socket(AF_INET,SOCK_DGRAM,0); timeval t={2,0}; setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof t);
        sockaddr_in to={}; to.sin_family=AF_INET; to.sin_port=htons(5353); inet_pton(AF_INET,v[1],&to.sin_addr);
        bool good=ask(s,to,"_carplay-ctrl._tcp.local",12,f); if(good && !f.port) good=ask(s,to,f.name,33,f);
        printf("%s port %u\n",good?"found":"nothing",f.port); return !(good && (int)f.port==atoi(v[2]));
    }
    unsigned char q[100]; const unsigned n=dns::question(q,sizeof q,"_carplay-ctrl._tcp.local",12);
    assert(n==12+14+5+6+1+4 && q[12]==13 && !memcmp(q+13,"_carplay-ctrl",13) && q[n-3]==12 );
    { unsigned char x[100]; assert(!dns::question(x,20,"_a.local",12) && !dns::question(x,sizeof x,"a..b",12)); }
    Bytes b={0,1,0x84,0,0,1,0,1,0,0,0,2}; b.insert(b.end(),q+12,q+n);
    add(b,{0xc0,12,0,12,0,1,0,0,0,10,0,9}); const int inst=(int)b.size(); add(b,"iPhone"); add(b,{0xc0,12});
    const Bytes half=b;
    add(b,{0xc0,inst,0,33,0x80,1,0,0,0,10,0,10,0,0,0,0,0xc3,0x50}); add(b,"p"); add(b,{0xc0,31});
    add(b,{0xc0,inst,0,16,0x80,1,0,0,0,10,0,1,0});
    assert(dns::read(b.data(),(unsigned)b.size(),f) && f.port==50000 && !strcmp(f.name,"iPhone._carplay-ctrl._tcp.local"));
    assert(dns::read(half.data(),(unsigned)half.size(),f) && !f.port && f.name[0]);
    b[2]=0; assert(!dns::read(b.data(),(unsigned)b.size(),f)); b[2]=0x84;      // a question of somebody else
    // Cut anywhere, or with any byte changed, it is never read beyond its end (the sanitizer looks)
    for(size_t i=0;i<b.size();i++) { Bytes x(b.begin(),b.begin()+i); x.shrink_to_fit(); dns::read(x.data(),(unsigned)x.size(),f); }
    for(size_t i=0;i<b.size();i++) for(int k=0;k<256;k++) { Bytes x=b; x[i]=(unsigned char)k; dns::read(x.data(),(unsigned)x.size(),f); }
    puts("OK");
}

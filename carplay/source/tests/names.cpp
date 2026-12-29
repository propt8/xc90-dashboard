// The names out of an export table, in a made-up library in memory
#include <ihu/ihu.h>
#include "../src/names.h"
HANDLE LoadLibraryW(const wchar_t*) { return 0; } void *GetProcAddressW(HANDLE,const wchar_t*) { return 0; } DWORD GetLastError() { return 0; } void ihu_log(const wchar_t*,...) {}
int main() {
    alignas(4096) static unsigned char m[65536];
    auto put=[&](unsigned at,unsigned v) { memcpy(m+at,&v,4); };
    auto text=[&](unsigned at,const char *s) { strcpy((char*)m+at,s); };
    // The table stands on the third page; the library begins on the second.
    const unsigned lib=4096,d=9000;
    put(d+12,5000); put(d+20,3); put(d+24,3); put(d+28,100); put(d+32,6000); put(d+36,200);
    text(lib+5000,"BTAPI4.dll"); put(lib+6000,7000); put(lib+6004,7100); put(lib+6008,7200);
    text(lib+7000,"BT_Startup"); text(lib+7100,"BT_Disconnect"); text(lib+7200,"Other");
    names::parts[0]={m,sizeof m}; names::count=1;
    std::vector<std::string> got; auto tell=[&](const char *s) { got.push_back(s); };
    assert(names::list("btapi4.dll",0,tell)==3 && got.size()==3 && got[1]=="BT_Disconnect");
    static const char *const words[]={"BT_",0};
    got.clear(); assert(names::list("btapi4.dll",words,tell)==3 && got.size()==2);
    assert(!names::list("another.dll",0,tell));
    // Memory that ends early is not read beyond its end.
    static unsigned char *cut=new unsigned char[13000]; memcpy(cut,m,13000);
    names::parts[0]={cut,13000}; got.clear(); names::list("btapi4.dll",0,tell);
    names::parts[0]={cut,8000}; assert(!names::list("btapi4.dll",0,tell));
    puts("OK");
}

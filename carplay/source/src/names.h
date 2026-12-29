#pragma once
// Which functions the radio's own Bluetooth libraries offer, by name. When CarPlay begins, the iPhone asks the car to let
// go of its Bluetooth, and the function for that is not known. Only names are read, from the export tables of the loaded
// libraries in memory; no function of theirs is called. At the end of the wireless test, into its report.
namespace names {
using U=unsigned; using u8=unsigned char;
struct Part { const u8 *at; size_t size; };               // memory that can be read
static Part parts[512];
static U count;
static bool can(const u8 *p,size_t n) { for(U i=0;i<count;i++) if(p>=parts[i].at && p<parts[i].at+parts[i].size) return n<=(size_t)(parts[i].at+parts[i].size-p); return false; }
static U word(const u8 *p) { U v; memcpy(&v,p,4); return v; }
static bool same(const u8 *p,const char *name) {          // without regard to capitals
    for(;;p++,name++) {
        if(!can(p,1)) return false;
        const u8 a=*p>='A' && *p<='Z' ? *p+32 : *p,b=*name>='A' && *name<='Z' ? *name+32 : *name;
        if(a!=b) return false;
        if(!a) return true;
    }
}
// The export table: found by what it looks like, because a library in the radio's ROM has no header in memory
static const u8 *table(const char *name,const u8 *&base) {
    enum : U { Most=0x1000000, Page=4096 };
    for(U i=0;i<count;i++) for(size_t o=(4-(size_t)parts[i].at%4)%4;o+40<=parts[i].size;o+=4) {
        const u8 *d=parts[i].at+o;
        const U title=word(d+12),functions=word(d+20),n=word(d+24);
        if(word(d) || !title || title>=Most || !functions || functions>30000 || !n || n>functions) continue;
        if(word(d+28)>=Most || word(d+32)>=Most || word(d+36)>=Most || !word(d+28) || !word(d+32) || !word(d+36)) continue;
        for(const u8 *b=d-(size_t)d%Page;(size_t)(d-b)<Most && (size_t)b>=Page;b-=Page) if(can(b+title,1) && same(b+title,name) && can(b+word(d+32),n*4)) { base=b; return d; }
    }
    return 0;
}
static bool has(const char *s,const char *what) {
    for(;*s;s++) { const char *a=s,*b=what; while(*b && *a==*b) a++,b++; if(!*b) return true; }
    return false;
}
// Tells every name that has one of the words in it. No words: all names. The number of names in the table, 0: no table
template<class Tell> static U list(const char *name,const char *const *words,Tell tell) {
    const u8 *base=0,*d=table(name,base);
    if(!d) return 0;
    const U n=word(d+24); const u8 *all=base+word(d+32);
    for(U i=0;i<n;i++) {
        static char s[400]; U k=0;
        for(const u8 *p=base+word(all+4*i);k<sizeof s-1 && can(p,1) && *p>=32 && *p<127;p++) s[k++]=(char)*p;
        s[k]=0;
        bool is=!words;
        for(const char *const *w=words;w && *w;w++) is|=has(s,*w);
        if(is && k) tell(s);
    }
    return n;
}
// The memory around an address that is known to be in the library
static void look(const u8 *known) {
    struct Info { u8 *base,*whole; DWORD first; size_t size; DWORD state,protect,type; };
    static size_t (*query)(const void*,Info*,size_t);
    count=0;
    if(!query) { void *p=(void*)GetProcAddressW(LoadLibraryW(L"coredll.dll"),L"VirtualQuery"); memcpy(&query,&p,sizeof p); }
    if(!query) return;
    const size_t at=(size_t)known,from=at>0x410000 ? (at-0x400000)&~(size_t)0xffff : 0x10000;
    for(size_t p=from;p<at+0x800000 && count<sizeof parts/sizeof *parts;) {
        Info m={};
        if(!query((const void*)p,&m,sizeof m) || !m.size) { p+=4096; continue; }
        const size_t end=(size_t)m.base+m.size;
        // committed, and neither closed nor a guard page
        if(m.state==0x1000 && !(m.protect&0x101) && m.protect) {
            if(count && parts[count-1].at+parts[count-1].size==(const u8*)p) parts[count-1].size+=end-p; else parts[count++]=Part{(const u8*)p,end-p};
        }
        p=end>p ? end : p+4096;
    }
}
static void run() {
    static const char *const ipi[]={"@IPI_BT@@","@IPI_HMIManager@@S","@IPI_ResourceManager@@S","@IPI_DiPO",0},*const device[]={"Bluetooth",0};
    static const struct { const wchar_t *file; const char *name; const wchar_t *known; const char *const *words; } all[]={
        {L"btapi4.dll","btapi4.dll",L"BT_Startup",0},
        {L"IPILib.dll","IPILib.dll",L"?RequestGetBluetoothInfo@IPI_BT@@SA?AW4IPI_RESULT@@XZ",ipi},
        {L"NDeviceLib.dll","NDeviceLib.dll",L"??0NMultiBluetoothStatusEvent@@QAA@PAEH@Z",device}};
    for(auto &a:all) {
        HANDLE dll=LoadLibraryW(a.file);
        const u8 *known=dll ? (const u8*)GetProcAddressW(dll,a.known) : 0;
        if(!known) { ihu_log(L"[names] %s: not there, error %u",a.file,GetLastError()); continue; }
        look(known);
        U told=0;
        const U n=list(a.name,a.words,[&](const char *s) { static wchar_t w[400]; U k=0; for(;s[k];k++) w[k]=(wchar_t)s[k]; w[k]=0; ihu_log(L"%s",w); ++told; });
        ihu_log(L"[names] %s: %u of %u names, %u parts of memory",a.file,told,n,count);
    }
    ihu_log(L"[names] done");
}
}

#pragma once
// Who draws into the place of our map, and with which code? For looking at it at home: the
// parts that the radio's navigation has loaded, copies of those that draw, and the navigation
// as it stands in memory, where its window for the driver display can be found. Only read,
// nothing is changed. The copies stay on the owner's stick.
namespace programs {
struct Process { DWORD size,usage,id,heap,module,threads,parent; int priority; DWORD flags; wchar_t exe[260]; DWORD base,key; };
struct Module { DWORD size,module,process,globalUsage,processUsage; DWORD base,bytes; HANDLE handle; wchar_t name[260],path[260]; DWORD flags; };
static struct {
    HANDLE (*snapshot)(DWORD,DWORD); BOOL (*close)(HANDLE);
    BOOL (*processFirst)(HANDLE,void*); BOOL (*processNext)(HANDLE,void*); BOOL (*moduleFirst)(HANDLE,void*); BOOL (*moduleNext)(HANDLE,void*);
   } tool;
static unsigned char block[65536+16];
static const wchar_t *folder;
static void (*tick)();
static unsigned total;
static bool same(const wchar_t *a,const wchar_t *b) { while(*a && (*a|32)==(*b|32)) ++a,++b; return !*a && !*b; }
static unsigned size(const wchar_t *name) {
    HANDLE f=CreateFileW(name,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
    if(f==INVALID_HANDLE_VALUE) return 0;
    const DWORD n=GetFileSize(f,0);
    CloseHandle(f);
    return n==0xffffffffu ? 0 : n;
}
// Does the file speak of the planes or of finished frames?
static bool draws(const wchar_t *name) {
    static const char *const words[]={"NGFX_","eglSwapBuffers"};
    HANDLE f=CreateFileW(name,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
    if(f==INVALID_HANDLE_VALUE) return false;
    bool found=false; DWORD got=0; unsigned kept=0;
    while(!found && ReadFile(f,block+kept,65536,&got,0) && got) {
        const unsigned n=kept+got;
        for(unsigned i=0;i+14<=n && !found;i++) if(block[i]=='N' || block[i]=='e') for(const char *w:words) if(!memcmp(block+i,w,strlen(w))) found=true;
        kept=n<13 ? n : 13;
        memmove(block,block+n-kept,kept);
        tick();
    }
    CloseHandle(f);
    return found;
}
static void copy(const wchar_t *from,const wchar_t *name) {
    static wchar_t to[340];
    const unsigned n=size(from);
    wsprintfW(to,L"%s\\%s",folder,name);
    if(!n || total+n>150u<<20 || size(to)==n) { ihu_log(L"[programs] %s: %u bytes, not copied",name,n); return; }
    HANDLE in=CreateFileW(from,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0),out=CreateFileW(to,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
    unsigned done=0; DWORD got=0,put=0;
    while(in!=INVALID_HANDLE_VALUE && out!=INVALID_HANDLE_VALUE && ReadFile(in,block,65536,&got,0) && got && WriteFile(out,block,got,&put,0) && put==got) { done+=got; tick(); }
    if(out!=INVALID_HANDLE_VALUE) { FlushFileBuffers(out); CloseHandle(out); }
    if(in!=INVALID_HANDLE_VALUE) CloseHandle(in);
    total+=done;
    ihu_log(L"[programs] %s: %u of %u bytes copied",name,done,n);
}
static unsigned word(const unsigned char *p) { return p[0]|p[1]<<8|p[2]<<16|(unsigned)p[3]<<24; }
// A loaded part, page by page, as it stands in memory. Pages that cannot be read become zeros.
static BOOL (*readOf)(HANDLE,const void*,void*,DWORD,DWORD*);
static int (*unreadable)(const void*,unsigned);
static bool get(HANDLE process,DWORD from,unsigned n) {
    DWORD got=0;
    if(process && readOf(process,(const void*)(size_t)from,block,n,&got) && got==n) return true;
#ifndef TEST
    if(process==(HANDLE)(size_t)0x42 && unreadable && !unreadable((const void*)(size_t)from,n)) { memcpy(block,(const void*)(size_t)from,n); return true; }
#endif
    return false;
}
static DWORD whereIs(DWORD id,const wchar_t *part) {
    static Module m; DWORD at=0;
    HANDLE h=tool.snapshot(0x40000008,id);
    if(!h || h==INVALID_HANDLE_VALUE) return 0;
    m.size=sizeof m;
    if(tool.moduleFirst(h,&m)) do { if(same(m.name,part)) at=m.base; m.size=sizeof m; } while(!at && tool.moduleNext(h,&m));
    tool.close(h);
    return at;
}
static bool memory(HANDLE process,DWORD base,const wchar_t *name) {
    DWORD put=0;
    SetLastError(0);
    if(!base || !get(process,base,4096) || block[0]!='M' || block[1]!='Z') { ihu_log(L"[programs] %s: nothing at %x, error %u",name,base,GetLastError()); return false; }
    const unsigned at=word(block+0x3c),bytes=at<4096-0x54 ? word(block+at+0x50) : 0;
    if(!bytes || total+bytes>150u<<20) { ihu_log(L"[programs] %s: an image of %u bytes",name,bytes); return false; }
    static wchar_t to[340];
    wsprintfW(to,L"%s\\%s",folder,name);
    HANDLE out=CreateFileW(to,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
    if(out==INVALID_HANDLE_VALUE) { ihu_log(L"[programs] %s: no file, error %u",name,GetLastError()); return false; }
    unsigned bad=0,places=0,done=0;
    for(unsigned i=0;i<bytes;i+=4096) {
        const unsigned n=bytes-i<4096 ? bytes-i : 4096;
        if(!get(process,base+i,n)) { memset(block,0,n); ++bad; }
        // The window for the driver display begins with 640 and 480.
        for(unsigned k=0;k+16<=n;k+=4) if(word(block+k)==640 && word(block+k+4)==480 && places++<20) ihu_log(L"[programs] 640 x 480 at %x: %x %x",base+i+k,word(block+k+8),word(block+k+12));
        if(!WriteFile(out,block,n,&put,0) || put!=n) break;
        done+=n;
        if(!(i&0x3ffff)) tick();
    }
    FlushFileBuffers(out); CloseHandle(out);
    total+=done;
    ihu_log(L"[programs] %s: %u of %u bytes from %x, unread pages %u",name,done,bytes,base,bad);
    return done==bytes && bad<bytes/4096/2;
}
// The radio keeps its libraries inside the system, where no file can be read. Loaded here, they
// can be: once more, without running anything of them. Every program has them at the same address.
static void loaded(const wchar_t *part,DWORD at,const wchar_t *name) {
    HANDLE core=LoadLibraryW(L"coredll.dll");
    auto load=(HANDLE(*)(const wchar_t*,HANDLE,DWORD))GetProcAddressW(core,L"LoadLibraryExW");
    auto drop=(BOOL(*)(HANDLE))GetProcAddressW(core,L"FreeLibrary");
    HANDLE h=load ? load(part,0,1) : 0;                   // DONT_RESOLVE_DLL_REFERENCES
    if(!h) { ihu_log(L"[programs] %s cannot be loaded, error %u",part,GetLastError()); return; }
    if(!at) at=whereIs(0,part)              /* 0: this process */;
    memory((HANDLE)(size_t)0x42,at,name);                 // 0x42: this process
    if(drop) drop(h);
}
static bool begin(const wchar_t *to,void (*beat)()) {
    folder=to; tick=beat; total=0;
    HANDLE lib=LoadLibraryW(L"toolhelp.dll");
    const struct { void **to; const wchar_t *name; } want[]={{(void**)&tool.snapshot,L"CreateToolhelp32Snapshot"},{(void**)&tool.close,L"CloseToolhelp32Snapshot"},{(void**)&tool.processFirst,L"Process32First"},
        {(void**)&tool.processNext,L"Process32Next"},{(void**)&tool.moduleFirst,L"Module32First"},{(void**)&tool.moduleNext,L"Module32Next"}};
    bool can=lib!=0;
    for(auto &w:want) if(can && !(*w.to=GetProcAddressW(lib,w.name))) { ihu_log(L"[programs] missing %s",w.name); can=false; }
    return can;
}
static void save(const wchar_t *to,void (*beat)()) {
    const bool can=begin(to,beat);
    static wchar_t path[320];
    static const wchar_t *const places[]={L"\\APL",L"\\SD2\\APL",L"\\Windows",L"\\SD2\\APL\\NAVI",L"\\APL\\NAVI"};
    auto find=[&](const wchar_t *name) { for(const wchar_t *p:places) { wsprintfW(path,L"%s\\%s",p,name); if(size(path)) return true; } return false; };
    if(find(L"GraphicsLib.dll")) copy(path,L"GraphicsLib.dll"); else ihu_log(L"[programs] GraphicsLib.dll is not a file");
    if(find(L"Navi.exe")) copy(path,L"Navi.exe"); else ihu_log(L"[programs] Navi.exe is not where it was looked for");
    HANDLE core=LoadLibraryW(L"coredll.dll");
    auto openOf=(HANDLE(*)(DWORD,BOOL,DWORD))GetProcAddressW(core,L"OpenProcess");
    if(!(*(void**)&readOf=(void*)GetProcAddressW(core,L"ReadProcessMemory"))) { ihu_log(L"[programs] memory cannot be read"); return; }
    *(void**)&unreadable=(void*)GetProcAddressW(core,L"IsBadReadPtr");
    if(!can) return;
    loaded(L"GraphicsLib.dll",0,L"GraphicsLib-pamiec.bin");
    loaded(L"wsegl_usermem.dll",0,L"wsegl-pamiec.bin");
    loaded(L"libIMGegl.dll",0,L"libIMGegl-pamiec.bin");
    loaded(L"QtVictoriaIF.dll",0,L"QtVictoriaIF-pamiec.bin");
    loaded(L"waveapic.dll",0,L"waveapic-pamiec.bin");
    DWORD mainAt=0;
    static Process p; DWORD id=0,base=0;
    HANDLE h=tool.snapshot(0x40000002,0);
    if(h && h!=INVALID_HANDLE_VALUE) { p.size=sizeof p; if(tool.processFirst(h,&p)) do { if(same(p.exe,L"Navi.exe")) { id=p.id; base=p.base; } p.size=sizeof p; } while(!id && tool.processNext(h,&p)); tool.close(h); }
    ihu_log(L"[programs] Navi.exe: number %x, base %x",id,base);
    if(!id) { loaded(L"navi_main.dll",0,L"navi_main-pamiec.bin"); return; }
    h=tool.snapshot(0x40000008,id);
    if(h && h!=INVALID_HANDLE_VALUE) {
        static Module m;
        m.size=sizeof m;
        if(tool.moduleFirst(h,&m)) do {
            // The path as told, or a file of this name in the usual places
            const bool here=size(m.path) ? (wsprintfW(path,L"%s",m.path),true) : find(m.name);
            const bool one=here && !same(m.name,L"GraphicsLib.dll") && !same(m.name,L"Navi.exe") && draws(path);
            ihu_log(L"[programs] part %s, %x, %u bytes%s",m.name,m.base,m.bytes,!here ? L", no file" : one ? L", draws" : L"");
            if(one) copy(path,m.name);
            if(same(m.name,L"navi_main.dll")) mainAt=m.base;
            m.size=sizeof m;
        } while(tool.moduleNext(h,&m));
        tool.close(h);
    }
    // The running navigation, with its data, if the radio lets us look; otherwise its code only.
    HANDLE navi=openOf ? openOf(0,0,id) : 0;
    if(!navi) ihu_log(L"[programs] the navigation cannot be opened, error %u",GetLastError());
    memory(navi,base ? base : 0x10000,L"Navi-pamiec.bin");
    if(!memory(navi,mainAt,L"navi_main-dane.bin")) loaded(L"navi_main.dll",mainAt,L"navi_main-pamiec.bin");
    if(navi) CloseHandle(navi);
}
}

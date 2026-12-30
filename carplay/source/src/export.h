#pragma once
// Copies the report to the first stick that takes files: a phone in the other socket may
// be in the list as well. 1 done, 2 no stick, 3 failed.
namespace stick {
static bool copy(const wchar_t *from,const wchar_t *to) {
    static unsigned char block[16384];
    HANDLE in=CreateFileW(from,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
    if(in==INVALID_HANDLE_VALUE) return false;
    HANDLE out=CreateFileW(to,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
    bool ok=out!=INVALID_HANDLE_VALUE;
    DWORD n=0,put=0;
    while(ok) { if(!ReadFile(in,block,sizeof block,&n,0)) ok=false; else if(!n) break; else ok=WriteFile(out,block,n,&put,0) && put==n; }
    if(out!=INVALID_HANDLE_VALUE) { ok=FlushFileBuffers(out) && ok; CloseHandle(out); }
    CloseHandle(in);
    return ok;
}
static wchar_t folder[300];
static unsigned run(const wchar_t *base) {
    WIN32_FIND_DATAW entry;
    folder[0]=0;
    wchar_t from[320],to[340];
    HANDLE h=FindFirstFileW(L"\\UH*",&entry);
    if(h==INVALID_HANDLE_VALUE) return 2;
    do {
        const wchar_t *s=entry.cFileName+2;
        bool good=(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) && *s;
        for(;*s;s++) good&=*s>='0' && *s<='9';
        if(!good) continue;
        wsprintfW(folder,L"\\%s\\XC90CarPlay",entry.cFileName);
        CreateDirectoryW(folder,0);
        wsprintfW(to,L"%s\\proba.tmp",folder);
        HANDLE out=CreateFileW(to,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
        DWORD put=0;
        static const char probe[]="XC90CarPlay";
        const bool takes=out!=INVALID_HANDLE_VALUE && WriteFile(out,probe,sizeof probe-1,&put,0) && put==sizeof probe-1 && FlushFileBuffers(out);
        if(out!=INVALID_HANDLE_VALUE) { CloseHandle(out); DeleteFileW(to); }
        ihu_log(L"[stick] %s: %s",entry.cFileName,takes ? L"takes files" : L"takes none");
        if(!takes) folder[0]=0;
    } while(!folder[0] && FindNextFileW(h,&entry));
    FindClose(h);
    if(!folder[0]) return 2;
    const wchar_t *names[]={L"odbiornik.txt",L"view.log",L"bluetooth.txt",L"names.txt",L"odbiornik-1.txt",L"odbiornik-2.txt",L"odbiornik-3.txt"};
    unsigned good=0;
    for(const wchar_t *name:names) { wsprintfW(from,L"%sdata\\%s",base,name); wsprintfW(to,L"%s\\%s",folder,name); if(copy(from,to)) ++good; }
    return good ? 1 : 3;
}
}

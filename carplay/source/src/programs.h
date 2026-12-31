#pragma once
// What the radio tells of its programs and what they have loaded, for those who look one up (quiet.h, fourth.h, libraries.h).
namespace programs {
struct Process { DWORD size,usage,id,heap,module,threads,parent; int priority; DWORD flags; wchar_t exe[260]; DWORD base,key; };
struct Module { DWORD size,module,process,globalUsage,processUsage; DWORD base,bytes; HANDLE handle; wchar_t name[260],path[260]; DWORD flags; };
static bool same(const wchar_t *a,const wchar_t *b) { while(*a && (*a|32)==(*b|32)) ++a,++b; return !*a && !*b; }
static unsigned size(const wchar_t *name) {
    HANDLE f=CreateFileW(name,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
    if(f==INVALID_HANDLE_VALUE) return 0;
    const DWORD n=GetFileSize(f,0);
    CloseHandle(f);
    return n==0xffffffffu ? 0 : n;
}
static unsigned word(const unsigned char *p) { return p[0]|p[1]<<8|p[2]<<16|(unsigned)p[3]<<24; }
}

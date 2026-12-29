#pragma once
// iOS adds an icon of the car to the apps on its screen. In the radio's own CarPlay it leads back to the car's screens. Here it does what
// the car's Home button does: the radio's screen with its four tiles closed comes, and CarPlay plays on behind it.
// The radio's programs can tell the HMI of a button by its number, and 0 when it is let go (NotifyRmtCtlEvent in IPILib.dll). Which number
// is which button stands in a table of the HMI's, in windows\initDB.dat; Home is called "cancel" there. The file is only read. If anything
// in it is not as known, no button is pressed. The way was found by looking at how these programs behave; the code is our own.
//   the file: +2 the format, +4 where the names of the lines begin, +8 where the texts begin (4 bytes for each step), +12 the tables, in words
//   a table: +0 the size of a line and what it is (20000 with names), +4 columns, and lines in the upper half, +8 the kinds of the columns, four
//   bits each (2 a text, 6 a text in two bytes), then the names of the lines, those of the columns, and the lines (choice.h reads such a table too)
#include "reopen.h"
namespace home {
enum : unsigned { KeyTable=982201, Lines=400, Hold=80 };  // where the table of the buttons begins (IHU 3.2); at most so many; ms
static volatile unsigned asked;                           // the icon was touched (session.h)
static int (*button)(int);
static DWORD (*seek)(HANDLE,LONG,LONG*,DWORD);
static bool looked;
static unsigned code;                                     // the number of the Home button, 0 not known
static bool read(HANDLE h,unsigned at,void *to,unsigned n) { DWORD got=0; return at<0x7fffffffu && seek(h,(LONG)at,0,0)==at && ReadFile(h,to,n,&got,0) && got==n; }
static unsigned number(const char *s) { unsigned v=0,i=0; for(;i<6 && s[i]>='0' && s[i]<='9';i++) v=v*10+(unsigned)(s[i]-'0'); return i && !s[i] ? v : 0; }
static bool isHome(const WORD *s) {
    if(s[0]=='p' && s[1]=='_') s+=2;
    const char *w="cancel";
    unsigned i=0;
    while(w[i] && s[i]==(WORD)w[i]) ++i;
    return !w[i] && !s[i];
}
// 0: not found, or not only one
static unsigned find(HANDLE h) {
    static unsigned names[Lines+1],line[2];
    unsigned head[3],t[3];
    if(!read(h,0,head,sizeof head)) { ihu_log(L"[home] the radio's tables cannot be read, error %u",GetLastError()); return 0; }
    const unsigned format=head[0]>>16,step=((format>>14)|((format&0x2000) ? 4u : 0u))+1,unit=step==8 ? 1u : 1u<<step;
    const unsigned from=12+KeyTable*4;
    if((format&7)>2 || !read(h,from,t,sizeof t)) { ihu_log(L"[home] another format, %x",format); return 0; }
    const unsigned columns=t[1]&0xffff,lines=t[1]>>16,kind=t[2]>>28,size=(t[0]&0xffff)*(unit==1 ? 4 : 1);
    ihu_log(L"[home] the table of the buttons: format %x, %x, %u columns, %u lines, kind %u",format,t[0],columns,lines,kind);
    if(!(t[0]&0x20000) || !columns || columns>8 || !lines || lines>Lines || (kind!=2 && kind!=6) || size<4 || size>64 || (size&3)) return 0;
    const unsigned words=unit==1 ? lines : (lines+1)/2,rows=from+12+4*(words+(unit==1 ? columns : (columns+1)/2));
    if(!read(h,from+12,names,words*4)) return 0;
    unsigned found=0;
    for(unsigned i=0;i<lines;i++) {
        char name[8]; WORD text[12];
        const unsigned id=unit==1 ? names[i] : i&1 ? names[i/2]&0xffff : names[i/2]>>16;
        if(id>0x1000000 || !read(h,rows+i*size,line,4)) return 0;
        const unsigned which=kind==6 ? line[0]>>16 : line[0];
        if(which>0x1000000 || !read(h,head[1]+id*unit,name,sizeof name) || !read(h,head[2]+which*4,text,sizeof text)) return 0;
        if(!isHome(text)) continue;
        const unsigned n=number(name);
        if(!n || found) { ihu_log(L"[home] the Home button is not clear: %u, %u",found,n); return 0; }
        found=n;
    }
    return found;
}
static void look() {
    HANDLE i=LoadLibraryW(L"IPILib.dll");
    void *p=i ? (void*)GetProcAddressW(i,L"?NotifyRmtCtlEvent@IPI_HMIManager@@SA?AW4IPI_RESULT@@H@Z") : 0,*s=(void*)GetProcAddressW(LoadLibraryW(L"coredll.dll"),L"SetFilePointer");
    memcpy(&button,&p,sizeof p); memcpy(&seek,&s,sizeof s);
    if(!p || !s) { ihu_log(L"[home] the radio cannot be told of a button"); return; }
    HANDLE h=CreateFileW(L"\\windows\\initDB.dat",GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
    if(h==INVALID_HANDLE_VALUE) { ihu_log(L"[home] the radio's tables cannot be opened, error %u",GetLastError()); return; }
    code=find(h);
    CloseHandle(h);
    ihu_log(L"[home] the Home button is %u (0: not known)",code);
}
// On the thread of present.h. seen: our window is on the screen
static void step(bool seen) {
    if(!asked) return;
    asked=0;
    if(!seen) return;                                     // the radio's screens are there already
    if(!looked) { looked=true; look(); }
    if(!code) { ihu_log(L"[home] the car's icon was touched, but the Home button is not known"); return; }
    const int down=button((int)code);
    Sleep(Hold);
    const int up=button(0);
    ihu_log(L"[home] the car's icon was touched, Home is pressed: %d %d (0 is good)",down,up);
}
}

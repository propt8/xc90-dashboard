#pragma once
// A service that the radio has started has to report to the radio's app manager, or that waits for it and opens no window of the
// app (1.0.0). The radio's own Qt does it: when a QCoreApplication is made from the command line the radio has given, and when its
// loop runs. Known from Homebrew (SPAppstore, view/svc_qt.cpp and view/args.h by aaayd); the code is our own. Qt is only loaded
// here, so a receiver that the app starts has nothing to do with it.
namespace service {
static char text[1024]; static char *argv[17]; static int argc;
static volatile unsigned state;                           // 0 on its way, 1 reported, 2 there is no way
// The program's name first, which Windows CE leaves out, then "0x<this run> 0x<app> ..."
static void arguments(const wchar_t *program,const wchar_t *c) {
    unsigned o=0; argc=0;
    argv[argc++]=text;
    for(;*program && o<400;program++) text[o++]=*program<128 ? (char)*program : '?';
    text[o++]=0;
    while(c && *c && argc<16 && o<1000) {
        while(*c==' ' || *c=='\t') c++;
        if(!*c) break;
        argv[argc++]=text+o;
        for(bool quoted=false;*c && o<1000 && (quoted || (*c!=' ' && *c!='\t'));c++) { if(*c=='"') quoted=!quoted; else text[o++]=*c<128 ? (char)*c : '?'; }
        text[o++]=0;
    }
    argv[argc]=0;
}
static bool byRadio() { return argc>=3 && argv[1][0]=='0' && argv[2][0]=='0'; }
// Stays in the loop for good
static void run() {
    alignas(8) static unsigned char app[1024];            // a QCoreApplication, with more room than it takes
    HANDLE q=LoadLibraryW(L"Qt5Core.dll");
    auto make=q ? (void*(*)(void*,int&,char**,int))GetProcAddressW(q,L"??0QCoreApplication@@QAA@AAHPAPADH@Z") : 0;
    auto loop=q ? (int(*)())GetProcAddressW(q,L"?exec@QCoreApplication@@SAHXZ") : 0;
    if(!make || !loop) { ihu_log(L"[service] the radio's Qt is not there, error %u",GetLastError()); state=2; return; }
    make(app,argc,argv,0x050100);
    state=1;
    const int e=loop();
    ihu_log(L"[service] the loop has ended: %d",e);
}
}

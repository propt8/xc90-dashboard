#pragma once
// The authentication chip, through the radio's driver IPD1:. A register is chosen
// with one control code and then read or written. The orders are those of the
// factory DiPOAdapter.dll, without its reset. The certificate and the signature stay
// in memory: only their sizes are written down.
namespace chip {
enum : unsigned { Choose=0x42808, Tries=50 };
enum Register : unsigned char { Version=0, Control=0x10, SignatureSize=0x11, Signature=0x12, Challenge=0x20, CertificateSize=0x30, Certificate=0x31 };
using Control_t=BOOL(*)(HANDLE,DWORD,void*,DWORD,void*,DWORD,DWORD*,void*);
static Control_t control;
static HANDLE port;
static unsigned failure;
static bool choose(unsigned char reg) {
    DWORD got=0;
    SetLastError(0);
    if(control(port,Choose,&reg,1,0,0,&got,0)) return true;
    failure=GetLastError();
    return false;
}
static bool get(unsigned char reg,void *to,unsigned size) {
    if(!choose(reg)) return false;
    for(unsigned i=0;i<Tries;i++) {
        DWORD got=0;
        SetLastError(0);
        if(ReadFile(port,to,size,&got,0)) return true;
        failure=GetLastError();
        Sleep(10);
    }
    return false;
}
static bool put(unsigned char reg,const void *from,unsigned size) {
    if(!choose(reg)) return false;
    for(unsigned i=0;i<Tries;i++) {
        DWORD done=0;
        SetLastError(0);
        if(WriteFile(port,from,size,&done,0)) return true;
        failure=GetLastError();
        Sleep(10);
    }
    return false;
}
static bool open() {
    HANDLE core=LoadLibraryW(L"coredll.dll");
    control=core ? (Control_t)GetProcAddressW(core,L"DeviceIoControl") : 0;
    SetLastError(0);
    port=control ? CreateFileW(L"IPD1:",GENERIC_READ|GENERIC_WRITE,0,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0) : INVALID_HANDLE_VALUE;
    if(port==INVALID_HANDLE_VALUE) { failure=GetLastError(); ihu_log(L"[chip] closed, error %u",failure); return false; }
    return true;
}
// The size of the certificate, read once. 0: the chip is silent.
static unsigned certificate(const unsigned char *&at) {
    static unsigned char room[2048];
    static unsigned size;
    unsigned char two[2]={};
    at=room;
    if(size) return size;
    if(!open()) return 0;
    const unsigned n=get(CertificateSize,two,2) ? two[0]<<8|two[1] : 0;
    if(n>=128 && n<=sizeof room && get(Certificate,room,n) && room[0]==0x30) size=n;
    CloseHandle(port);
    ihu_log(L"[chip] certificate %u bytes, error %u",size,size?0:failure);
    return size;
}
// One signature, in the order and with the pause of the factory program (and of 0.1.0, which
// was right in the car). The chip must be left alone while it signs: 0.2.0 to 0.2.2 asked after
// 50 ms and got e80f0007 and e80f0004 for it. where: the step at which it ended.
static unsigned once(const unsigned char digest[20],unsigned char *to,unsigned room,unsigned &where) {
    unsigned char two[2]={},challenge[22]={0,20},status=1,version;
    memcpy(challenge+2,digest,20);
    where=1; for(unsigned i=0;i<4;i++) if(!get((unsigned char)(Version+i),&version,1)) return 0;
    where=2; if(!put(Challenge,challenge,sizeof challenge)) return 0;
    where=3; if(!put(Control,&status,1)) return 0;
    Sleep(300);
    where=4; if(!get(Control,&status,1)) return 0;
    where=5; if(status&0x80) { failure=status; return 0; }
    where=6; if(!get(SignatureSize,two,2)) return 0;
    const unsigned n=two[0]<<8|two[1];
    where=7; if(!n || n>room) { failure=n; return 0; }
    where=8; return get(Signature,to,n) ? n : 0;
}
// The factory CarPlay uses the chip too: a signature that fails is asked for again.
static unsigned sign(const unsigned char digest[20],unsigned char *to,unsigned room) {
    for(int again=0;again<3;again++) {
        unsigned where=0;
        if(!open()) return 0;
        const unsigned n=once(digest,to,room,where);
        CloseHandle(port);
        if(n) return n;
        ihu_log(L"[chip] no signature, step %u, error %x",where,failure);
        Sleep(300);
    }
    return 0;
}
}

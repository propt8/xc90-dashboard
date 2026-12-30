#pragma once
#include "hud.h"
// UI thread only. Keep the opt-in outside the replaceable app directory.
// This setting never changes the service manifest or "Start with the car".
namespace windshield {
struct Preference {
    bool enabled=false;
    static bool read(const wchar_t *base) {
        const wchar_t *file=boot::in(base,L"hud-auto");
        HANDLE h=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
        if(h==INVALID_HANDLE_VALUE) return false;
        char value[4]={}; DWORD n=0;
        bool ok=GetFileSize(h,0)==4 && ReadFile(h,value,4,&n,0) && n==4 &&
            value[0]=='1' && value[1]=='1' && value[2]=='1' && value[3]=='1';
        CloseHandle(h);
        return ok;
    }
    void load(const wchar_t *base) { enabled=read(base); }
    bool save(const wchar_t *base,bool on) {
        const wchar_t *file=boot::in(base,L"hud-auto");
        enabled=false;
        if(!on) return DeleteFileW(file) || boot::put(file,0);
        if(boot::put(file,4) && read(base)) return enabled=true;
        DeleteFileW(file);
        return false;
    }
};
}

#pragma once
#include "hud_frames.h"
// IHU 3.2 turn-by-turn client. Adapted from the MIT showcase in hud_frames.h.
// Only the existing named IPC endpoint, no discovery, route deletion or forced
// release of an in-progress request. The worker is independent of audio and Qt.
namespace windshield {
class Channel {
    HANDLE mapping=nullptr,lock=nullptr,reply=nullptr,wake=nullptr;
    volatile DWORD *queue=nullptr;
    wire::Frame frame{};
    bool existing(HANDLE h) { return h && h!=INVALID_HANDLE_VALUE && GetLastError()==wire::Existing; }
    bool acquire() {
        DWORD rc=WaitForSingleObject(lock,30);
        if(rc==128) ReleaseMutex(lock); // abandoned, do not use
        return rc==0;
    }
    bool matches() const {
        if(queue[wire::Write]!=4*frame.size) return false;
        for(unsigned i=0;i<frame.size;i++) if(queue[wire::Data+i]!=frame.data[i]) return false;
        return true;
    }
    bool submit() {
        if(!queue || !frame.size || frame.size>512 ||
           (wire::Data+frame.size)*4>wire::MappingSize || !acquire()) return false;
        if(queue[wire::State]!=0) { ReleaseMutex(lock); return false; }
        for(unsigned i=0;i<frame.size;i++) queue[wire::Data+i]=frame.data[i];
        queue[wire::Write]=4*frame.size;
        queue[wire::Read]=0;
        queue[wire::State]=1;
        if(!SetEvent(wake)) { queue[wire::State]=0; ReleaseMutex(lock); return false; }
        ReleaseMutex(lock);
        // A dispatched call waits for its reply even if the server has already
        // consumed or reset the payload. Finish this handshake before stopping.
        const unsigned started=GetTickCount();
        for(;;) {
            const unsigned elapsed=GetTickCount()-started;
            const DWORD step=queue[wire::State];
            if(step==0) return true;
            if((step==4 || elapsed>=1000) && acquire()) {
                const DWORD current=queue[wire::State];
                if(current==4) {
                    queue[wire::State]=0;
                    ReleaseMutex(lock);
                    if(SetEvent(reply)) return true;
                    SetEvent(reply);
                    return false;
                }
                if(current==1 && elapsed>=1000 && matches()) {
                    queue[wire::State]=0;
                    ReleaseMutex(lock);
                    return false;
                }
                ReleaseMutex(lock);
                if(current==0) return true;
            }
            if(elapsed>=1500) break;
            Sleep(5);
        }
        // Never overwrite a reader. If an outstanding dispatch still holds
        // its lock, leave its auto-reset completion event signalled.
        if(queue[wire::State]==2 || queue[wire::State]==4) SetEvent(reply);
        return false;
    }
public:
    void close() {
        if(queue) UnmapViewOfFile((const void*)queue);
        queue=nullptr;
        if(wake) CloseHandle(wake);
        if(reply) CloseHandle(reply);
        if(lock) CloseHandle(lock);
        if(mapping && mapping!=INVALID_HANDLE_VALUE) CloseHandle(mapping);
        mapping=lock=reply=wake=nullptr;
    }
    bool open() {
        if(queue) return true;
        mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,0,4,0,wire::MappingSize,wire::QUEUE_NAME);
        if(!existing(mapping) || !existing(lock=CreateMutexW(0,0,wire::SYNC_NAME)) ||
           !existing(reply=CreateEventW(0,0,0,wire::FUNCWAIT_NAME)) ||
           !existing(wake=CreateEventW(0,0,0,wire::WAKE))) { close(); return false; }
        queue=(volatile DWORD*)MapViewOfFile(mapping,6,0,0,wire::MappingSize);
        if(!queue) close();
        return queue!=nullptr;
    }
    bool prepare(unsigned dir) { frame.prepare(dir); return submit(); }
    bool show(unsigned dir,unsigned meters) { frame.arrow(dir,meters); return submit(); }
    bool clear() { frame.clear(); return submit(); }
};
}

#pragma once
// Pictures on their way from the capture thread to the decoder. One thread puts,
// one takes, no locks. A picture that finds no room is left out and counted.
namespace projection {
template<unsigned Size> class Flow {
public:
    unsigned dropped=0;
    bool put(const unsigned char *data,unsigned n,unsigned now,bool independent) {
        const unsigned need=8+((n+3)&~3u),from=__atomic_load_n(&tail,__ATOMIC_ACQUIRE);
        unsigned at=head;
        // One place always stays free, so that full is not taken for empty.
        if(at>=from) {
            if(Size-at<need+8) {
                if(from<=need) { ++dropped; return false; }
                word(at)=0;                     // the rest of the ring is not used
                at=0;
            }
        } else if(from-at<=need) { ++dropped; return false; }
        word(at)=n;
        // The second header word stores arrival time at 2 ms precision and
        // marks IDRs which carry their own decoder settings.
        word(at+4)=(now&~1u)|unsigned(independent);
        copyAligned(ring+at+8,data,n);
        __atomic_store_n(&head,at+need,__ATOMIC_RELEASE);
        return true;
    }
    // Consumer only, between access units. Jump to the newest independent
    // picture if we fall behind. Keep all dependencies until one arrives.
    // Return true to request a new IDR. Never turn a still map into a request.
    bool catchUp(unsigned now) {
        const unsigned to=__atomic_load_n(&head,__ATOMIC_ACQUIRE);
        unsigned at=tail;
        if(at==to) return false;
        if(!word(at)) at=0;
        if(at==to || static_cast<int>(now-(word(at+4)&~1u))<150) return false;
        unsigned keep=at,count=0;
        while(at!=to) {
            unsigned size=word(at);
            if(!size) { at=0; continue; }
            if(word(at+4)&1u) { keep=at; count=0; }
            ++count;
            at+=8+((size+3)&~3u);
        }
        const bool behind=count>=3 && static_cast<int>(now-(word(keep+4)&~1u))>=150;
        if(keep!=tail) __atomic_store_n(&tail,keep,__ATOMIC_RELEASE);
        return behind;
    }
    const unsigned char *peek(unsigned &n) {
        const unsigned to=__atomic_load_n(&head,__ATOMIC_ACQUIRE);
        if(tail==to) return nullptr;
        if(!word(tail)) { __atomic_store_n(&tail,0u,__ATOMIC_RELEASE); if(!to) return nullptr; }
        n=word(tail);
        return ring+tail+8;
    }
    void pop() { __atomic_store_n(&tail,tail+8+((word(tail)+3)&~3u),__ATOMIC_RELEASE); }
    unsigned waiting() const { const unsigned h=__atomic_load_n(&head,__ATOMIC_ACQUIRE),t=__atomic_load_n(&tail,__ATOMIC_ACQUIRE); return h>=t?h-t:Size-t+h; }
    // A new connection or a resumed display must not play the previous backlog.
    // The producer marks the boundary before enabling the decoder. Only the
    // consumer moves tail, between decoder runs.
    void mark() { __atomic_store_n(&start,head,__ATOMIC_RELEASE); }
    void resume() { __atomic_store_n(&tail,__atomic_load_n(&start,__ATOMIC_ACQUIRE),__ATOMIC_RELEASE); }
    void clear() { head=tail=start=dropped=0; }       // only while nobody uses it
private:
    alignas(8) unsigned char ring[Size];
    unsigned head,tail,start;
    unsigned &word(unsigned at) { return *(unsigned*)(ring+at); }
};
}

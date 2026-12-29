#pragma once
// Decoder buffers and shared memory are slow to read word by word. A multiple
// load asks for 64 bytes at once. Both sides must be aligned to four bytes.
static inline void copyAligned(void *to,const void *from,unsigned n) {
#if defined(__arm__) || defined(__thumb__)
    unsigned blocks=n>>6;
    if(blocks) __asm__ volatile(
        "1: vldmia %1!, {d0-d7}\n"
        "   subs %2, %2, #1\n"
        "   vstmia %0!, {d0-d7}\n"
        "   bne 1b\n"
        : "+r"(to),"+r"(from),"+r"(blocks) : : "d0","d1","d2","d3","d4","d5","d6","d7","cc","memory");
    n&=63;
#endif
    using Word=unsigned __attribute__((may_alias));
    Word *out=(Word*)to;
    const Word *in=(const Word*)from;
    for(;n>=4;n-=4) *out++=*in++;
    for(unsigned i=0;i<n;i++) ((unsigned char*)out)[i]=((const unsigned char*)in)[i];
}

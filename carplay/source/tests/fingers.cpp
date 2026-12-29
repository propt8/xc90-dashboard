// How many fingers Qt tells of: counted from the list as it lies in memory, and never by one that looks wrong
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <ihu/ihu.h>
static std::string said; static bool there=true;
void ihu_log(const wchar_t *f,...) { std::wstring g=f; for(size_t i;(i=g.find(L"%s"))!=g.npos;) g.replace(i,2,L"%ls"); wchar_t w[300]; va_list v; va_start(v,f); vswprintf(w,300,g.c_str(),v); va_end(v); for(wchar_t *p=w;*p;p++) said+=(char)*p; said+='\n'; }
HANDLE LoadLibraryW(const wchar_t *n) { assert(!wcscmp(n,L"Qt5Gui.dll")); return (HANDLE)5; }
#include "../src/fingers.h"
static const fingers::List *list;
static const fingers::List *const *points(const void *e) { assert(e==(void*)0x99); return &list; }
void *GetProcAddressW(HANDLE,const wchar_t*) { return there ? (void*)points : 0; }
int main() {
    using namespace fingers; void *e=(void*)0x99;
    see(e,6); see(e,3); assert(said.empty());            // a key, a mouse that goes up
    see(e,MouseDown); see(e,MouseDown); assert(said=="[fingers] a finger comes as a mouse\n"); said.clear();
    List one={1,4,0,1},two={1,4,2,4},bad={1,4,9,3},huge={1,4,0,5000};
    list=&one; see(e,Begin); list=&two; see(e,195); see(e,195); list=&bad; see(e,195); list=&huge; see(e,195); list=0; see(e,End);
    assert(said=="[fingers] a finger comes as a touch\n[fingers] 1 at once\n[fingers] 2 at once\n"); said.clear();
    asked=false; there=false; most=0; see(e,Begin); see(e,End); assert(said=="[fingers] a finger comes as a touch, their number is not told\n" && !most);
    puts("OK");
}

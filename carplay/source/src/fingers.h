#pragma once
// How many fingers the car's screen tells Qt of at once, for the report: whether two could be passed on to the phone.
// The events are only looked at. The function is asked for by name, so that the app also starts where it is not there.
namespace fingers {
enum { MouseDown=2, Begin=194, End=196, Most=10 };         // QEvent::Type
struct List { int ref,room,begin,end; };                   // QListData::Data of Qt 5.1
static const List *const *(*points)(const void*);
static bool asked,mouse; static int most;
static int count(const List *l) { const int n=l ? l->end-l->begin : 0; return n>0 && n<=Most ? n : 0; }
static void see(const void *event,int type) {
    if(type==MouseDown) { if(!mouse) { mouse=true; ihu_log(L"[fingers] a finger comes as a mouse"); } return; }
    if(type<Begin || type>End) return;
    if(!asked) {
        asked=true;
        HANDLE d=LoadLibraryW(L"Qt5Gui.dll");
        void *p=d ? (void*)GetProcAddressW(d,L"?touchPoints@QTouchEvent@@QBAABV?$QList@VTouchPoint@QTouchEvent@@@@XZ") : 0;
        memcpy(&points,&p,sizeof p);
        ihu_log(L"[fingers] a finger comes as a touch%s",points ? L"" : L", their number is not told");
    }
    const List *const *l=points ? points(event) : 0;
    const int n=l ? count(*l) : 0;
    if(n>most) { most=n; ihu_log(L"[fingers] %d at once",n); }
}
}

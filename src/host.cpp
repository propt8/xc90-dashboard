/* SPDX-License-Identifier: MIT
 * The view program of a tile app on the unit: QtArbiter starts it, it opens a see-through Qt window over the whole
 * screen, answers the HMI, and tells qml/main.qml where to draw. The app itself is that QML file.
 *
 * What the HMI expects was learnt from sls13n's sensus-sdk and sensus-capture and from aaayd's SensusDoom; this code is
 * written anew. No Volvo files and no Qt headers are needed to build it. It is the host of apps/slint-showcase without
 * the drawing. */
#include "qt51.h"
#include "trip.h"
#include "testlog.h"
#include "sync.h"
#include "aps_fuel.h"
enum { SCREEN_W = 768, SCREEN_H = 1024 };

void operator delete(void *) noexcept {}                 /* Qt objects here live as long as the process */
void operator delete(void *, unsigned int) noexcept {}

static wchar_t g_dir[260], g_base[260];                  /* "\HDD3\Qt\0x000000D8\app\" and the folder above it */
#include "guard.h"
static QString text(const wchar_t *s) { return QString::fromWCharArray((const ushort_t *)s, (int)ihu_wcslen(s)); }

/* ---- the log ---- */

static void copy_file(const wchar_t *from, const wchar_t *to)
{
  BYTE buf[2048];                                        /* not static: host_fail may come from a second thread */
  DWORD n = 0, put = 0;
  HANDLE in = CreateFileW(from, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if (in == INVALID_HANDLE_VALUE) return;
  HANDLE out = CreateFileW(to, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (out != INVALID_HANDLE_VALUE) {
    while (ReadFile(in, buf, sizeof buf, &n, 0) && n) WriteFile(out, buf, n, &put, 0);
    CloseHandle(out);
  }
  CloseHandle(in);
}

/* ---- IVIExtension.dll, the app's side of the HMI. Loaded while running: where it is missing, the log says so. ---- */

static struct {
  void (*construct)(void *);
  void (*will_done)(const void *, int);
  void (*did_done)(const void *, int);
  void (*full_screen)(const void *);
  void (*describe)(void *, void *name, void *spoken, void *icon, int slider, unsigned, unsigned, unsigned, int);
} ivi;
class SystemUi { public: Layout layout() const; };       /* only to get a method call that returns a struct */
typedef Layout (SystemUi::*LayoutFn)() const;
static LayoutFn ivi_layout;
static void *sysui;

static bool load_ivi()
{
  HANDLE dll = LoadLibraryW(L"IVIExtension.dll");
  if (!dll) { ihu_log(L"[host] IVIExtension.dll: error %u", GetLastError()); return false; }
  void *layout = 0;
  const struct { void **to; const wchar_t *name; } want[] = {
    { (void **)&ivi.construct, L"??0QIVIBuiltInSystemUI@@QAA@XZ" },
    { &layout, L"?getWidgetAttribute@QIVIBuiltInSystemUI@@QBA?AUSystemUI_LayoutInfo@@XZ" },
    { (void **)&ivi.will_done, L"?reportWillSetWidgetStateCompleted@QIVIBuiltInSystemUI@@QBAXW4PausingResult@1@@Z" },
    { (void **)&ivi.did_done, L"?reportDidSetWidgetStateCompleted@QIVIBuiltInSystemUI@@QBAXW4DrawingResult@1@@Z" },
    { (void **)&ivi.full_screen, L"?requestFullScreenView@QIVIBuiltInSystemUI@@QBAXXZ" },
    { (void **)&ivi.describe, L"?registerAppDescriptions@QIVIBuiltInSystemUI@@QAAXVQString@@00W4SliderType@1@III_N@Z" },
  };
  for (unsigned i = 0; i < sizeof want / sizeof *want; i++)
    if (!(*want[i].to = GetProcAddressW(dll, want[i].name))) { ihu_log(L"[host] IVIExtension.dll has no %s", want[i].name); return false; }
  static_assert(sizeof ivi_layout == sizeof layout, "a plain method pointer");
  memcpy(&ivi_layout, &layout, sizeof layout);
  sysui = ihu_alloc(1024);                               /* the real object is far smaller */
  ivi.construct(sysui);
  return true;
}

/* The collapsed tile shows a name and picture that the app gives. The unit would draw them over the open app too, so
 * there they are cleared. The called function takes over the three strings and frees them. */
static void describe(bool collapsed)
{
  wchar_t icon[300];
  void *s[3];
  wsprintfW(icon, L"%stile.png", g_dir);
  new (&s[0]) QString(text(collapsed ? L"XC90 Dashboard" : L""));
  new (&s[1]) QString(text(L""));
  new (&s[2]) QString(text(collapsed ? icon : L""));
  ivi.describe(sysui, &s[0], &s[1], &s[2], 0, 0, 0, 0, 0);
}

/* ---- the object that gets Qt's signals ---- */

/* Qt 5.1 moc layout. The only control asks for the larger view. */
#define NAMES "TileShell\0onWill\0\0onDid\0onFrame\0onFull"
#define ENTRY(i, at, n) { -1, n, 0, 6 * 16 - i * 16 + at }
static const struct { QByteArrayData d[6]; char s[sizeof NAMES]; } tile_strings = {
  { ENTRY(0,0,9), ENTRY(1,10,6), ENTRY(2,17,0), ENTRY(3,18,5), ENTRY(4,24,7), ENTRY(5,32,6) }, NAMES };
static const unsigned tile_data[] = {
  7, 0, 0, 0, 4, 14, 0, 0, 0, 0, 0, 0, 0, 0,
  1, 0, 34, 2, 0x0a, 3, 0, 35, 2, 0x0a, 4, 0, 36, 2, 0x0a, 5, 0, 37, 2, 0x0a,
  43, 43, 43, 43, 0 };
static void tile_metacall(QObject *o, QMetaObject::Call c, int id, void **a);
extern const QMetaObject *const object_meta __asm__("__imp_?staticMetaObject@QObject@@2UQMetaObject@@B");
static QMetaObject tile_meta = { 0, &tile_strings, tile_data, tile_metacall, 0, 0 };

enum { COLLAPSED = 2, TILE = 3, FULL = 4 };              /* Layout.state */

class TileShell : public QObject {
public:
  explicit TileShell(QQuickView *v) : QObject(0), view(v), last(), shown(false), changing(false), described(0), frames(0), beats(0), settle(0), blank(0) {}
  const QMetaObject *metaObject() const override { return &tile_meta; }
  int qt_metacall(QMetaObject::Call c, int id, void **a) override
  {
    id = QObject::qt_metacall(c, id, a);
    if (id >= 0 && c == QMetaObject::InvokeMetaMethod) { if (id < 4) tile_metacall(this, c, id, a); id -= 4; }
    return id;
  }

  /* A change of place begins, or only a swipe: agree, and stay visible until it is known how it ends. */
  void onWill() { changing = true; described = 0; settle = SETTLE; ivi.will_done(sysui, 1 /* no capture */); }
  /* It is done. Answer at once: waiting for a new frame leaves the unit's spinner up. */
  void onDid() { changing = false; look(); ivi.did_done(sysui, 0 /* drawn */); settle = SETTLE; }
  void onFrame() { if (!frames++) ihu_log(L"[host] first frame"); }
  void onFull() { ihu_log(L"[host] asking for full screen"); if (sysui) ivi.full_screen(sysui); }

  // The host drives both tile and full screen. Repainting or expanding must
  // not restart sampling or upload the same group a second time.
  bool active=false, waiting=false, firstPost=false;
  trip::Change change{};
  bool followup=false;
  DWORD lastSample=0;
  unsigned generation=0, outgoing=0;
  void publishStatus() {
    if(outgoing==generation) {
      if(followup) { set("changeState",hook::state); return; }
      set("syncError",hook::error);
      set("syncState",hook::state);
    }
  }
  void sendPending() {
    if(hook::busy()) return;
    if(!waiting) {
      if(change.pending && !change.done && outgoing==generation && hook::state==hook::SENT) {
        followup=true;
        hook::upload(&change);
        change.done=true;
        change.pending=false;
        publishStatus();
      }
      return;
    }
    waiting=false;
    outgoing=generation;
    set("sendingCount",int(testlog::count));
    hook::upload();
    publishStatus();
  }
  void measure() {
    DWORD now=GetTickCount();
    if(!active) {
      ++generation;
      active=true;
      firstPost=false;
      change={};
      followup=false;
      set("changeState",0);
      waiting=false;
      set("sendingCount",0);
      set("syncError",0);
      set("syncState",0);
      trip::start();
      testlog::begin();
    } else if(now-lastSample<1000) return;
    lastSample=now;
    trip::Record r={};
    trip::Extra extra={};
    int status=trip::sample(r,extra);
    // Qt can legitimately return zeroes or fail completely while APS works.
    extra.aps=aps::read(g_base);
    const trip::Fuel &a=extra.aps;
    set("apsStatus",a.status);
    set("apsCurrent",a.has(trip::CURRENT) ? a.current : -1);
    set("apsAverage",a.has(trip::AVERAGE) ? a.average : -1);
    set("distanceUnit",r.distanceUnit);
    set("distanceLeft",status==1 && r.range>=0 && r.range<10000 &&
        (r.distanceUnit==0 || r.distanceUnit==1) ? r.range : -1);
    set("rawFuel",status==1 && extra.values[trip::FUEL_STATE]==1 ? r.currentFuel : -1);
    set("rawMean",status==1 && extra.values[trip::MEAN_FUEL_STATE]==1 ? r.averageFuel : -1);
    set("fuelUnit",status==1 ? r.fuelUnit : -1);
    set("speed",status==1 && extra.has(trip::EST_SPEED) ? extra.values[trip::EST_SPEED] : -1);
    set("meanSpeed",status==1 && extra.has(trip::EST_MEAN_X10) ? extra.values[trip::EST_MEAN_X10] : -1);
    set("peak",status==1 && extra.has(trip::EST_PEAK) ? extra.values[trip::EST_PEAK] : -1);
    set("reading",status);
    // One immediate report, then the complete 12-sample window. No continuous
    // telemetry uploads. While the worker runs it owns a copy of the HTTP body.
    if(testlog::count<12) {
      testlog::record(status,r,extra);
      set("readings",int(testlog::count));
      if(!firstPost || testlog::count==12) waiting=true;
      firstPost=true;
      change.before=a;
    } else change.observe(a,now-testlog::start);
  }
  void begin()
  {
    if (sysui) look();
    else { Layout all = { 0, 0, SCREEN_W, SCREEN_H, 0, 0, FULL }; put(all); }
    settle = SETTLE;
    startTimer(20, Qt::CoarseTimer);
  }

protected:
  void timerEvent(QTimerEvent *) override
  {
    beats++;
    if (hook::state && beats%5==0) {
      int old=hook::state, oldError=hook::error;
      hook::tick();
      if(active && (old!=hook::state || (old==hook::RETRY && hook::error!=oldError))) publishStatus();
    }
    if (settle > 0) {                                    /* the unit may settle the place a little after its signal */
      settle--;
      if (settle % 12 == 0 && sysui) look();
      if (shown && !frames && ++blank % 100 == 0) {      /* shown for two seconds, nothing drawn: show it again */
        ihu_log(L"[host] nothing drawn yet, showing the window again");
        view->as<QWindow>()->hide();
        view->as<QWindow>()->show();
        if (blank < 500) settle = SETTLE;
      }
    }
    if(sysui && shown && frames && !changing && (last.state==TILE || last.state==FULL)) {
      measure();
      sendPending();
    }
    if (beats % 50 == 0) guard_beat();
  }

private:
  void set(const char *name, int v)
  {
    QObject *root = reinterpret_cast<QObject *>(view->rootObject());
    if (root) root->setProperty(name, QVariant(v));
  }

  enum { SETTLE = 300 };                                 /* beats: six seconds */

  void look()
  {
    SystemUi *ui = reinterpret_cast<SystemUi *>(sysui);
    Layout l = (ui->*ivi_layout)();
    int now = l.state == COLLAPSED ? 1 : 2;
    if (described != now) { described = now; describe(now == 1); }
    if (changing && l.state != TILE && l.state != FULL) return;
    put(l);
  }

  void put(const Layout &l)
  {
    bool visible = (l.state == TILE || l.state == FULL) && l.w > 0 && l.h > 0;
    if (memcmp(&l, &last, sizeof l)) {
      last = l;
      ihu_log(L"[host] place %d,%d %d x %d, free from %d,%d, state %u", l.x, l.y, l.w, l.h, l.free_x, l.free_y, l.state);
      if (visible) {
        place = l;
        int banner = 0;                                  /* there the unit takes the touches: room for a title */
        if (l.state == TILE && l.free_y > l.y && l.free_y < l.y + l.h) { banner = l.free_y - l.y; place.y += banner; place.h -= banner; }
        if (place.w > SCREEN_W) place.w = SCREEN_W;
        if (place.h > SCREEN_H) place.h = SCREEN_H;
        set("placeX", place.x);
        set("placeY", place.y);
        set("placeWidth", place.w);
        set("placeHeight", place.h);
        set("banner", banner);
        set("full", l.state == FULL);
      }
    }
    if(!visible && active) {
      trip::stop();
      hook::hide();
      active=waiting=false;
      set("reading",0);
      set("readings",0);
      set("syncState",0);
    }
    if (visible == shown) return;
    shown = visible;
    ihu_log(shown ? L"[host] shown" : L"[host] hidden");
    if (!shown) { set("distanceLeft",-1); set("full",0); view->as<QWindow>()->hide(); return; }
    view->as<QWindow>()->show();

  }

  QQuickView *view;
  Layout last, place;
  bool shown, changing;
  int described;                                         /* the tile's text: 0 to be given, 1 given, 2 cleared */
  unsigned frames, beats;
  int settle, blank;
};

static void tile_metacall(QObject *o, QMetaObject::Call c, int id, void **a)
{
  TileShell *t = static_cast<TileShell *>(o);
  (void)a;
  if (c != QMetaObject::InvokeMetaMethod) return;
  switch (id) {
    case 0: t->onWill(); break;
    case 1: t->onDid(); break;
    case 2: t->onFrame(); break;
    case 3: t->onFull(); break;
  }
}

static void link(void *from, const char *signal, TileShell *to, const char *slot)
{
  /* "2" and "1" are what Qt's SIGNAL and SLOT macros put in front */
  QMetaObject::Connection c = QObject::connect(reinterpret_cast<QObject *>(from), signal, to, slot, Qt::AutoConnection);
  if (!c.d) {
    wchar_t w[64];
    int i = 0;
    for (; signal[i] && i < 63; i++) w[i] = signal[i];
    w[i] = 0;
    ihu_log(L"[host] NOT connected: %s", w);
  }
}

static void on_qt_message(QtMsgType kind, const QMessageLogContext &, const QString &s) { ihu_log(L"[qt %d] %s", (int)kind, (const wchar_t *)s.utf16()); }

/* ---- start ---- */

/* QtArbiter passes the ID of this run and the package ID. Qt reads them to register the process with the unit, so they
 * must reach it; CE leaves the program's name out of the command line, and it is put back in front. */
static char *g_argv[18];
static int g_argc;
static void read_arguments()
{
  static char buf[1200];
  int o = 0;
  bool quoted = false;
  g_argv[g_argc++] = buf;
  const char *name = "Dashboard.exe";
  while ((buf[o++] = *name++)) {}
  for (const wchar_t *c = ihu_cmdline; c && *c && g_argc < 17 && o < 1190;) {
    if (*c == ' ' || *c == '\t') { c++; continue; }
    g_argv[g_argc++] = buf + o;
    for (; *c && o < 1190 && (quoted || (*c != ' ' && *c != '\t')); c++) {
      if (*c == '"') quoted = !quoted;
      else buf[o++] = *c < 128 ? (char)*c : '?';
    }
    buf[o++] = 0;
  }
}

extern "C" int ihu_main(void)
{
  wchar_t path[320];
  int n = (int)GetModuleFileNameW(0, g_dir, 260);
  while (n > 0 && g_dir[n - 1] != L'\\') n--;
  g_dir[n] = 0;
  for (n--; n > 0 && g_dir[n - 1] != L'\\'; n--) {}
  for (int i = 0; i < n; i++) g_base[i] = g_dir[i];
  wsprintfW(path, L"%sdata", g_base);
  CreateDirectoryW(path, 0);
  if (guard_holds()) {                                   /* before anything that could fail; the logs of the failure stay */
    wsprintfW(path, L"%sdata\\held.log", g_base);
    DeleteFileW(path);
    ihu_log_to_file(path);
    ihu_log(L"[guard] the last %d starts right after the unit's own ended early: staying out of the way until the unit has run for five minutes", (int)GUARD_TRIES);
    return guard_wait();
  }
  wsprintfW(path, L"%sdata\\view.log", g_base);
  wchar_t before[320];
  wsprintfW(before, L"%sdata\\before.log", g_base);
  copy_file(path, before);
  DeleteFileW(path);
  ihu_log_to_file(path);
  read_arguments();

  qInstallMessageHandler(on_qt_message);
  new (ihu_alloc(1024)) QGuiApplication(g_argc, g_argv, 0x050100);
  QQuickView *view = new (ihu_alloc(1024)) QQuickView(0);
  view->setResizeMode(QQuickView::SizeRootObjectToView);
  view->as<QWindow>()->resize(SCREEN_W, SCREEN_H);
  view->as<QQuickWindow>()->setColor(QColor(Qt::transparent));

  bool hmi = load_ivi();
  tile_meta.superdata = object_meta;
  TileShell *shell = new (ihu_alloc(sizeof(TileShell) + 64)) TileShell(view);
  link(view, "2frameSwapped()", shell, "1onFrame()");
  if (hmi) {
    link(sysui, "2notifyWillSetWidgetState()", shell, "1onWill()");
    link(sysui, "2notifyDidSetWidgetState()", shell, "1onDid()");
  } else sysui = 0;
  wsprintfW(path, L"%sqml\\main.qml", g_dir);
  view->setSource(QUrl::fromLocalFile(text(path)));
  if (view->rootObject()) {
    link(view->rootObject(), "2wantsFullScreen()", shell, "1onFull()");
  }
  else ihu_log(L"[host] main.qml did not load");
  shell->begin();
  ihu_log(L"[host] running");
  int code = QGuiApplication::exec();
  trip::stop();
  guard_clear();                                         /* the unit has closed the app, or it has closed itself: no failure */
  return code;
}

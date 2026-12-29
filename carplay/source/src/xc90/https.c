/* SPDX-License-Identifier: MIT */
#include <ihu/ihu.h>
#include "net/net.h"
#include <bearssl.h>


int host_thread(DWORD (*work)(void *), void *arg) {
  HANDLE h = CreateThread(0,0x40000,work,arg,0x10000,0);
  if (!h) return 0;
  CloseHandle(h);
  return 1;
}

static void *proc(HANDLE dll, const wchar_t *name)
{
  void *p = dll ? GetProcAddressW(dll, name) : 0;
  if (dll && !p) ihu_log(L"[net] no %s", name);
  return p;
}
static HANDLE library(const wchar_t *name)
{
  HANDLE h = LoadLibraryW(name);
  if (!h) ihu_log(L"[net] %s: error %u", name, GetLastError());
  return h;
}

/* ---- the unit's network framework: it opens the firewall for a host that a view asks for ---- */

typedef struct { const char *s; unsigned n; } Str;
static struct {
  int state;                                             /* 0 not loaded, 1 ready, 2 missing */
  void *(*instance)(void);
  BOOL (*on)(void *, void *, unsigned short), (*off)(void *);
  int (*connection)(void *, const Str *, unsigned short, int, const Str *), (*control)(void *, int);
} stream;
static volatile int answer = -1;
static void nothing(void *self) { (void)self; }
static void stream_status(void *self, int status, const void *data, unsigned n) { (void)self; (void)data; (void)n; __atomic_store_n(&answer, status, __ATOMIC_RELEASE); }
/* A destructor first. How many entries the unit's class has is not known, so there are more than any that was seen. */
#define N (void *)nothing
static void *const stream_table[24] = { N, N, (void *)stream_status, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N };
static struct { void *const *table; } stream_callback = { stream_table };

int net_ask(const char *host)
{
  static char url[128];
  static const Str empty = { "", 0 };
  if (!stream.state) {
    HANDLE m = library(L"QtVictoriaIF.dll");
    *(void **)&stream.instance = proc(m, L"?GetInstance@QVICIFStreamCore@@SAPAV1@XZ");
    *(void **)&stream.on = proc(m, L"?SetOnEventCallback@QVICIFStreamCore@@QAA_NPAVAbstractQVICIFStreamCoreCallback@@G@Z");
    *(void **)&stream.off = proc(m, L"?SetOffEventCallback@QVICIFStreamCore@@QAA_NXZ");
    *(void **)&stream.connection = proc(m, L"?RequestStreamConnection@QVICIFStreamCore@@QBA?AW4QVICIF_RES_TYPE@1@UQVICIF_Common_String@@GW4QVICIF_STREAM_TYPE@1@0@Z");
    *(void **)&stream.control = proc(m, L"?RequestStreamControl@QVICIFStreamCore@@QBA?AW4QVICIF_RES_TYPE@1@W4QVICIF_CONTROL_TYPE@1@@Z");
    stream.state = stream.instance && stream.on && stream.off && stream.connection && stream.control ? 1 : 2;
  }
  void *core = stream.state == 1 ? stream.instance() : 0;
  if (!core) return 0;
  unsigned n = 0;
  for (const char *p = "https://"; *p; p++) url[n++] = *p;
  for (const char *p = host; *p && n < sizeof url - 6; p++) url[n++] = *p;
  for (const char *p = ":443/"; *p; p++) url[n++] = *p;
  url[n] = 0;
  Str u = { url, n };
  __atomic_store_n(&answer, -1, __ATOMIC_RELEASE);
  if (!(stream.on(core, &stream_callback, 100) & 0xff)) return 0;
  if (stream.connection(core, &u, 1, 0, &empty) != 1 || stream.control(core, 0) != 1) {
    stream.off(core);
    return 0;
  }
  return 1;
}
void net_give_back(void)
{
  void *core = stream.state == 1 ? stream.instance() : 0;
  if (core) { stream.control(core, 1); stream.off(core); }
}
int net_answer(void) { return __atomic_load_n(&answer, __ATOMIC_ACQUIRE); }

/* ---- sockets ---- */

typedef struct { short family; unsigned short port; unsigned address; char zero[8]; } Address;
typedef struct { char *name; char **aliases; short type, length; char **list; } Host;
typedef struct { unsigned n; unsigned s[64]; } Set;
typedef struct { int seconds, micro; } Time;
static struct {
  int state;
  int (*startup)(unsigned short, void *), (*error)(void), (*connect)(unsigned, const Address *, int), (*ioctl)(unsigned, int, unsigned *), (*close)(unsigned);
  int (*select)(int, Set *, Set *, Set *, const Time *), (*send)(unsigned, const char *, int, int), (*recv)(unsigned, char *, int, int);
  int (*getopt)(unsigned, int, int, void *, int *);
  unsigned (*socket)(int, int, int);
  Host *(*lookup)(const char *);
} ws;
static int sockets(void)
{
  static char data[1024];
  if (ws.state) return ws.state == 1;
  HANDLE m = library(L"WS2.dll");
  const struct { void *to; const wchar_t *name; } want[] = {
    { &ws.startup, L"WSAStartup" }, { &ws.error, L"WSAGetLastError" }, { &ws.connect, L"connect" }, { &ws.ioctl, L"ioctlsocket" }, { &ws.close, L"closesocket" },
    { &ws.select, L"select" }, { &ws.send, L"send" }, { &ws.recv, L"recv" }, { &ws.getopt, L"getsockopt" }, { &ws.socket, L"socket" }, { &ws.lookup, L"gethostbyname" } };
  ws.state = 1;
  for (unsigned i = 0; i < sizeof want / sizeof *want; i++) if (!(*(void **)want[i].to = proc(m, want[i].name))) ws.state = 2;
  if (ws.state == 1 && ws.startup(0x202, data)) ws.state = 2;
  return ws.state == 1;
}
/* 1 ready, 0 not in time, -1 failed */
static int ready(unsigned s, int writing, int seconds)
{
  Set a = { 1, { s } }, bad = { 1, { s } };
  Time t = { seconds, 0 };
  int n = ws.select(0, writing ? 0 : &a, writing ? &a : 0, &bad, &t);
  return n <= 0 ? n : bad.n ? -1 : 1;
}
/* gethostbyname may take minutes to say that there is no connection, so it has a thread that can be left behind */
typedef struct { char host[128]; unsigned all[8]; int found, error; volatile int state; } Lookup;      /* state: 0 at work, 1 done, 2 left behind */
static DWORD look_up(void *p)
{
  Lookup *l = p;
  Host *h = ws.lookup(l->host);
  if (!h || h->length != 4) { l->error = ws.error(); if (!l->error) l->error = 11001; }
  else while (l->found < 8 && h->list[l->found]) { memcpy(&l->all[l->found], h->list[l->found], 4); l->found++; }
  if (__atomic_exchange_n(&l->state, 1, __ATOMIC_ACQ_REL) == 2) ihu_free(l);
  return 0;
}
/* 0, or minus the error */
static int addresses(const char *host, unsigned *all, int *found)
{
  Lookup *l = ihu_alloc(sizeof *l);                      /* zeroed */
  if (!l) return -NET_NO_MEMORY;
  if (strlen(host) >= sizeof l->host) { ihu_free(l); return -11001; }
  memcpy(l->host, host, strlen(host));
  if (!host_thread(look_up, l)) { ihu_free(l); return -NET_NO_NAMES; }
  for (DWORD start = GetTickCount(); !__atomic_load_n(&l->state, __ATOMIC_ACQUIRE); Sleep(20))
    if (GetTickCount() - start > 10000 && !__atomic_exchange_n(&l->state, 2, __ATOMIC_ACQ_REL)) { ihu_log(L"[net] the lookup does not end"); return -NET_NO_NAMES; }
  int e = l->error;
  *found = l->found;
  memcpy(all, l->all, sizeof l->all);
  ihu_free(l);
  return -e;
}
int net_connect(const char *host, NetRoute *r)
{
  r->address = 0; r->found = r->tried = 0;
  if (!sockets()) return -NET_NO_SOCKETS;
  unsigned all[8];
  int e = addresses(host, all, &r->found);
  if (e) return e;
  e = 11001;
  for (int i = 0; i < r->found; i++) {                   /* the firewall may refuse one and let another through */
    unsigned s = ws.socket(2, 1, 6), yes = 1;
    if (s == ~0u) return -ws.error();
    Address a = { 2, 0xBB01 /* 443 */, all[i], { 0 } };
    r->address = all[i]; r->tried++;
    if (ws.ioctl(s,(int)0x8004667E,&yes)) { ws.close(s); return -10022; }
    e = ws.connect(s, &a, sizeof a) ? ws.error() : 0;
    if (e == 10035) {
      int n = sizeof e, w = ready(s, 1, 8);
      if (w == 1) e = 0;
      else if (!w) e = 10060;
      else if (ws.getopt(s, 0xffff, 0x1007 /* SO_ERROR */, &e, &n) || !e) e = 10061;
    }
    ihu_log(L"[net] address %d of %d: %d", i + 1, r->found, e);
    if (!e) return (int)s;
    if (e == 10013) { ws.close(s); return -e; }
    ws.close(s);
  }
  return -e;
}

/* ---- TLS 1.2, by BearSSL ---- */

extern const br_x509_trust_anchor net_roots[];
extern const unsigned net_roots_n;
typedef struct { unsigned s; DWORD until; int late; } Wire;
static int wait_for(Wire *w, int writing)
{
  int left = (int)(w->until - GetTickCount()), n = left > 0 ? ready(w->s, writing, left / 1000 + 1) : 0;
  if (!n) w->late = 1;
  return n == 1;
}
static int wire_read(void *c, unsigned char *b, size_t n)
{
  Wire *w = c;
  for (;;) {
    if (!wait_for(w, 0)) return -1;
    int got = ws.recv(w->s, (char *)b, (int)n, 0);
    if (got > 0) return got;
    if (!got || ws.error() != 10035) return -1;
  }
}
static int wire_write(void *c, const unsigned char *b, size_t n)
{
  Wire *w = c;
  for (;;) {
    if (!wait_for(w, 1)) return -1;
    int put = ws.send(w->s, (const char *)b, (int)n, 0);
    if (put > 0) return put;
    if (ws.error() != 10035) return -1;
  }
}
static HANDLE coredll(void) { static HANDLE h; if (!h) h = library(L"coredll.dll"); return h; }
int net_clock(unsigned short *t)
{
  void (*get)(unsigned short *);
  *(void **)&get = proc(coredll(), L"GetSystemTime");
  if (get) get(t);
  return get != 0;
}
/* days from the year 0, as BearSSL counts them */
static unsigned days(unsigned y, unsigned m, unsigned d)
{
  static const unsigned short before[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
  unsigned leap = (y % 4 == 0 && y % 100) || y % 400 == 0, p = y - 1;
  return y * 365 + p / 4 - p / 100 + p / 400 + 1 + before[m - 1] + (m > 2 && leap) + d - 1;
}
// Fixed forecast host or the validated webhook.cool inbox.
// No redirects, no cleartext fallback, no requests or response bodies in logs.
int hook_https(const char *host, const char *request, char *response, unsigned cap) {
  NetRoute route;
  int sock = net_connect(host,&route);
  if (sock < 0) return -1;
  typedef struct { br_ssl_client_context c; br_x509_minimal_context x; br_sslio_context io; unsigned char record[BR_SSL_BUFSIZE_BIDI]; } Tls;
  Tls *s = ihu_alloc(sizeof *s);
  BOOL (*random)(DWORD, BYTE *);
  BYTE seed[32];
  unsigned short t[8];
  Wire w = { (unsigned)sock, GetTickCount()+15000, 0 };
  int result=-2;
  *(void **)&random = proc(coredll(), L"CeGenRandom");
  if (s && random && random(sizeof seed,seed) && net_clock(t) && t[1]>=1 && t[1]<=12 && t[0]>=2025) {
    br_ssl_client_init_full(&s->c,&s->x,net_roots,net_roots_n);
    br_x509_minimal_set_time(&s->x,days(t[0],t[1],t[3]),t[4]*3600u+t[5]*60u+t[6]);
    br_ssl_engine_set_versions(&s->c.eng,BR_TLS12,BR_TLS12);
    br_ssl_engine_set_buffer(&s->c.eng,s->record,sizeof s->record,1);
    br_ssl_engine_inject_entropy(&s->c.eng,seed,sizeof seed);
    if (br_ssl_client_reset(&s->c,host,0)) {
      br_sslio_init(&s->io,&s->c.eng,wire_read,&w,wire_write,&w);
      if (br_sslio_write_all(&s->io,request,strlen(request))==0 && br_sslio_flush(&s->io)==0) {
        unsigned n=0;
        while (n+1<cap) {
          int k=br_sslio_read(&s->io,response+n,cap-1-n);
          if (k<=0) break;
          n+=k;
        }
        response[n]=0;
        int err=br_ssl_engine_last_error(&s->c.eng);
        if (!w.late && n && n+1<cap && (!err || err==BR_ERR_IO)) result=(int)n;
      }
    }
  }
  if (s) { memset(s,0,sizeof *s); ihu_free(s); }
  memset(seed,0,sizeof seed);
  ws.close((unsigned)sock);
  return result;
}

/* Location interface adapted from sensus-slint via Enzo-Amorim/sensus-apps
 * dash/host/gps.c (MIT). Never log or send coordinates. */
static struct { int state; void *(*instance)(void); void (*init)(void *); BOOL (*on)(void *, void *), (*off)(void *), (*request)(void *, int); } loc;
static volatile int fix_x, fix_y;
static volatile unsigned fix_n;                          /* twice the count; odd while the two are written */
/* 24 bytes by value, longitude and latitude first; the unit calls from a thread of its own */
static void fix(void *self, int x, int y, unsigned a, unsigned b, unsigned c, unsigned d, const void *satellites, int n)
{
  (void)self; (void)a; (void)b; (void)c; (void)d; (void)satellites; (void)n;
  unsigned k = fix_n;
  __atomic_store_n(&fix_n, k + 1, __ATOMIC_SEQ_CST);
  __atomic_store_n(&fix_x, x, __ATOMIC_SEQ_CST);
  __atomic_store_n(&fix_y, y, __ATOMIC_SEQ_CST);
  __atomic_store_n(&fix_n, k + 2, __ATOMIC_SEQ_CST);
}
static void *const loc_table[24] = { N, (void *)fix, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N };
static struct { void *const *table; } loc_callback = { loc_table };

int gps_start(void)
{
  if (!loc.state) {
    HANDLE m = library(L"QtVictoriaIF.dll");
    *(void **)&loc.instance = proc(m, L"?GetInstance@QVICIFLocation@@SAPAV1@XZ");
    *(void **)&loc.init = proc(m, L"?Initialize@QVICIFLocation@@QAAXXZ");
    *(void **)&loc.on = proc(m, L"?SetOnEventCallback@QVICIFLocation@@QAA_NPAVAbstractQVICIFLocationCallback@@@Z");
    *(void **)&loc.off = proc(m, L"?SetOffEventCallback@QVICIFLocation@@QAA_NXZ");
    *(void **)&loc.request = proc(m, L"?RequestGNSSData@QVICIFLocation@@QBA_N_N@Z");
    loc.state = loc.instance && loc.init && loc.on && loc.off && loc.request ? 1 : 2;
  }
  void *o = loc.state == 1 ? loc.instance() : 0;
  if (!o) return 0;
  __atomic_store_n(&fix_n, 0, __ATOMIC_SEQ_CST);
  loc.init(o);
  if (!(loc.on(o, &loc_callback) & 0xff)) return 0;
  if (loc.request(o, 1) & 0xff) return 1;
  loc.off(o);
  return 0;
}
void gps_stop(void)
{
  void *o = loc.state == 1 ? loc.instance() : 0;
  if (o) { loc.request(o, 0); loc.off(o); }
  __atomic_store_n(&fix_x,0,__ATOMIC_SEQ_CST);
  __atomic_store_n(&fix_y,0,__ATOMIC_SEQ_CST);
  __atomic_store_n(&fix_n,0,__ATOMIC_SEQ_CST);
}
unsigned gps_read(int *x, int *y)
{
  unsigned a = __atomic_load_n(&fix_n, __ATOMIC_SEQ_CST);
  *x = __atomic_load_n(&fix_x, __ATOMIC_SEQ_CST);
  *y = __atomic_load_n(&fix_y, __ATOMIC_SEQ_CST);
  return !(a & 1) && a == __atomic_load_n(&fix_n, __ATOMIC_SEQ_CST) ? a / 2 : 0;
}

// Desktop-only deterministic transport. Compile with -I<slint>/apps/slint-showcase/host.
#include <cassert>
#include <cstring>
#include <cstdio>
#include <string>
#include "src/readings.h"
using DWORD=unsigned;
static DWORD now;
static DWORD GetTickCount() { return now; }
namespace testlog {
struct Sample { unsigned ms; int status; trip::Record trip; trip::Extra extra; };
static Sample rows[12];
static unsigned count;
static int library;
}
#define XC90_INBOX "test-only"
#include "src/sync.h"
static int attempts,releases,posts;
static bool permit;
static std::string first;
extern "C" int net_ask(const char *h) {
  assert(!strcmp(h,"test-only.webhook.cool"));
  ++attempts;
  return permit;
}
extern "C" void net_give_back() { ++releases; }
extern "C" int net_answer() { return 0; }
extern "C" int host_thread(DWORD (*f)(void *),void *arg) { f(arg); return 1; }
extern "C" int hook_https(const char *,const char *req,char *res,unsigned cap) {
  ++posts;
  if(posts==1) { first=req; return -1; }
  if(posts==4) {
    assert(strstr(req,"aps_change") && strstr(req,"aps_current_raw\":90"));
    assert(!strstr(req,"door1_raw") && !strstr(req,"speed_raw"));
    return snprintf(res,cap,"HTTP/1.1 204 No Content\r\n\r\n");
  }
  assert(first==req);
  return snprintf(res,cap,"HTTP/1.1 %d result\r\n\r\n",posts==2?503:200);
}
static void step(unsigned ms) {
  now+=ms;
  hook::tick();
}
int main() {
  using namespace hook;
  testlog::count=1;
  upload();
  assert(state==FAILED && attempts==1);
  testlog::count=12;
  permit=true;
  upload(); step(1); step(1);
  assert(state==RETRY && posts==1 && releases==1);
  testlog::rows[0].status=-4;
  upload(); step(3999);
  assert(attempts==2);
  step(1); step(1); step(1);
  assert(state==RETRY && error==HTTP && posts==2);
  step(10000); step(1); step(1);
  assert(state==SENT && releases==3 && posts==3);
  step(60000);
  assert(attempts==4 && !request.n);
  permit=false;
  now=0xfffffff0;
  upload(); step(4000); step(10000); step(19999);
  assert(state==RETRY && attempts==7);
  step(1); step(60000);
  assert(state==FAILED && attempts==8 && error==PERMIT);
  upload(); hide(); step(60000);
  assert(!busy() && attempts==9 && !request.n);
  permit=true;
  trip::Change update{};
  update.observe({1,90,97,0,7},80000);
  upload(&update);
  update.pending=false;
  step(1); step(1);
  assert(state==SENT && releases==4 && posts==4);
  puts("OK: 12 records preserved, recovery, bounded retries, timer wrap and cancellation");
}

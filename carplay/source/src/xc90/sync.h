#pragma once
#include "webhook.h"
#include "net/net.h"
extern "C" int host_thread(DWORD (*)(void *),void *);
extern "C" int hook_https(const char *,const char *,char *,unsigned);
namespace hook {
enum State { OFF, ENABLED, SENDING, SENT, FAILED, RETRY };
enum Error { NETWORK=1, TLS, HTTP, PERMIT, ADDRESS };
#ifndef XC90_INBOX
#define XC90_INBOX ""
#endif
static const char label[]=XC90_INBOX;
static const DWORD delayMs[]={4000,10000,20000};
static bool weatherActive;
// Only one delivery may be sending. Keep independent requests and backoff
// clocks so HUD diagnostics never replace a trip batch or its receipt.
struct Delivery {
  Message hostname,request;
  int state,error,result;
  DWORD since;
  bool running,registered;
  unsigned retries;
  bool pending() const { return state==SENDING || state==RETRY; }
  void finish(int outcome) {
    if(registered) net_give_back();
    registered=running=false;
    // Reuse the exact serialized request. The next batch must never replace
    // a request being retried, and the first report is included in the full one.
    if(outcome && outcome!=ADDRESS && retries) {
      since=GetTickCount();
      state=RETRY;
      error=outcome;
      return;
    }
    memset(&hostname,0,sizeof hostname);
    memset(&request,0,sizeof request);
    state=outcome?FAILED:SENT;
    error=outcome;
  }
  static DWORD sendOnce(void *arg) {
    Delivery &job=*static_cast<Delivery*>(arg);
    char response[8192]={};
    int rc=hook_https(job.hostname.data,job.request.data,response,sizeof response);
    int outcome=rc<0?-rc:accepted(response)?0:HTTP;
    __atomic_store_n(&job.result,outcome,__ATOMIC_RELEASE);
    return 0;
  }
  void attempt() {
    registered=net_ask(hostname.data)!=0;
    if(!registered) { finish(PERMIT); return; }
    error=0; state=SENDING; since=GetTickCount();
  }
  void hide() {
    retries=0;
    if(state==RETRY) finish(error);
  }
  void tick() {
    if(state==RETRY) {
      if(GetTickCount()-since<delayMs[sizeof delayMs/sizeof delayMs[0]-retries]) return;
      --retries;
      attempt();
      return;
    }
    if(state!=SENDING) return;
    if(running) {
      int r=__atomic_load_n(&result,__ATOMIC_ACQUIRE);
      if(r>=0) finish(r);
      return;
    }
    int answer=net_answer();
    if(answer>0) { finish(PERMIT); return; }
    if(answer<0 && GetTickCount()-since<2000) return;
    __atomic_store_n(&result,-1,__ATOMIC_RELEASE);
    running=true;
    if(!host_thread(sendOnce,this)) finish(NETWORK);
  }
};
static Delivery tripLog,hudLog;
static bool transmitting() {
  return weatherActive || tripLog.state==SENDING || hudLog.state==SENDING;
}
static bool busy() { return transmitting() || tripLog.state==RETRY; }
static void tick() {
  if(weatherActive) return;
  if(tripLog.state==SENDING) return tripLog.tick();
  if(hudLog.state==SENDING) return hudLog.tick();
  if(hudLog.state==RETRY) hudLog.tick();
  if(!transmitting() && tripLog.state==RETRY) tripLog.tick();
}
static void upload(const trip::Change *change=nullptr) {
  if(busy()) return;
  tripLog.retries=testlog::count==12 ? sizeof delayMs/sizeof delayMs[0] : 0;
  if(!prepare(label,tripLog.hostname,tripLog.request,change)) return tripLog.finish(ADDRESS);
  tripLog.attempt();
}
}

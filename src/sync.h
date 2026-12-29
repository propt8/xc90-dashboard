#pragma once
#include "webhook.h"
#include "net/net.h"
extern "C" int host_thread(DWORD (*)(void *),void *);
extern "C" int hook_https(const char *,const char *,char *,unsigned);
namespace hook {
enum State { OFF, ENABLED, SENDING, SENT, FAILED };
enum Error { NETWORK=1, TLS, HTTP, PERMIT, ADDRESS };
static int state,error;
static DWORD since;
#ifndef XC90_INBOX
#define XC90_INBOX ""
#endif
static const char label[]=XC90_INBOX;
static Message hostname,request;
static int result;
static bool running,registered;
static void finish(int outcome) {
  if(registered) net_give_back();
  registered=running=false;
  memset(&hostname,0,sizeof hostname);
  memset(&request,0,sizeof request);
  state=outcome?FAILED:SENT;
  error=outcome;
}
static DWORD sendOnce(void *) {
  char response[8192]={};
  int rc=hook_https(hostname.data,request.data,response,sizeof response);
  int outcome=rc<0?-rc:accepted(response)?0:HTTP;
  __atomic_store_n(&result,outcome,__ATOMIC_RELEASE);
  return 0;
}
static void upload() {
  if(state==SENDING) return;
  if(!prepare(label,hostname,request)) { finish(ADDRESS); return; }
  registered=net_ask(hostname.data)!=0;
  if(!registered) { finish(PERMIT); return; }
  error=0; state=SENDING; since=GetTickCount();
}
static void tick() {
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
  if(!host_thread(sendOnce,0)) finish(NETWORK);
}
}

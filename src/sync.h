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
static char label[64];
static unsigned pos;
// Only the permitted subdomain, never samples. This is the app's data folder,
// separate from files replaced by a Homebrew update.
static wchar_t settingsPath[320];
enum Preference { NONE, SAVED, TEMPORARY, REMOVE_FAILED, LOAD_FAILED };
static int preference;
static void restore(const wchar_t *base) {
  wsprintfW(settingsPath,L"%sdata\\webhook-v1.txt",base);
  HANDLE f=CreateFileW(settingsPath,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
  if(f==INVALID_HANDLE_VALUE) {
    if(GetLastError()!=2) preference=LOAD_FAILED;
    return;
  }
  // Accept exactly one complete newline-terminated label. A truncated file
  // must never turn into a different receiver.
  char buf[65]={};
  DWORD n=0;
  bool ok=ReadFile(f,buf,sizeof buf,&n,0)!=0;
  CloseHandle(f);
  preference=LOAD_FAILED;
  if(!ok || n<2 || n>64 || buf[n-1]!='\n') return;
  buf[--n]=0;
  if(strlen(buf)!=n || !valid(buf)) return;
  memcpy(label,buf,n+1);
  pos=n;
  preference=SAVED;
  state=ENABLED;
}
static bool remember() {
  HANDLE f=CreateFileW(settingsPath,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
  if(f==INVALID_HANDLE_VALUE) return false;
  char buf[64];
  memcpy(buf,label,pos);
  buf[pos]='\n';
  DWORD written=0;
  bool ok=WriteFile(f,buf,pos+1,&written,0) && written==pos+1 && FlushFileBuffers(f);
  if(!CloseHandle(f)) ok=false;
  if(!ok) DeleteFileW(settingsPath);
  return ok;
}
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
static void edit(int c) {
  if(state==SENDING) return;
  if(!c) {
    if(state!=OFF || preference!=NONE) {
      preference=(DeleteFileW(settingsPath) || GetLastError()==2) ? NONE : REMOVE_FAILED;
    }
    memset(label,0,sizeof label); pos=0; state=OFF; error=0;
  } else if(c==1) {
    state=valid(label)?ENABLED:OFF; error=state==OFF?ADDRESS:0;
    if(state==ENABLED) {
      if(remember()) preference=SAVED;
      else if(preference!=REMOVE_FAILED) preference=TEMPORARY;
    }
  } else if(state==OFF && pos<63 && ((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-')) {
    label[pos++]=(char)c;
  }
}
static DWORD sendOnce(void *) {
  char response[8192]={};
  int rc=hook_https(hostname.data,request.data,response,sizeof response);
  int outcome=rc<0?-rc:accepted(response)?0:HTTP;
  __atomic_store_n(&result,outcome,__ATOMIC_RELEASE);
  return 0;
}
static void upload() {
  if(state!=ENABLED && state!=FAILED) return;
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

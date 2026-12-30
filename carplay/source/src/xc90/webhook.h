#pragma once
#include "version.h"
#include "fuel_change.h"
// No arbitrary URL, redirects, authorization headers or diagnostic body logging.
namespace hook {
struct Message {
  char data[16384];
  unsigned n;
  bool bad;
  void add(const char *s) {
    unsigned len=(unsigned)strlen(s);
    if (len>=sizeof data-n) { bad=true; return; }
    memcpy(data+n,s,len+1); n+=len;
  }
  void number(int value) {
    char digits[12];
    unsigned v=value<0?0u-(unsigned)value:(unsigned)value;
    int pos=11;
    digits[pos]=0;
    do { digits[--pos]='0'+v%10; v/=10; } while(v);
    if(value<0) digits[--pos]='-';
    add(digits+pos);
  }
  void field(const char *key,int value) {
    add(",\""); add(key); add("\":"); number(value);
  }
};
static bool valid(const char *label) {
  unsigned n=(unsigned)strlen(label);
  if (!n || n>63 || label[0]=='-' || label[n-1]=='-') return false;
  for(unsigned i=0;i<n;++i) {
    char c=label[i];
    if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-')) return false;
  }
  return true;
}
static void fuelFields(Message &body,const trip::Fuel &a) {
  body.field("aps_status",a.status);
  if(a.has(trip::CURRENT)) body.field("aps_current_raw",a.current);
  if(a.has(trip::AVERAGE)) body.field("aps_average_raw",a.average);
  if(a.has(trip::UNIT)) body.field("aps_unit_raw",a.unit);
}
static bool post(const char *label,Message &host,Message &req,const Message &body) {
  if(!valid(label)) return false;
  host.add(label); host.add(".webhook.cool");
  req.add("POST / HTTP/1.1\r\nHost: "); req.add(host.data);
  req.add("\r\nUser-Agent: SensusCarPlay-XC90/" XC90_VERSION "\r\nContent-Type: application/json\r\nAccept-Encoding: identity\r\nConnection: close\r\nContent-Length: ");
  req.number((int)body.n); req.add("\r\n\r\n"); req.add(body.data);
  return !body.bad&&!host.bad&&!req.bad;
}
static bool prepare(const char *label,Message &host,Message &req,const trip::Change *change=nullptr) {
  if(!valid(label)||!testlog::count||testlog::count>12) return false;
  static Message body; // 16 KiB would exceed the head unit thread stack budget.
  memset(&body,0,sizeof body);
  if(change) {
    if(!change->pending || testlog::count!=12) return false;
    body.add("{\"version\":\"" XC90_VERSION "\",\"kind\":\"aps_change\",\"samples\":[{\"elapsed_ms\":");
    body.number((int)change->elapsed);
    fuelFields(body,change->after);
    body.add("}");
  } else {
    body.add("{\"version\":\"" XC90_VERSION "\",\"ndevicelib_file\":\"");
    body.add(testlog::library==1?"visible":"not_visible");
    body.add("\",\"af85_status\":\"no_reader\",\"af86_status\":\"no_reader\",\"samples\":[");
    for(unsigned i=0;i<testlog::count;++i) {
      const testlog::Sample &s=testlog::rows[i];
      if(i) body.add(",");
      body.add("{\"elapsed_ms\":"); body.number((int)s.ms);
      body.field("status",s.status);
      fuelFields(body,s.aps);
      if(s.status==1) {
        const trip::Record &r=s.trip;
        body.field("current_fuel_raw",r.currentFuel); body.field("avg_fuel_raw",r.averageFuel);
        body.field("avg_speed_raw",r.averageSpeed); body.field("range_raw",r.range);
        body.field("fuel_unit",r.fuelUnit); body.field("speed_unit",r.speedUnit);
        body.field("range_unit",r.distanceUnit);
      }
      body.add("}");
    }
  }
  body.add("]}");
  return post(label,host,req,body);
}
static bool accepted(const char *s) {
  if(strlen(s)<16 || (memcmp(s,"HTTP/1.1 ",9)&&memcmp(s,"HTTP/1.0 ",9)) ||
     s[9]!='2'||s[10]<'0'||s[10]>'9'||s[11]<'0'||s[11]>'9'||(s[12]!=' '&&s[12]!='\r')) return false;
  for(;*s;++s) if(s[0]=='\r'&&s[1]=='\n'&&s[2]=='\r'&&s[3]=='\n') return true;
  return false;
}
}

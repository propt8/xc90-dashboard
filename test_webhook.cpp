#include <cassert>
#include <cstring>
#include <cstdio>
#include <string>
#include "src/readings.h"
namespace testlog {
struct Sample { unsigned ms; int status; trip::Record trip; trip::Extra extra; };
static Sample rows[12];
static unsigned count;
static int library;
}
#include "src/webhook.h"
int main() {
  using namespace hook;
  for (auto s: {"", "-a", "a-", "a\\", "a.b", "a/../", "https://example", "z\r\nAuthorization: x", "more than one"})
    assert(!valid(s));
  assert(valid("test-23")&&!valid(std::string(64,'x').c_str()));
  Message host={}, req={};
  assert(!prepare("test-23",host,req));
  testlog::count=12;
  for(int i=0;i<12;++i) {
    auto &s=testlog::rows[i];
    s.extra.aps={1,90,97,0,trip::CURRENT|trip::AVERAGE|trip::UNIT};
    s.ms=i*1000; s.status=1;
    s.trip.averageFuel=-2147483647-1;
    s.trip.averageSpeed=24; s.trip.range=700;
    s.extra.extensionStatus=1; s.extra.motionStatus=1;
    for(int j=0;j<trip::FIELDS;++j) s.extra.put(j,j);
  }
  testlog::rows[1].extra=trip::Extra{};
  testlog::rows[1].extra.aps.status=-2;
  testlog::rows[1].extra.extensionStatus=-1;
  testlog::rows[11].status=-4;
  assert(prepare("test-23",host,req));
  assert(!strcmp(host.data,"test-23.webhook.cool"));
  std::string r=req.data;
  assert(r.find("POST / HTTP/1.1\r\nHost: test-23.webhook.cool\r\n")==0);
  std::string body=r.substr(r.find("\r\n\r\n")+4);
  assert(r.find("Content-Length: "+std::to_string(body.size())+"\r\n")!=std::string::npos);
  assert(body.find("-2147483648")!=std::string::npos);
  assert(body.find("{\"elapsed_ms\":11000,\"status\":-4,\"aps_status\":1")!=std::string::npos);
  assert(accepted("HTTP/1.1 204 No Content\r\n\r\n"));
  assert(!accepted("HTTP/1.1 200 OK\r\n"));
  assert(!accepted("HTTP/1.1 301 Moved\r\n\r\n"));
  assert(!accepted("HTTP/1.1 500 Error\r\n\r\n"));
  trip::Change late{};
  late.before={1,0,97,0,7};
  late.observe(late.before,12000);
  late.observe({1,65535,97,0,7},13000);
  late.observe({-1,45,65,0,7},14000);
  late.observe({1,90,97,0,7},600001);
  assert(!late.pending);
  late.observe({1,90,97,0,7},80000);
  late.observe({1,100,98,0,7},81000);
  assert(late.pending && late.after.current==90 && late.elapsed==80000);
  Message h2={},post={};
  assert(prepare("test-23",h2,post,&late));
  std::string update=post.data;
  assert(update.substr(update.find("\r\n\r\n")+4)==
    "{\"version\":\"" XC90_VERSION "\",\"kind\":\"aps_change\",\"samples\":[{\"elapsed_ms\":80000,"
    "\"aps_status\":1,\"aps_current_raw\":90,\"aps_average_raw\":97,\"aps_unit_raw\":0}]}");
  late.pending=false; late.done=true;
  late.observe({1,130,97,0,7},120000);
  assert(!late.pending);
  puts(body.c_str());
}

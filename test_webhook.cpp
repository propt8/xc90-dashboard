#include <cassert>
#include <cstring>
#include <cstdio>
#include <string>
namespace trip {
struct Record { int currentFuel, averageFuel, averageSpeed, range, fuelUnit, speedUnit, distanceUnit; };
}
namespace testlog {
struct Sample { unsigned ms; int status; trip::Record trip; };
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
  for(int i=0;i<12;++i) testlog::rows[i]={(unsigned)i*1000,1,{0,-2147483647-1,24,700,1,1,0}};
  testlog::rows[11].status=-4;
  assert(prepare("test-23",host,req));
  assert(!strcmp(host.data,"test-23.webhook.cool"));
  std::string r=req.data;
  assert(r.find("POST / HTTP/1.1\r\nHost: test-23.webhook.cool\r\n")==0);
  std::string body=r.substr(r.find("\r\n\r\n")+4);
  assert(r.find("Content-Length: "+std::to_string(body.size())+"\r\n")!=std::string::npos);
  assert(body.find("-2147483648")!=std::string::npos);
  assert(body.find("{\"elapsed_ms\":11000,\"status\":-4}]}")!=std::string::npos);
  assert(accepted("HTTP/1.1 204 No Content\r\n\r\n"));
  assert(!accepted("HTTP/1.1 200 OK\r\n"));
  assert(!accepted("HTTP/1.1 301 Moved\r\n\r\n"));
  assert(!accepted("HTTP/1.1 500 Error\r\n\r\n"));
  puts(body.c_str());
}

#pragma once
#include "hud.h"
#include "sync.h"

namespace xc90 {
// GUI thread only. Never retain the packed guidance word (it contains a
// direction and distance), raw protocol messages, identifiers or positions.
struct HudLog {
    enum Code : unsigned {
        H01=1, H08=8, NoChannel, Incomplete, Unsupported, Expired,
        NoResponse, ClearFailed, Stopped, TimedOut, SaveFailed, DeleteFailed, Waiting, Blank, TestFailed, TestClearFailed, TestLost, TestBlank, Count
    };
    struct Event {
        unsigned code,ms,automatic,guide,output,transport,reason;
    };
    Event queue[Count]{};
    unsigned head=0,size=0,seen=0,lastGuide=~0u,since=0;
    bool submitted=false,wasAuto=false;
    void begin() {
        // Preserve unsent events across reconnects, reset per-connection deduplication.
        seen=0; lastGuide=~0u; submitted=wasAuto=false;
    }
    void record(unsigned code,unsigned ms,bool automatic,unsigned guide,unsigned output,unsigned transport=0,unsigned reason=0) {
        if(!code || code>=Count || (seen&(1u<<code)) || size==Count) return;
        seen|=1u<<code;
        queue[(head+size++)%Count]={code,ms,automatic,guide&15,output,transport,reason};
    }
    // A positive IPC reply does not guarantee visible glass. A driver can
    // explicitly report a blank display, including after a failed delivery.
    void blank(unsigned reading,unsigned output,bool automatic,unsigned ms) {
        if(size || hook::hudLog.pending()) return;
        const unsigned issue=(reading&15)==guidance::Invalid ? reading>>8 : 0;
        seen&=~(1u<<Blank);
        record(Blank,ms,automatic,reading,output,issue==H01 ? (reading>>4)&15 : 0,issue<=H08?issue:0);
    }
    // TestDone is reported only when the user explicitly says the glass was blank.
    void trial(unsigned phase,unsigned ms) {
        unsigned code=phase==windshield::TestFailed ? TestFailed :
                      phase==windshield::TestClearFailed ? TestClearFailed :
                      phase==windshield::TestLost ? TestLost : TestBlank;
        seen&=~(1u<<code);
        record(code,ms,false,0,phase==windshield::TestDone ? windshield::Cleared :
               phase==windshield::TestClearFailed ? windshield::ClearFailed : windshield::Unavailable);
    }
    void observe(unsigned reading,unsigned output,bool automatic,unsigned ms) {
        const unsigned guide=reading&15;
        if(lastGuide!=guide || (guide==guidance::Waiting && wasAuto!=automatic)) {
            lastGuide=guide; since=ms;
        }
        wasAuto=automatic;
        // The automatic mode has no manual 60-second arming timeout.
        // Report prolonged initial silence only, never a known ended route.
        if(automatic && guide==guidance::Waiting && output==windshield::Off && ms-since>=60000)
            record(Waiting,ms,automatic,guide,output);
        if(output>=windshield::Unavailable && output<=windshield::TimedOut)
            record(NoResponse+output-windshield::Unavailable,ms,automatic,guide,output);
        if(guide==guidance::Invalid) {
            unsigned reason=reading>>8;
            if(reason>=H01 && reason<=H08) record(reason,ms,automatic,guide,output,reason==H01 ? (reading>>4)&15 : 0);
        } else if(guide==guidance::Expired || guide==guidance::Unsupported) {
            record(guide==guidance::Expired?Expired:Unsupported,ms,automatic,guide,output);
        } else if(ms-since>=5000 && (guide==guidance::Unavailable || guide==guidance::Incomplete)) {
            record(guide==guidance::Unavailable?NoChannel:Incomplete,ms,automatic,guide,output);
        }
    }
    void send() {
        auto &job=hook::hudLog;
        if(!size || job.pending() || hook::transmitting()) return;
        static const char *const names[]={
            "", "H01","H02","H03","H04","H05","H06","H07","H08",
            "no_iap2","incomplete","unsupported","expired","no_response",
            "clear_failed","stopped","timed_out","save_failed","delete_failed","waiting","blank",
            "test_failed","test_clear_failed","test_lost","test_blank"
        };
        static_assert(sizeof names/sizeof names[0]==Count,"HUD codes");
        const Event e=queue[head];
        head=(head+1)%Count; --size; submitted=true;
        static hook::Message body;
        body.n=0; body.bad=false;
        body.add("{\"version\":\"" XC90_VERSION "\",\"kind\":\"hud_error\",\"code\":\"");
        body.add(names[e.code]); body.add("\"");
        body.field("elapsed_ms",(int)e.ms);
        body.field("auto_hud",e.automatic);
        body.field("guide_state",e.guide);
        body.field("output_state",e.output);
        if(e.reason) body.field("reason",e.reason);
        if(e.code==H01 || e.reason==H01) {
            body.field("iap_stream",e.transport&3);
            body.field("iap_reply",e.transport>>2);
        }
        body.add("}");
        job.retries=sizeof hook::delayMs/sizeof hook::delayMs[0];
        if(!hook::post(hook::label,job.hostname,job.request,body)) return job.finish(hook::ADDRESS);
        job.attempt();
    }
    int status() const {
        if(hook::hudLog.pending()) return hook::hudLog.state;
        if(size) return hook::ENABLED;
        return submitted ? hook::hudLog.state : hook::OFF;
    }
};
}

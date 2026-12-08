#pragma once
//  GPL-2.0-only. Original KJA implementation, inspired by the MD tutorial controls.
#include <cstdint>
namespace kja_md_mobility {
struct Input {
    int now=0;
    uint32_t actor=0;
    bool moving=true, eligible=false, sprintKey=false, dashKey=false, sprintOn=true, dashOn=true;
};
struct Output {float scale=1.f; bool sprinting=false, dashing=false, dashBegin=false;};
struct State {
    bool initialized=false, eligibleWas=false, sprintWas=false, dashWas=false;
    bool sprinting=false, dashing=false, sprintRequested=false;
    uint32_t actor=0;
    int lastNow=0, sprintUntil=0, sprintReady=0, dashUntil=0, dashReady=0;
    void clear(){*this=State{};}
    Output step(const Input& i) {
        if(!initialized || actor!=i.actor || i.now<lastNow) {
            clear(); initialized=true; actor=i.actor;
            lastNow=i.now; eligibleWas=i.eligible; sprintWas=i.sprintKey; dashWas=i.dashKey;
            return {};
        }
        const bool sprintPress=i.eligible&&eligibleWas&&i.sprintKey&&!sprintWas;
        const bool dashPress=i.eligible&&eligibleWas&&i.dashKey&&!dashWas;
        sprintWas=i.sprintKey; dashWas=i.dashKey; eligibleWas=i.eligible; lastNow=i.now;
        if(!i.eligible){sprinting=dashing=sprintRequested=false;return {};}
        if(!i.sprintOn || !i.sprintKey){sprinting=sprintRequested=false;}
        if(i.now>=sprintUntil)sprinting=false;
        if(i.sprintOn && sprintPress && i.now>=sprintReady)sprintRequested=true;
        if(!i.dashOn || !i.moving || i.now>=dashUntil)dashing=false;
        bool begin=false;
        if(i.moving && i.dashOn && dashPress && !dashing && i.now>=dashReady) {
            dashing=begin=true; dashUntil=i.now+200; dashReady=i.now+1200;
        }
        if(dashing)sprinting=sprintRequested=false;
        else if(i.moving && i.sprintOn && sprintRequested && !sprinting && i.now>=sprintReady) {
            sprintRequested=false; sprinting=true; sprintUntil=i.now+2500; sprintReady=i.now+4000;
        }
        return {dashing?2.2f:sprinting&&i.moving?1.45f:1.f,sprinting&&i.moving,dashing,begin};
    }
};
}

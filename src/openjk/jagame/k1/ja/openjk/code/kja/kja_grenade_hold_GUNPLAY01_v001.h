#pragma once
// Player presentation only. Existing IT01 accepted-token path owns the throw.
#include <cstdint>
namespace kja_grenade_hold {
struct Owner {
    uint32_t actor=0,revision=0;
    bool valid()const{return actor&&actor!=0x7f000000u&&revision;}
    bool same(const Owner& b)const{return actor==b.actor&&revision==b.revision;}
};
struct Input {
    Owner owner{};bool allowed=false,aiming=false,ready_anim=false,hard_interrupt=false;
    int64_t ms=0;int ready_timer=0;
};
struct Output {bool begin=false,hold=false,release=false;int timer_floor=0;};
class Pose {
    Owner owner_{};bool active_=false,interrupted_=false;int64_t last_ms_=-1;
public:
    void reset(){owner_={};active_=interrupted_=false;last_ms_=-1;}
    Output step(const Input& in){
        Output out{};
        if(!owner_.same(in.owner)||in.ms<last_ms_){
            out.release=active_&&in.ready_anim;active_=false;interrupted_=false;owner_=in.owner;
        }
        last_ms_=in.ms;
        if(!in.allowed||!in.aiming||!in.owner.valid()||in.ms<0||in.hard_interrupt){
            out.release=out.release||(active_&&in.ready_anim);
            active_=false;interrupted_=true;return out;
        }
        // A real interrupt in this same held episode must not restart windup.
        if(interrupted_)return out;
        if(!active_){active_=true;out.begin=true;out.hold=true;out.timer_floor=100;return out;}
        if(!in.ready_anim){active_=false;interrupted_=true;return out;}
        // Nonlooping native G2 ready animation freezes at its authored end.
        // A timer floor prevents idle/weapon code replacing it; never SetAnim again.
        out.hold=true;out.timer_floor=in.ready_timer<100?100:in.ready_timer;return out;
    }
};
}

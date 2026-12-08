#pragma once
#include "bh_gear.hpp"
#include <cstring>
namespace bhgear {
struct Buttons {
    Gear selected=Gear::none;
    std::uint64_t issued=0, pending=0;
    bool held=false, reeling=false, menu=false;
    void release(){held=false;reeling=false;}
    void cancel(){release();pending=0;menu=false;}
    void choose(Gear k,Host& h){
        cancel();
        selected=h.equippedAndTrained(k)?k:Gear::none;
    }
    void next(Host& h){
        int id=static_cast<int>(selected);
        for(int n=0;n<5;++n){
            id=id%5+1;Gear k=static_cast<Gear>(id);
            if(h.equippedAndTrained(k)){choose(k,h);return;}
        }
        choose(Gear::none,h);
    }
    void down(Host& h){
        if(!held && !menu && selected!=Gear::none && h.equippedAndTrained(selected)){
            held=true;pending=++issued;
        }
    }
    void dispatch(const char* verb,const char* value,Host& h){
        // spCommand has already validated verb. No bind changes are made by the feature.
        if(!std::strcmp(verb,"select")){
            if(value[0]>='1' && value[0]<='5' && value[1]==0)
                choose(static_cast<Gear>(value[0]-'0'),h);
        }else if(!std::strcmp(verb,"next")) next(h);
        else if(!std::strcmp(verb,"menu")){release();pending=0;menu=!menu;}
        else if(!std::strcmp(verb,"down")) down(h);
        else if(!std::strcmp(verb,"up")) release();
        else if(!std::strcmp(verb,"reel")) reeling=held && !std::strcmp(value,"1");
    }
    void sample(Input& in){
        // Called once per new simulation command. Consume the press even on a denied frame.
        if(!in.allowed || in.paused){cancel();return;}
        in.selected=selected;in.held=held && !menu;in.reel=reeling;
        in.pressSerial=pending;pending=0;
    }
};
struct Perception{
    bool perceived=false, clearShot=false, allyNearImpact=false,knownAnchor=false,landingSafe=false;
    bool needsTraversal=false;float range=0;int clusteredHostiles=0;
};
// Call on a normal NPC decision tick. Only the game navigation owner can vouch
// for an anchor or landing. Stock NPCs with no admitted loadout choose none.
inline Gear propose(const Perception& p,Host& h){
    if(p.needsTraversal){
        if(p.knownAnchor && h.equippedAndTrained(Gear::hook)) return Gear::hook;
        if(p.landingSafe && h.equippedAndTrained(Gear::jet)) return Gear::jet;
    }
    if(!p.perceived || !p.clearShot) return Gear::none;
    if(p.range<=150 && h.equippedAndTrained(Gear::flame)) return Gear::flame;
    if(p.range>180 && p.range<=1200 && p.clusteredHostiles>=2 && !p.allyNearImpact &&
       h.equippedAndTrained(Gear::rocket)) return Gear::rocket;
    if(p.range<=1200 && h.equippedAndTrained(Gear::bolt)) return Gear::bolt;
    return Gear::none;
}
} // namespace bhgear

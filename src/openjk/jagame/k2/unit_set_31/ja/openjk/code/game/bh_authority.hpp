// Campaign-side policy for the authoritative SP adapter. One object per actor/epoch.
#pragma once
#include "bh_gear.hpp"
#include <array>
#include <string>

namespace bhgear {
struct Binding { std::string uti; int feat=-1,slots=0; };
using Bindings=std::array<Binding,6>; // load bindings_v001.json, index by ability ID
struct Rules {
    virtual ~Rules()=default;
    virtual bool actorLive()=0;
    virtual bool learned(int feat)=0;
    virtual std::string slotResRef(int slot)=0;
    virtual bool hostileAndLive(Target target)=0;
    // Allocate/consume ONE native offensive action; return a unique positive token on success.
    virtual std::uint64_t beginAction(Gear kind,std::uint64_t press)=0;
    // Use existing ranged attack/deflect/optional block pipeline and the SAME native action.
    virtual void rangedContact(const Contact& c,int dice,int sides)=0;
    virtual int roll(int dice,int sides)=0;
    virtual int dexModifier()=0;
    virtual int level()=0;
    virtual bool reflexHalf(Target target,int dc)=0;
    // Apply host resistance/immunity to a committed pulse; journal (action,target,pulse).
    virtual void damage(const Contact& c,int pulse,int raw,bool fire)=0;
};
struct Permit {
    std::uint64_t id=0; Gear gear=Gear::none; float ttl=0;
    std::vector<Target> targets;
};
struct Burn { Contact hit; int power; int pulse=0; float remaining=1; };
struct Authority final:Host {
    Rules& rules; const Bindings& bindings;
    std::vector<Permit> permits;
    std::vector<Burn> burns;
    std::uint64_t lastRequest=0;
    Authority(Rules& r,const Bindings& b):rules(r),bindings(b){}
    bool equippedAndTrained(Gear gear) override{
        const unsigned id=static_cast<unsigned>(gear);
        if(!rules.actorLive() || !id || id>=bindings.size()) return false;
        const auto& b=bindings[id];
        if(b.uti.empty() || b.feat<0 || !rules.learned(b.feat)) return false;
        for(int slot:{7,8,10})
            if((b.slots&(1<<slot)) && rules.slotResRef(slot)==b.uti) return true;
        return false;
    }
    std::uint64_t reserve(Gear gear,std::uint64_t press) override{
        if(!press || press<=lastRequest) return 0;
        lastRequest=press;
        if((gear!=Gear::bolt && gear!=Gear::flame && gear!=Gear::rocket) || !equippedAndTrained(gear)) return 0;
        const auto id=rules.beginAction(gear,press);
        if(id) permits.push_back({id,gear,2.5f,{}});
        return id;
    }
    void contact(const Contact& c) override{
        if(!rules.actorLive() || !rules.hostileAndLive(c.target)) return;
        for(auto& p:permits){
            if(p.id!=c.action || p.gear!=c.kind || p.ttl<=0) continue;
            if(std::find(p.targets.begin(),p.targets.end(),c.target)!=p.targets.end()) return;
            if(c.kind==Gear::bolt && !p.targets.empty()) return;
            p.targets.push_back(c.target);
            if(c.kind==Gear::bolt){ rules.rangedContact(c,1,6);return; }
            const int dc=10+rules.level()/2+rules.dexModifier();
            const bool half=rules.reflexHalf(c.target,dc);
            if(c.kind==Gear::rocket){
                const int raw=rules.roll(3,6);
                rules.damage(c,0,half?raw/2:raw,false);
            }else if(c.kind==Gear::flame){
                // Roll the save once at first exposure. Three equal 4/2 fire ticks.
                burns.push_back({c,half?2:4,0,1.0f});
            }
            return;
        }
    }
    void clearTransient(){permits.clear();burns.clear();}
    void advance(float seconds){ // exactly once per authoritative simulation interval
        if(!rules.actorLive()){clearTransient();return;}
        if(!(seconds>0)) return;
        for(auto& p:permits) p.ttl-=seconds;
        permits.erase(std::remove_if(permits.begin(),permits.end(),
            [](const Permit& p){return p.ttl<=0;}),permits.end());
        for(auto& burn:burns){
            burn.remaining-=seconds;
            while(burn.remaining<=0 && burn.pulse<3){
                if(!rules.hostileAndLive(burn.hit.target)){burn.pulse=3;break;}
                rules.damage(burn.hit,++burn.pulse,burn.power,true);
                burn.remaining+=1.0f;
            }
        }
        burns.erase(std::remove_if(burns.begin(),burns.end(),
            [](const Burn& b){return b.pulse==3;}),burns.end());
    }
};
} // namespace bhgear

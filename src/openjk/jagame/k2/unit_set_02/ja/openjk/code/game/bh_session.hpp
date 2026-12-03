// Game-facing adapter. Campaign-specific process transport is supplied by its owner.
#pragma once
#include "bh_sp.hpp"
#include "bh_controls.hpp"
#include "bh_visual.hpp"
#include "bh_authority.hpp"

namespace bhgear {
struct ActorSession {
    Runtime sim;
    Authority authority;
    Buttons buttons;
    ActorSession(Rules& r,const Bindings& ids):authority(r,ids){}
    void invalidate(){sim.interrupt();authority.clearTransient();buttons.cancel();}
};
struct CampaignBridge {
    virtual ~CampaignBridge()=default;
    // Return null for inactive feature, unbound, stale or foreign campaign actor.
    // On epoch/generation change, discard the old session and restore the actor's Resources.
    virtual ActorSession* actor(gentity_t* entity)=0;
    virtual Target currentTarget(int jaEntity)=0;
    virtual bool enemy(gentity_t* who,Target t)=0;
    virtual Input gates(gentity_t* who)=0; // explicit allowed/paused on each game command
};
struct SessionPort final:SpPort{
    CampaignBridge& bridge;
    explicit SessionPort(CampaignBridge& api):bridge(api){}
    Runtime* stateFor(gentity_t* e) override{
        auto* s=bridge.actor(e);return s?&s->sim:nullptr;
    }
    Host& hostFor(gentity_t* e) override{return bridge.actor(e)->authority;}
    Target identity(int index) override{return bridge.currentTarget(index);}
    bool hostile(gentity_t* e,Target t) override{return bridge.enemy(e,t);}
    void present(gentity_t* e,Cue k,Vec a,Vec b) override{
        auto* s=bridge.actor(e);
        if(!s) return;
        bool left=false;
        if(k==Cue::cable) {
            const auto& auth=s->authority;
            left=auth.rules.slotResRef(7)==auth.bindings[static_cast<int>(Gear::hook)].uti;
        }
        emitCue(e,k,a,b,left);
    }
    bool view(gentity_t* e,GearView& v) override{
        auto* s=bridge.actor(e);if(!s)return false;
        Input g=bridge.gates(e);if(!g.allowed || g.paused)return false;
        v.selected=s->buttons.selected;v.menu=s->buttons.menu;v.thrust=s->sim.jetActive;v.resources=s->sim.resources;
        const auto& a=s->authority;
        for(int id=1;id<=5;++id){
            Gear k=static_cast<Gear>(id);
            if(!s->authority.equippedAndTrained(k))continue;
            v.learnedAndWorn|=1u<<id;
            const auto& row=a.bindings[id];
            if((row.slots&128) && a.rules.slotResRef(7)==row.uti)v.left=k;
            if((row.slots&256) && a.rules.slotResRef(8)==row.uti)v.right=k;
            if((row.slots&1024) && a.rules.slotResRef(10)==row.uti)v.belt=k;
        }
        return true;
    }
    Input controls(gentity_t* e) override{
        Input in=bridge.gates(e);auto* s=bridge.actor(e);
        if(s) s->buttons.sample(in); else in.allowed=false;
        return in;
    }
    void command(gentity_t* e,const char* verb,const char* arg) override{
        auto* s=bridge.actor(e);if(!s) return;
        Input in=bridge.gates(e);
        if(!in.allowed || in.paused){s->buttons.cancel();return;}
        s->buttons.dispatch(verb,arg,s->authority);
    }
    // Host simulation clock drives burns and permit expiry exactly once per interval.
    // Caller issues after advancing the previous interval, before accepting new contacts.
    void advance(gentity_t* e,float seconds){
        auto* s=bridge.actor(e);if(!s) return;
        Input in=bridge.gates(e);
        if(!in.allowed){s->invalidate();return;}
        if(!in.paused) s->authority.advance(seconds);
    }
};
} // namespace bhgear

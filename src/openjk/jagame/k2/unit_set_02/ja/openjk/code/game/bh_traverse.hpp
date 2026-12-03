// Main-player adapter for a cooperative native KOTOR host. Called on the SP thread only.
#pragma once
#include "bh_session.hpp"
#include "bh_channel.h"
#include "../kja/kja_npc_game_ENEMY01_v002.h"
#include "../kja/kj3_api.hpp"
#include "bhgear02_controls_v001.hpp"
#include "hunterav162_wire_v001.h"
#include "../kja/trackrocket243_peer_v001.h"
namespace bhgear {
struct Traverse;
void playerRocketFlush(Traverse&);
bool playerRocketLaunchPresented(const Traverse&);
struct Traverse final:SpPort,Host {
    hunterav162::PlayerFlight avFlight;
    hunterav162::Channel avOutput;
    gentity_t* avActor=nullptr;
    void avSample(bool authorized) {
        const bool contact = !sim.motor.running && avActor && avActor->client &&
            avActor->client->ps.groundEntityNum != ENTITYNUM_NONE;
        avFlight.sample(sim.jetActive, contact, authorized);
        if (avFlight.flight.serial)
            avOutput.publish(hunterav162::playerSlot, {pid,actor,1,epoch}, area, avFlight.flight);
    }
    Runtime sim;Buttons keys;GearView shown;GearKeyEdges gearEdges;
    unsigned long pid=0,epoch=0,profile=0,actor=0,area=0,lastSelection=0,frame=0;
    unsigned __int64 qpc=0;
    bhwire::Ledger* book=nullptr;
    Target rememberedBolt;
    bool available=false, flightKey=false, ascendKey=false, descendKey=false;
    unsigned beltRevision=0;
    char visitModule[32]{};
    bool hookJump=false, boostKey=false, hookHeld=false, hookPending=false;
    DWORD seenHook=0, seenItem=0, physicalModifiers=0;
    bhwire::Hook361* commandHook=nullptr;
    Target hookVictim{};
    bool pickerHit(Target victim) override {
        if (!book || !commandHook || !hookHeld || commandHook->hit || !victim.native || !victim.generation) return false;
        commandHook->hit=victim.native;commandHook->generation=victim.generation;commandHook->when=GetTickCount();
        hookVictim=victim;
        return true;
    }
    void readHookCommand(bhwire::Hook361& h) {
        const bool jumpEdge=ascendKey && !hookJump; hookJump=ascendKey;
        commandHook=&h;
        if (!h.item || !h.command) {if (hookHeld) sim.line=false;hookHeld=hookPending=false;seenHook=seenItem=0;return;}
        if (seenItem!=h.item || seenHook!=h.command) {
            hookHeld=seenItem!=h.item || !hookHeld || (!sim.line && !hookPending);
            hookPending=hookHeld;
            if (!hookHeld) sim.line=false;
            seenItem=h.item;seenHook=h.command;hookVictim={};
        }
        if (jumpEdge && !hookPending) {hookHeld=false;sim.line=false;}
        if (h.pull && hookVictim.native==h.hit && hookVictim.generation==h.generation) {
            h.pull=0;
            if (GetTickCount()-h.when>350 || hookVictim.entity<=0 || hookVictim.entity>=ENTITYNUM_WORLD ||
                !(identity(hookVictim.entity)==hookVictim)) return;
            auto& victim=g_entities[hookVictim.entity];
            if (!victim.inuse || !victim.client || victim.health<=0 || !avActor) return;
            Vec toward=unit(xyz(avActor->currentOrigin)-xyz(victim.currentOrigin));
            vec3_t to;store(xyz(victim.currentOrigin)+toward*(.35f*wristUnits),to);
            trace_t tr{};gi.trace(&tr,victim.currentOrigin,victim.mins,victim.maxs,to,victim.s.number,victim.clipmask,G2_NOCOLLIDE,0);
            if (!tr.startsolid && !tr.allsolid && tr.fraction>=1.f) {
                victim.client->ps.velocity[0]+=toward.x*2.f*wristUnits;
                victim.client->ps.velocity[1]+=toward.y*2.f*wristUnits;
            }
        }
    }
    bool takeoffPose=false;
    bool animateLift=false;
    float wristUnits=0.f;
    static bool heldMap(const char* module){
        if(!module || !*module)return true;
        for(const char* s:{"221tel","303nar","901mal","904mal","dxm_101"})
            if(!Q_stricmp(module,s))return true;
        return false;
    }
#include "bh_player_flame273.inl"
    // JETFLIGHT50: keep input intent through temporary ownership loss. A
    // resumed lease must match the process, campaign, actor and area.
    struct Flight39 {
        bool kept=false;
        jettravel243::Motor motor{};
        unsigned long actor=0,area=0,pid=0,profile=0;
        char module[32]{};
    } flight39;
    void keepFlight39(){
        if(flight39.kept || !sim.motor.running || !actor)return;
        flight39={true,sim.motor,actor,area,pid,profile};
        Q_strncpyz(flight39.module,visitModule,sizeof flight39.module);
        gi.Printf("JETFLIGHT50 suspend actor=%08lx area=%08lx epoch=%lu\n",actor,area,epoch);
    }
    void endFlight50(const char* reason){
        if(sim.motor.running || flight39.kept)
            gi.Printf("JETFLIGHT50 stop reason=%s actor=%08lx area=%08lx epoch=%lu\n",
                      reason,actor?actor:flight39.actor,actor?area:flight39.area,epoch);
        flight39={};
        sim.interruptFlight();
        takeoffPose=animateLift=false;
    }
    void reset(){
        seenHook=seenItem=physicalModifiers=0;commandHook=nullptr;hookVictim={};hookHeld=hookPending=hookJump=false;
        avSample(false);
        avActor=nullptr;
        rememberedBolt=Target();waiting=waitingGear=0;originalPress=0;encounter=nullptr;
        rocketRequest={}; // Keep the consumed release across same-epoch suspends.
        flightKey=ascendKey=descendKey=takeoffPose=animateLift=false; beltRevision=0; gearEdges = {}; keys=Buttons();sim=Runtime();shown=GearView();available=false;
        pid=epoch=profile=actor=area=lastSelection=0;qpc=0;frame=0;
    }
    bool owns(const bhwire::Ledger& b) const{
        return pid==b.pid && epoch==b.epoch && profile==b.profile && actor==b.actor && area==b.area;
    }
    void retire(bhwire::Shared& shared){
        keepFlight39(); // ROUND39
        auto* previous=bhwire::ledger(shared,pid,false);
        if(previous && owns(*previous)) {
            auto& offer=bhwire::exchange(shared,previous);
            bhwire::cancelUnfired(offer,*previous,waiting,waitingGear);
            flameStopped(flamelive273::Stop::Authority,&offer);
        } else flameStopped(flamelive273::Stop::Authority);
        reset();
    }
    void stopLocal(){
        hookJump=false;
        seenHook=seenItem=0;hookHeld=hookPending=false;commandHook=nullptr;hookVictim={};
        avSample(false);
        avActor=nullptr;
        gearEdges = {};
        hostFlamePressed=flamePressed=flameHeld=customFlameKey=false;
        // Keep the old identity and ticket until we can cancel it under the mutex.
        available=false; flightKey=ascendKey=descendKey=takeoffPose=animateLift=false;
        keys.cancel();
        sim.interrupt();
    }
    void flameSuspend(flamelive273::Stop reason) {
        if (flamePose) {
            auto* shared=bhwire::link().acquire(false);
            auto* old=shared ? bhwire::ledger(*shared,pid,false) : nullptr;
            flameStopped(reason,old && owns(*old) ? &bhwire::exchange(*shared,old) : nullptr);
            if (shared) bhwire::link().release();
        }
    }
    void suspend(flamelive273::Stop reason=flamelive273::Stop::Authority){
        if(reason==flamelive273::Stop::Load || reason==flamelive273::Stop::Dialogue ||
           reason==flamelive273::Stop::Death)endFlight50(flamelive273::reason(reason));
        else keepFlight39();
        flameSuspend(reason);
        stopLocal();
        if(!waiting){reset();return;}
        auto* shared=bhwire::link().acquire(false);
        if(!shared)return;
        retire(*shared);
        bhwire::link().release();
    }
    void interrupt(gentity_t* e) override{
        if(e && e->s.number==0)suspend();
    }
    void poll(bool allowed,flamelive273::Stop reason,const char* module,unsigned long player,unsigned long tick,unsigned __int64 stamp){
        hostFlamePressed=customFlameKey=false;
        if(!allowed || heldMap(module)){
            if (auto* shared=bhwire::link().acquire(false)) {
                if (auto* current=bhwire::accepted(*shared,stamp,tick,player)) observeFlameInput(*current);
                bhwire::link().release();
            }
            suspend(reason);
            return;
        }
        bhwire::Shared* shared=bhwire::link().acquire(false);if(!shared){flameStopped(flamelive273::Stop::Transport);keepFlight39();stopLocal();return;}
        bhwire::Ledger* b=bhwire::accepted(*shared,stamp,tick,player);
        if(!b || !available || !owns(*b))retire(*shared);
        if(!b){bhwire::link().release();return;}
        pid=b->pid;epoch=b->epoch;profile=b->profile;actor=player;area=b->area;qpc=stamp;frame=tick;
        available=true;
        physicalModifiers=shared->hooks[b-shared->books].modifiers;
        observeFlameInput(*b);
        const unsigned revision=jettravel243::beltRevision(b->mask);
        beltRevision=revision; // JETFLIGHT50: a revision alone does not revoke a running motor.
        shown.left=static_cast<Gear>(b->left);shown.right=static_cast<Gear>(b->right);shown.belt=static_cast<Gear>(b->belt);
        // The source-built host supplies real item-round receipts for flame and rocket.
        shown.learnedAndWorn=b->mask & (6u|bhwire::WristMask);
        if(flight39.kept){
            const bool same=flight39.actor==player && flight39.area==b->area &&
                flight39.pid==b->pid && flight39.profile==b->profile &&
                !Q_stricmp(flight39.module,module);
            if(same && equippedAndTrained(Gear::jet)){
                sim.motor=flight39.motor;
                sim.motor.primed=false;
                sim.jetActive=true;
                flight39={};
                gi.Printf("JETFLIGHT50 resume actor=%08lx area=%08lx epoch=%lu\n",actor,area,epoch);
            }else endFlight50(same?"gear_removed":"actor_or_area");
        }else if(sim.motor.running){
            if(Q_stricmp(visitModule,module))endFlight50("actor_or_area");
            else if(!equippedAndTrained(Gear::jet))endFlight50("gear_removed");
        }
        Q_strncpyz(visitModule,module,sizeof visitModule);
        if(lastSelection!=b->selected){keys.choose(static_cast<Gear>(b->selected),*this);lastSelection=b->selected;}
        if(!equippedAndTrained(keys.selected)){keys.choose(Gear::none,*this);}
        shown.resources={b->pools.fuel,b->pools.delay,b->pools.recovery,int(b->pools.rockets),b->pools.exhausted!=0};
        bhwire::link().release();
    }
    bool beginFrame(gentity_t* e) override{
        if(!available || !e || e->s.number!=0)return false;
        if(!e->client || e->health<=0){suspend(flamelive273::Stop::Death);return false;}
        bhwire::Shared* shared=bhwire::link().acquire(false);
        if(!shared){flameStopped(flamelive273::Stop::Transport);keepFlight39();stopLocal();return false;}
        book=bhwire::accepted(*shared,qpc,frame,actor);
        if(!book || !owns(*book) || book->selected!=lastSelection || jettravel243::beltRevision(book->mask)!=beltRevision ||
           (book->mask&(6u|bhwire::WristMask))!=shown.learnedAndWorn){
            book=nullptr;retire(*shared);bhwire::link().release();return false;
        }
        encounter=&bhwire::exchange(*shared,book);
        bhwire::resetExchange(*encounter,*book);
        boltFeedback(e);
        avActor=e;
        readHookCommand(shared->hooks[book-shared->books]);
        playerRocketFlush(*this);
        sim.resources={book->pools.fuel,book->pools.delay,book->pools.recovery,int(book->pools.rockets),book->pools.exhausted!=0};
        return true;
    }
    void endFrame() override{
        if(!book)return;
        const Resources& p=sim.resources;bhwire::Pools next={p.fuel,p.regenDelay,p.recovery,p.rockets,p.exhausted?1L:0L};
        if(bhwire::valid(next)){book->pools=next;shown.resources=p;}
        if (commandHook) commandHook->thrust=sim.motor.running ?
            (ascendKey || boostKey ? 125u : avActor && avActor->client &&
             std::hypot(avActor->client->ps.velocity[0],avActor->client->ps.velocity[1])>wristUnits ? 92u : 60u) : 0;
        commandHook=nullptr;encounter=nullptr;book=nullptr;bhwire::link().release();
    }
    Runtime* stateFor(gentity_t* e) override{return available && e && e->s.number==0?&sim:nullptr;}
    Host& hostFor(gentity_t*) override{return *this;}
    bool equippedAndTrained(Gear k) override{
        if (k==Gear::hook && commandHook && commandHook->item && hookHeld) return true;
        unsigned id=static_cast<unsigned>(k);return id>0 && id<=5 && (shown.learnedAndWorn&(1u<<id))!=0;
    }
#include "bh_ja_exchange.inl"
#include "bh_feedback.inl"
    void cancelFrameInput() override{
        flameStopped(flamelive273::Stop::Authority,encounter);
        cancelWaiting();
        keys.cancel();
        gearEdges = {};
    }
    bool flightOwned(gentity_t* e) const {
        return available && sim.motor.running && jetCanIntegrate50(e);
    }
    void prepareFlight(gentity_t* e,usercmd_t* cmd) {
        if(!available || !e || e->s.number!=0 || !cmd) return;
        const int ms=e->client ? cmd->serverTime-e->client->ps.commandTime : -1;
        const bool qualified=!keys.menu && ms<=200 && std::isfinite(wristUnits) && wristUnits>0.f &&
            equippedAndTrained(Gear::jet) && (sim.motor.running ? jetCanIntegrate50(e) : jetActorReady(e));
        if(qualified && ms<=0) return;
        const bool was=sim.motor.running;
        const bool grounded=qualified && jetGroundEntity(e->client->ps.groundEntityNum);
        const bool rising=qualified && flightKey && sim.motor.primed && !sim.motor.previous;
        const bool clear=rising && !was && clearForJet(e,wristUnits);
        sim.motor.sample(flightKey,qualified,clear,grounded);
        sim.jetActive=sim.motor.running;
        if(!was && sim.motor.running){
            takeoffPose=animateLift=grounded;
            gi.Printf("JETFLIGHT50 start actor=%08lx area=%08lx epoch=%lu\n",actor,area,epoch);
        }else if(was && !sim.motor.running){
            gi.Printf("JETFLIGHT50 stop reason=pilot_toggle actor=%08lx area=%08lx epoch=%lu\n",actor,area,epoch);
            takeoffPose=animateLift=false;
        }
        if(sim.motor.running) cmd->upmove=0;
    }
    bool consumeTakeoffPose(){
        const bool value=takeoffPose;
        takeoffPose=false;
        return value;
    }
    void afterMove(gentity_t* e,int waterlevel) override {
        if(!available || !e || e->s.number!=0) return;
        avActor=e;
        (void)waterlevel;
        const bool accepted=jetCanIntegrate50(e) && equippedAndTrained(Gear::jet);
        if(e->health<=0)endFlight50("death");
        else if(accepted && sim.motor.contact(jetGroundEntity(e->client->ps.groundEntityNum),
                    descendKey && !ascendKey && !keys.menu)) {
            // contact() already consumed the latch. Keep AV's contact observation.
            sim.jetActive=takeoffPose=animateLift=false;
            gi.Printf("JETFLIGHT50 stop reason=pilot_land actor=%08lx area=%08lx epoch=%lu\n",actor,area,epoch);
        }
        avSample(accepted);
        avActor=nullptr;
    }
    void physicalKeys(GearKeys current,bool flight,bool ascend,bool descend) {
        if (!available) return;
        flightKey=flight;
        ascendKey=ascend || (physicalModifiers&1);
        descendKey=descend || (physicalModifiers&2);
        boostKey=boostKey || (physicalModifiers&4);
        if (keys.selected == Gear::none && !keys.menu) keys.next(*this);
        const bool edge=gearEdges.primed && current.use && !gearEdges.prior.use &&
            !(current.next && !gearEdges.prior.next) && !(current.menu && !gearEdges.prior.menu);
        gearEdges.sample(current, keys, *this);
        flamePressed=customFlameKey && edge;
        flameHeld=customFlameKey && current.use && keys.held;
    }
    Input controls(gentity_t*) override {
        Input in=actionInput();
        const auto kind=in.selected==Gear::flame ? wristair163::Flame :
                        in.selected==Gear::rocket ? wristair163::Missile :
                        in.selected==Gear::bolt ? wristair163::Bolt : wristair163::Invalid;
        const DWORD cue=encounter && encounter->kind==static_cast<DWORD>(in.selected) ? encounter->seq : 0;
        const wristair163::Key key{uint32_t(pid),uint32_t(actor),0,uint32_t(epoch),uint32_t(area),uint32_t(cue)};
        if (hookHeld && commandHook && commandHook->item) {
            in.pickerHook=true; in.selected=Gear::hook; in.held=in.reel=true;
            in.pressSerial=hookPending ? ++keys.issued : 0;
            hookPending=false;
            playerWrist::use={};
        } else if (!playerWrist::hookInput(in,key,wristUnits)) playerWrist::observe(key,kind,wristUnits);
        in.separateMotor=true;
        in.ascend=ascendKey;
        in.boost=boostKey;
        in.descend=descendKey;
        in.units=wristUnits;
        return in;
    }
    void command(gentity_t*,const char* verb,const char* value) override{if(available)keys.dispatch(verb,value,*this);}
    bool view(gentity_t* e,GearView& v) override{
        if(!stateFor(e) || !e->client || e->health<=0)return false;
        v=shown;v.selected=keys.selected;v.menu=keys.menu;v.thrust=sim.jetActive;return true;
    }
    void present(gentity_t* e,Cue c,Vec a,Vec b) override {
        if (c==Cue::cable && commandHook && hookHeld && commandHook->item && wristUnits>0.f) {
            const float scale=1.f/wristUnits;
            store(a*scale,commandHook->start);store(b*scale,commandHook->end);
            commandHook->cableStamp=GetTickCount();
        }
        if (c==Cue::rocketLaunch && playerRocketLaunchPresented(*this)) return;
        emitCue(e,c,a,b,shown.left==Gear::hook,false,playerWrist::use.drawn);
    }
};
inline Traverse& traversal(){static Traverse p;return p;}
inline void syncTraversal(bool allowed,flamelive273::Stop reason,const char* module,unsigned long player,unsigned long tick,unsigned __int64 stamp){
    viewReader()=[](int n,GearView& v)->bool{
        SpPort* p=provider();return p && n>=0 && n<ENTITYNUM_WORLD && g_entities[n].inuse && p->view(&g_entities[n],v);
    };

    auto& t=traversal();
    if(provider() && provider()!=&t){t.suspend();return;}
    t.poll(allowed,reason,module,player,tick,stamp);
    provider()=&t;
}
inline void stopTraversal(const char* boundary=nullptr){
    auto& t=traversal();
    if(boundary)t.endFlight50(boundary);
    if(provider()==&t)provider()=nullptr;
    t.suspend();
}
}

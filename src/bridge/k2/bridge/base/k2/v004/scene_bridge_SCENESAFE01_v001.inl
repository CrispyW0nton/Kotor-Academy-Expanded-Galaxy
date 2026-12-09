// Included after the existing native story handback in the bridge translation unit.
bool scene_safe_npcs_owned(){
    const auto& npc=kja_enemy::runtime;
    for(const auto& slot:npc.owner.slot)
        if(kja_enemy::owning(slot.state))return true;
    return false;
}

// A native Choke or Dominion victim becomes uncommandable during impact.
// This check decides only the global cinematic handoff. The native actor still
// owns its queue, save, effect and any later grant of physical control.
static bool scene_safe_grip_impact(uint32_t id) {
    namespace grip = kja_grip_native;
    const int slot = kja_enemy::runtime.owner.find_owning(id);
    if (slot < 0 || slot >= int(kja_grip::Slots) || grip::failed) return false;
    const auto& seat = kja_enemy::runtime.owner.slot[slot];
    auto* pending = grip::dominion_candidates.find(id,seat.generation);
    if (pending && grip::dominion_lease_choke(*pending,seat.owner_epoch,GetTickCount64())) return true;
    const auto& g = kja_enemy::runtime.out.grants[slot];
    if (g.object_id != id || g.state != KJA_NPC_OWNED || g.hp <= 0 ||
        kja_companion::ally(g)) return false;
    const bool echo = kja_enemy::runtime.slot[slot].active_echo;
    const auto actor = kja_enemy_native::creature(id);
    grip::Applied effect{};
    if (!grip::read_applied(actor, effect) || !effect.valid || effect.ambiguous || !effect.id) return false;
    // A native hold can outlast steering and still explain uncommandability.
    if (grip::jka_grip && effect.caster == grip::out.player_id &&
        ((echo && grip::gripctrl_single(effect.spell, effect.status)) ||
         grip::dominion_status(effect.spell, effect.status))) return true;
    const auto& active = grip::out.grants[slot];
    if ((echo || active.spell == 32) && grip::gripctrl_spell(active.spell) && active.revision && active.caster == grip::out.player_id &&
        grip::seen[slot].generation == g.generation && kja_grip::key(active, g, uint32_t(slot)) &&
        grip::gripctrl_same_effect(slot, effect)) return true;
    const auto& cast = grip::cast_proof;
    if (!grip::grip_cast_current(GetTickCount64()) ||
        !grip::fresh_cast_candidate(uint32_t(slot), g, effect))
        return false;
    const bool single = echo && grip::gripctrl_single(cast.spell, effect.status) && cast.target == id;
    const bool dominion = grip::dominion_status(cast.spell, effect.status) &&
        grip::dominion_marker && grip::dominion_marker(cast.player, id);
    if (!single && !dominion) return false;
    if (effect.caster == cast.player && effect.spell == cast.spell) return true;
    if (effect.caster != grip::ObjectInvalid || effect.spell != ~0u) return false;
    uint32_t caster = grip::ObjectInvalid, spell = ~0u;
    return grip::read_cast_at(actor, caster, spell) && caster == cast.player && spell == cast.spell;
}

// A live native knockdown can make one combatant non-commandable. Match the
// accepted combat receipt to the current actor before interpreting that flag.
static bool scene_safe_knock(uint32_t id,const kja_enemy_native::Facts& f) {
    const auto& rt=kja_enemy::runtime;
    const int i=rt.owner.find_owning(id);
    if(i<0 || i>=7 || !f.valid || f.hp<=0 || f.area!=rt.area ||
       f.head!=kja_npc_core::HEAD_EMPTY || !rt.slot[i].active_echo) return false;
    const auto& g=rt.slot[i].grant;
    const auto& host=kja_forcepwr13::host;
    if(!host.enabled || host.epoch!=rt.out.host_epoch || host.area!=rt.area ||
       host.player!=rt.player || g.object_id!=id) return false;
    const auto& r=host.records[i];
    const auto now=kja::now(), freq=kja::frequency();
    if(!r.effect || r.target!=id || r.generation!=g.generation ||
       r.owner!=g.owner_epoch || !r.qpc || !freq || now<r.qpc ||
       now-r.qpc>freq*5/2) return false;
    kja_forcepwr13::Applied a{};
    if(!kja_forcepwr13::applied(kja_enemy_native::creature(id),a)) return false;
    if(a.valid ? (a.id!=r.effect || a.caster!=r.caster) :
       !(rt.slot[i].effects.mask & KJA_NPC_E_KNOCKDOWN)) return false;
    static uint64_t last[7]{};
    if(last[i]!=r.effect) {
        last[i]=r.effect;
        log("COMBATSCENE167 knock id=%08x gen=%u owner=%u effect=%llu caster=%08x scene_yield=0",
            id,g.generation,g.owner_epoch,r.effect,r.caster);
    }
    return true;
}

// Native action 0x3d runs AIActionSetPartyMovementState3. A script later
// in this member's queue belongs to the member. The per-actor update
// relinquishes that queue before mutating it. Real scene signals still
// yield the player and every NPC before dialogue, movies or cutscenes.
static bool scene_safe_party_movement(uint32_t id,const kja_enemy_native::Facts& f) {
    const auto& npc=kja_enemy::runtime;
    if(!f.valid || !f.scripted_queue || f.head!=0x3d || f.dialog_owner!=kja_enemy::DIALOG_NONE ||
        f.commandable!=1 || f.hp<=0 || f.area!=npc.area || !npc.peer_fresh ||
        kja_companion_native::party_index(id)<1) return false;
    const int i=npc.owner.find_owning(id);
    if(i<0 || !npc.slot[i].active_echo || !kja_companion::ally(npc.slot[i].grant)) return false;
    for(const auto& other:npc.slot) {
        const auto& g=other.grant;
        if(other.active_echo && g.state==KJA_NPC_OWNED && g.hp>0 && !kja_companion::ally(g) &&
            kja_enemy_native::is_enemy(id,g.object_id)) {
            static uint64_t last;
            const uint64_t now=GetTickCount64();
            if(now-last>=500) {
                log("PARTYQUEUE172 member=%08x hostile=%08x head=%02x next_script=1 global_handoff=0",id,g.object_id,f.head);
                last=now;
            }
            return true;
        }
    }
    return false;
}

// A target's stamped hostile Force impact is a per-actor combat effect.
static bool scene_safe_force_impact(uint32_t id,const kja_enemy_native::Facts& f) {
    const auto& rt=kja_enemy::runtime;
    const int i=rt.owner.find_owning(id);
    if(i<0||i>=7||!f.valid||f.hp<=0||f.area!=rt.area||f.head!=kja_npc_core::HEAD_EMPTY||
       f.scripted_queue||f.dialog_owner!=kja_enemy::DIALOG_NONE||!rt.player||
       !rt.out.host_epoch||!rt.slot[i].active_echo) return false;
    const auto& g=rt.slot[i].grant;
    if(g.object_id!=id||!g.generation||!g.owner_epoch||!kja_enemy_native::is_enemy(id,rt.player))
        return false;
    const auto c=kja_enemy_native::creature(id);
    if(!c)return false;
    uint64_t effect=0;
    uint32_t spell=~0u;
    __try {
        const auto count=*reinterpret_cast<const int*>(c+0x14c);
        const auto list=*reinterpret_cast<const uintptr_t* const*>(c+0x148);
        if(count<0||count>4096||(!list&&count))return false;
        for(int j=0;j<count;++j){
            const auto e=list[j];
            if(!e)continue;
            const auto type=*reinterpret_cast<const uint16_t*>(e+8);
            if((type!=0x14&&type!=60)||*reinterpret_cast<const uint32_t*>(e+0x18)!=rt.player)
                continue;
            const auto row=*reinterpret_cast<const uint32_t*>(e+0x1c);
            const bool repulse=kja_forcepwr13::offence01::repulse(row);
            const bool pull=type==0x14&&kja_forcepwr13::offence01::pull(row);
            const bool slam=type==0x14&&(row==310||row==311);
            // The HP observer can consume settling before the timed knock expires.
            // Keep the short settlement path for the synchronous callback and use
            // its exact effect receipt on later samples of the same live victim.
            const auto& paid=kja_forcepwr13::offence01::settling;
            const auto now=GetTickCount64();
            const bool unstamped=type==0x14&&row==~0u;
            const bool slam_contact=unstamped&&paid.kind==kjfp::slam&&paid.time&&
                now>=paid.time&&now-paid.time<=400&&paid.target==id&&paid.generation==g.generation&&
                kja_forcepwr13::offence01::area==rt.area&&kja_forcepwr13::offence01::player==rt.player&&
                kja_forcepwr13::offence01::epoch==rt.out.host_epoch;
            if(!repulse&&!pull&&!slam&&!unstamped)continue;
            const auto native_id=*reinterpret_cast<const uint64_t*>(e);
            if(!native_id)continue;
            const auto& held=kja_forcepwr13::offence01::held_slam::scene_contacts[i];
            const bool slam_effect=unstamped&&held.contact.matches(
                {c,id,g.generation,g.owner_epoch,rt.player,rt.area,rt.out.host_epoch},native_id);
            if(!repulse&&!pull&&!slam&&!slam_contact&&!slam_effect)continue;
            effect=native_id;
            spell=slam_effect?held.row:slam_contact?paid.spell:row;
            break;
        }
    } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
    if(!effect)return false;
    struct Note {uint64_t effect;uint32_t host,owner;};
    static Note last[7]{};
    if(last[i].effect!=effect||last[i].host!=rt.out.host_epoch||last[i].owner!=g.owner_epoch){
        last[i]={effect,rt.out.host_epoch,g.owner_epoch};
        log("CASTCONTROL241 combat_impact row=%u target=%08x gen=%u owner_epoch=%u effect=%llu scene_yield=0",
            spell,id,g.generation,g.owner_epoch,effect);
    }
    return true;
}

// A pending row-32 victim can have a live choke below the original native
// knockdown. This explains an empty combat queue for scene arbitration only.
static bool scene_safe_pending_dominion(unsigned i,const kja_enemy_native::Facts& f) {
    namespace grip = kja_grip_native;
    auto& rt=kja_enemy::runtime;
    const auto& seat=rt.owner.slot[i];
    const auto& g=rt.out.grants[i];
    const auto& cast=grip::cast_proof;
    if(!f.valid||f.commandable!=0||f.combat_state!=1||f.head!=kja_npc_core::HEAD_EMPTY||
       f.scripted_queue||f.dialog_owner!=kja_enemy::DIALOG_NONE||f.hp<=0||f.area!=rt.area||
       g.state!=KJA_NPC_OWNED||g.hp<=0||!g.owner_epoch||g.object_id!=seat.object_id||
       g.generation!=seat.generation||g.owner_epoch!=seat.owner_epoch||kja_companion::ally(g)||
       !rt.slot[i].active_echo||cast.spell!=32) return false;
    const auto* candidate=grip::dominion_candidates.find(g.object_id,g.generation);
    if(!candidate||candidate->consumed||candidate->rebind.retired||candidate->slot!=int(i)||
       candidate->owner!=g.owner_epoch||!candidate->readable||!candidate->knockdown||
       cast.landed>=grip::GripCtrlDominionLimit) return false;
    const auto& active=grip::out.grants[i];
    if(active.authorized&&kja_grip::key(active,g,i))return false;

    const auto now=GetTickCount64();
    grip::GroundEffects ground{};
    grip::Applied effect{};
    uint32_t edge=0, mask=0;
    const char* reason="scope";
    const auto qualifies=[&] {
        if(!grip::grip_cast_current(now)||!grip::dominion_lease_scope()||
           !kja_enemy_ownership::seat_live(g,rt.slot[i].status,g.object_id,g.generation,
               kja_npc::now(),kja_npc::frequency()))return false;
        reason="press";
        const auto input=grip::return_publish?grip::return_publish():grip::dominion_fresh::Witness{};
        edge=input.edge;
        if(!kja_dominion_return::token(edge)||
           (input.why!=grip::dominion_fresh::ProofReason::original&&!input.transient()))return false;
        const auto actor=kja_enemy_native::creature(g.object_id);
        reason="identity";
        if(!grip::dominion_lease_identity(*candidate,actor,f))return false;
        reason="read_fault";
        if(!grip::read_applied(actor,effect,true,&ground))return false;
        reason="dominant_or_knock";
        mask=rt.read_effects(actor);
        const bool down=(mask&KJA_NPC_E_KNOCKDOWN)!=0;
        if(kja_enemy_native::faulted||(mask&(grip::DominionHardEffects&~KJA_NPC_E_KNOCKDOWN))||
           (ground.dominant!=0&&ground.dominant!=7&&ground.dominant!=14)||
           (ground.dominant==14&&!down)||!ground.knock.matches(candidate->knockdown,down))return false;
        reason="effect";
        if(!effect.valid||effect.ambiguous||effect.status!=7||!candidate->fresh(effect.id))return false;
        uint32_t caster=effect.caster, spell=effect.spell;
        if(caster==grip::ObjectInvalid&&spell==~0u&&!grip::read_cast_at(actor,caster,spell))return false;
        if(caster!=cast.player||spell!=32||!grip::dominion_marker||
           !grip::dominion_marker(cast.player,g.object_id))return false;
        reason="confirmed";
        return true;
    };
    const bool explained=qualifies();
    struct Note {uint32_t epoch,cast,owner;const char* reason;uint64_t effect;};
    static Note notes[KJA_NPC_SLOTS]{};
    auto& note=notes[i];
    if(note.epoch!=cast.epoch||note.cast!=cast.id||note.owner!=g.owner_epoch||
       note.reason!=reason||note.effect!=effect.id){
        note={cast.epoch,cast.id,g.owner_epoch,reason,effect.id};
        log("DOMINIONHANDOFF263 scene frame=%u host=%u area=%08x caster=%08x cast=%u press=%u edge=%08x "
            "slot=%u target=%08x gen=%u owner=%u result=%s dominant=%u status=%u effect=%016llx "
            "baseline=%016llx knock=%016llx pre_knock=%016llx mask=%08x queue=%d head=%08x dialog=%08x combat=%d",
            frame,cast.epoch,cast.area,cast.player,cast.id,cast.press,edge,i,g.object_id,g.generation,g.owner_epoch,
            reason,unsigned(ground.dominant),effect.status,(unsigned long long)effect.id,
            (unsigned long long)candidate->before,(unsigned long long)ground.knock.uid,
            (unsigned long long)candidate->knockdown,mask,int(f.scripted_queue),f.head,f.dialog_owner,f.combat_state);
    }
    return explained;
}

// knock runs out, the hound is still not commandable while K2 recovers it (effect mask already 0, queue empty, no dialogue).
// None of the four reasons below holds any longer, so the hound was taken for an actor of a scripted scene (SCENECAST140
// handoff, signals=32) and the player and every NPC went back to K2. An owned enemy whose uncommandable state was explained
// stays explained for SceneAfter50Ms of live play after the last explained frame, while alive with an empty queue.
// Time is counted per call and capped at 100 ms a call, so a pause or a menu does not use the window up.


struct SceneAfter50{uint32_t id,generation,owner;uint64_t seen,spent;int noted;};
constexpr uint64_t SceneAfter50Ms=6000;
static SceneAfter50& sceneafter50_slot(unsigned i){static SceneAfter50 a[KJA_NPC_SLOTS]{};return a[i<KJA_NPC_SLOTS?i:0];}
static void sceneafter50_mark(unsigned i,uint32_t id,uint32_t generation,uint32_t owner){
    if(i>=KJA_NPC_SLOTS)return;
    auto& a=sceneafter50_slot(i);
    a.id=id;a.generation=generation;a.owner=owner;a.seen=GetTickCount64();a.spent=0;a.noted=0;
}
static bool sceneafter50_recovering(unsigned i,uint32_t id,uint32_t generation,uint32_t owner,const kja_enemy_native::Facts& f){
    if(i>=KJA_NPC_SLOTS)return false;
    auto& a=sceneafter50_slot(i);
    if(!a.seen||a.id!=id||a.generation!=generation||a.owner!=owner||!f.valid||f.hp<=0||f.head!=kja_npc_core::HEAD_EMPTY)return false;
    const uint64_t now=GetTickCount64(),step=now>a.seen?now-a.seen:0;
    a.spent+=step<100?step:100;a.seen=now;
    if(a.spent>SceneAfter50Ms){
        if(a.noted!=2){a.noted=2;log("SCENEAFTER50 expired id=%08x gen=%u spent_ms=%llu (still not commandable: treated as a scene)",id,generation,(unsigned long long)a.spent);}
        return false;
    }
    if(a.noted!=1){a.noted=1;log("SCENEAFTER50 recovering id=%08x gen=%u owner=%u window_ms=%llu scene_yield=0",id,generation,owner,(unsigned long long)SceneAfter50Ms);}
    return true;
}
// His custom Force power (spell 320,
// kjfd_cast) left kath hound 0x2a uncommandable 1.6 s later; no reason above covers that power. An owned enemy that is not
// commandable within CastWindow50Ms of an accepted player cast (INPUT02, force_DROIDWHEEL01) is explained and starts the
// SCENEAFTER50 window. A queued script or dialogue owner on the enemy still yields at once (tested here and by the caller).
#ifndef KJA_CASTWINDOW50_DEFINED
#define KJA_CASTWINDOW50_DEFINED
namespace kja_castwindow50{inline uint64_t player_cast_at=0;inline uint32_t spell=~0u;}
#endif
constexpr uint64_t CastWindow50Ms=10000;
static bool castwindow50_explains(unsigned i,uint32_t id,uint32_t generation,const kja_enemy_native::Facts& f){
    const uint64_t at=::kja_castwindow50::player_cast_at,now=GetTickCount64();
    if(!at||now<at||now-at>CastWindow50Ms||!f.valid||f.hp<=0||f.head!=kja_npc_core::HEAD_EMPTY||
       f.scripted_queue||f.dialog_owner!=kja_enemy::DIALOG_NONE)return false;
    static uint64_t noted_at[KJA_NPC_SLOTS]{};static uint32_t noted_id[KJA_NPC_SLOTS]{};
    if(i<KJA_NPC_SLOTS&&(noted_at[i]!=at||noted_id[i]!=id)){noted_at[i]=at;noted_id[i]=id;
        log("CASTWINDOW50 explained id=%08x gen=%u spell=%u since_cast_ms=%llu scene_yield=0",id,generation,
            ::kja_castwindow50::spell,(unsigned long long)(now-at));}
    return true;
}

#ifndef KJA_PLAYFIX57_DEFINED // Shared state; defined by whichever of its two users comes first
#define KJA_PLAYFIX57_DEFINED
namespace kja_playfix57{inline bool queue=true,zero_z=true,cast=true,loaded=false;inline unsigned queue_releases=0,zero_z_refused=0,cast_releases=0;
    inline kja_vec3 good{};inline uint32_t good_id=0,good_area=0;inline uint64_t good_at=0;}
#endif
bool scene_safe_scripted_actor(){
    const auto& npc=kja_enemy::runtime;
    for(const auto& slot:npc.owner.slot){
        if(!kja_enemy::owning(slot.state))continue;
        kja_enemy_native::Facts facts{};
        if(!kja_enemy_native::facts(slot.object_id,facts,false))continue;
        if(scene_safe_party_movement(slot.object_id,facts))continue;
        // with a script-queued action and NO dialogue owner (COMBATSCENE167 native_queue queue=1 dialog=7f000000) was taken for a
        // scene, so the player and every NPC went back to K2). Such an NPC goes back to K2 alone; the player stays in JKA. A dialogue
        // owner, cutscene, stunt, movie or approach still yields everything. Off switch: [kja] playfix57_queue=0 in kja_bridge.ini.

        if(kja_playfix57::queue&&facts.scripted_queue&&facts.dialog_owner==kja_enemy::DIALOG_NONE&&GetCurrentThreadId()==game_thread){
            const auto pf57_i=static_cast<unsigned>(&slot-&npc.owner.slot[0]);
            static uint32_t pf57_last_id[KJA_NPC_SLOTS]{};static uint64_t pf57_last_at[KJA_NPC_SLOTS]{};
            const uint64_t pf57_now=GetTickCount64();++kja_playfix57::queue_releases;
            if(pf57_i<KJA_NPC_SLOTS&&(pf57_last_id[pf57_i]!=slot.object_id||pf57_now-pf57_last_at[pf57_i]>=2000)){
                pf57_last_id[pf57_i]=slot.object_id;pf57_last_at[pf57_i]=pf57_now;
                log("PLAYFIX57 queue_release id=%08x slot=%u head=%08x n=%u player_stays=1 (script-queued action, no dialogue owner: this NPC alone goes back to K2)",
                    slot.object_id,pf57_i,facts.head,kja_playfix57::queue_releases);}
            if(pf57_i<KJA_NPC_SLOTS){kja_enemy::runtime.release(int(pf57_i),KJA_NPC_R_SCRIPTED);continue;}
        }
        if(facts.scripted_queue||facts.dialog_owner!=kja_enemy::DIALOG_NONE) {
            static uint32_t lastFrame=~0u;
            if(lastFrame!=frame) {
                lastFrame=frame;
                log("COMBATSCENE167 native_queue id=%08x queue=%d head=%08x dialog=%08x",slot.object_id,
                    int(facts.scripted_queue),facts.head,facts.dialog_owner);
            }
            return true;
        }
        if(!facts.commandable) {
            const auto index=static_cast<unsigned>(&slot-&npc.owner.slot[0]);
            if(scene_safe_knock(slot.object_id,facts)||scene_safe_force_impact(slot.object_id,facts)){
                sceneafter50_mark(index,slot.object_id,slot.generation,slot.owner_epoch);continue;}
            if(!scene_safe_grip_impact(slot.object_id)&&!scene_safe_pending_dominion(index,facts)) {
                if(sceneafter50_recovering(index,slot.object_id,slot.generation,slot.owner_epoch,facts))continue;
                if(castwindow50_explains(index,slot.object_id,slot.generation,facts)){
                    sceneafter50_mark(index,slot.object_id,slot.generation,slot.owner_epoch);continue;}
                static uint32_t last_id=~0u, last_frame=0;
                if(last_id!=slot.object_id || frame-last_frame>120) {
                    log("SCENECAST140 handoff id=%08x cmd=%d head=%08x combat=%d",slot.object_id,facts.commandable,facts.head,facts.combat_state);
                    last_id=slot.object_id;last_frame=frame;
                }
                // left a companion not commandable with no action (K2 knockdown) -> SCENECAST140 -> the player and every NPC went to K2).
                // Such an NPC goes back to K2 alone; the player stays in JKA. Dialogue / cutscene / movie still yield everything.
                // Off switch: [kja] playfix57_cast=0 in kja_bridge.ini.

                if(kja_playfix57::cast&&GetCurrentThreadId()==game_thread&&index<KJA_NPC_SLOTS){
                    static uint32_t pf57c_last_id=~0u;static uint64_t pf57c_last_at=0;const uint64_t pf57c_now=GetTickCount64();
                    ++kja_playfix57::cast_releases;
                    if(pf57c_last_id!=slot.object_id||pf57c_now-pf57c_last_at>=2000){pf57c_last_id=slot.object_id;pf57c_last_at=pf57c_now;
                        log("PLAYFIX57 cast_release id=%08x slot=%u head=%08x combat=%d n=%u player_stays=1 (not commandable, no dialogue: e.g. knocked down by a grenade; this NPC alone goes back to K2)",
                            slot.object_id,index,facts.head,int(facts.combat_state),kja_playfix57::cast_releases);}
                    kja_enemy::runtime.release(int(index),KJA_NPC_R_SCRIPTED);continue;
                }
                return true;
            }
            sceneafter50_mark(index,slot.object_id,slot.generation,slot.owner_epoch);
            struct GripSceneNote { uint32_t host, cast, actor, owner, generation, revision; };
            static GripSceneNote notes[KJA_NPC_SLOTS]{};
            // The range loop binds slot by reference to the owning array.
            auto& note = notes[index];
            namespace grip = kja_grip_native;
            const uint32_t cast = grip::cast_proof.id;
            const auto& grant = grip::out.grants[index];
            const uint32_t revision =
                grip::out.host_epoch == npc.out.host_epoch && grant.slot == index &&
                grant.id == slot.object_id && grant.owner_epoch == slot.owner_epoch &&
                grip::seen[index].generation == slot.generation ? grant.revision : 0;
            if (note.host != npc.out.host_epoch || note.cast != cast ||
                note.actor != slot.object_id || note.owner != slot.owner_epoch ||
                note.generation != slot.generation || note.revision != revision) {
                note = {npc.out.host_epoch,cast,slot.object_id,slot.owner_epoch,slot.generation,revision};
                log("SCENECAST140 grip_effect id=%08x cast=%u commandable=%d",slot.object_id,cast,facts.commandable);
            }
        }
    }
    return false;
}

const char* scene_safe_module(){
    return handoff.actor.valid&&memchr(handoff.actor.module,0,sizeof handoff.actor.module)
        ?handoff.actor.module:"";
}

uint64_t scene_safe_grace(const char* module){
    for(const auto& entry:kja_scene_safe::entry_modules)
        if(!_stricmp(entry.name,module))return entry.grace_ms;
    return kja_scene_safe::entry_ms;
}

bool scene_safe_protected(const char* module,const char* tag){
    for(const auto& actor:kja_scene_safe::protected_actors)
        if(actor.module[0]&&!_stricmp(actor.module,module)
           &&(!strcmp(actor.tag,"*")||!_stricmp(actor.tag,tag)))return true;
    return false;
}

bool scene_safe_admit_npc(const char* module,const char* tag){
    return kja_scene_safe::admit_npc(scene_safe_guard.decision.allows(),
        control.requested&&control.active&&output.player_owner==KJA_OWNER_JA,
        tag&&scene_safe_protected(module,tag));
}

void scene_safe_release_npcs(uint32_t reason,kja_enemy::DroidChurnDetail detail={},
                             kja_enemy::DroidChurnSite site=kja_enemy::DroidChurnSite::here()){
    if(!scene_safe_npcs_owned())return;
    kja_enemy::runtime.release_all_scene_safe(reason,detail,site,"scene_safe");
    log("SCENESAFE01 npc_release module=%s frame=%u reason=%u remaining=%d",
        scene_safe_module(),frame,reason,int(scene_safe_npcs_owned()));
}

// K2 only. The retail script owns every phase, with one transition for an
// ECHANI01 contact or cast veto that did not reach K2's own violation handler.
bool scene_safe_atris_fence(const char* module) {
    static bool tracking = false;
    static uint32_t epoch = 0;
    static uint32_t weapons = 0, casts = 0;
    if (_stricmp(module, "262tel") != 0) {
        tracking = false;
        return false;
    }

    namespace tk = kja_testkit_native;
    namespace rules = kja_echani;
    tk::Vm vm{};
    if (!native_enabled || tk::open(vm) != tk::Open::ok || !kja_sabergui_native::globals_handlers(vm))
        return true;
    int phase = -1;
    if (!kja_sabergui_native::vm_get_number(vm, "KJA_ATR_DUEL", phase) || phase < 0)
        return true;

    const auto& fight = kja_echani_native::runtime;
    const auto currentWeapons = fight.vetoes[rules::V_WEAPON];
    const auto currentCasts = fight.casts_locked;
    if (!tracking || epoch != handoff.epoch || phase == 11 || phase == 12) {
        tracking = true;
        epoch = handoff.epoch;
        weapons = currentWeapons;
        casts = currentCasts;
    } else if (phase == 2 && (weapons != currentWeapons || casts != currentCasts)) {
        if (!kja_sabergui_native::vm_set_number(vm, "KJA_ATR_DUEL", 14))
            return true;
        phase = 14;
        log("ATRISFIX01 forfeit bridge weapon=%d cast=%d",
            int(weapons != currentWeapons), int(casts != currentCasts));
    }
    return phase == 11 || phase == 12 || phase == 13 || phase == 14
        || phase == 3 || phase == 4 || phase == 5 || phase == 9;
}

static void follow58_sample(const kja_script::Sample& s);
// Bind the MODRT visit where tick establishes it.
struct EntryClock62Visit {
    uint32_t modrt_visit=0, handoff_epoch=0, actor=0;
    bool tainted=false, logged=false;
};
static EntryClock62Visit entryclk62_visit;
void entryclk62_bind(){
    if(entryclk62_visit.modrt_visit==module_rt.visit)return;
    entryclk62_visit={module_rt.visit,handoff.epoch,handoff.actor.id,!handoff.actor.valid,false};
}

uint64_t entryclk62_overlap(const kja_script::Sample& script,const char* module,
        uint64_t now,uint64_t visit,uint64_t grace,uint32_t signals,bool requested,bool world_ready){
    auto& v=entryclk62_visit;
    if(!v.modrt_visit||v.modrt_visit!=module_rt.visit)return 0;
    if(!world_ready||signals||v.handoff_epoch!=handoff.epoch||v.actor!=handoff.actor.id)
        v.tainted=true;
    if(v.tainted||!requested||grace!=kja_scene_safe::entry_ms||
        !module_rt.ready()||module_rt.terminal||!module_rt.armed||!module_rt.settled||
        !module_rt.raw_valid||module_rt.raw_loading||module_rt.snapshot_lost_at||
        module_rt.raw_reason||module_rt.scene_reason||module_rt.scene_seen||module_rt.last_story_reason||
        kja_script::reason(script,true)!=KJA_SCRIPT_NONE||script.player_id!=v.actor||
        module_rt.area!=handoff.actor.area||_stricmp(module_rt.module,module)||
        !scene_safe_guard.have_visit||scene_safe_guard.visit!=visit||
        scene_safe_guard.signals||scene_safe_guard.clearing)return 0;
    const uint64_t from=std::max<uint64_t>(module_rt.entered_at,module_rt.entry_scene.quiet_since);
    const uint64_t legacy=scene_safe_guard.entry_at;
    if(!from||from>=legacy||legacy>now||now-legacy>=grace)return 0;
    if(!v.logged){
        const uint64_t old_remaining=grace-(now-legacy);
        const uint64_t new_remaining=now-from<grace?grace-(now-from):0;
        log("ENTRYCLK62 v001 module=%s modrt_entered_ms=%llu scene_grace_from=%llu saved_ms=%llu",
            module,static_cast<unsigned long long>(module_rt.entered_at),
            static_cast<unsigned long long>(from),
            static_cast<unsigned long long>(old_remaining-new_remaining));
        v.logged=true;
    }
    return from;
}

void scene_safe_sample(const kja_script::Sample& script,bool pre_consumer){
    static bool busy=false;
    if(GetCurrentThreadId()!=game_thread||busy)return;
    struct ClearBusy { bool& value; ~ClearBusy(){value=false;} } reset{busy};
    busy=true;
    const char* module=scene_safe_module();
    const bool world_ready=*module&&!script.loading&&!script.no_world&&!script.fault;
    follow58_sample(script);
    const bool requested=control.requested||(gui03_enabled&&gui03_read());
    const bool player_owned=handoff.managed||control.active||control.motion.active||
        output.player_owner==KJA_OWNER_JA||classic_gameplay||party02.pending;
    const bool atris_pending = scene_safe_atris_fence(world_ready && requested ? module : "");
    const uint32_t signals=((script.approach||atris_pending)?kja_scene_safe::pending:0u)|
        ((script.client_dialogue||script.server_dialogue)?kja_scene_safe::dialogue:0u)|
        (script.cutscene?kja_scene_safe::cutscene:0u)|(script.stunt?kja_scene_safe::stunt:0u)|
        (script.movie?kja_scene_safe::movie:0u)|
        ((world_ready&&scene_safe_scripted_actor())?kja_scene_safe::scripted_actor:0u)|
        (pre_consumer?kja_scene_safe::consumer:0u);
    const uint32_t previous=scene_safe_guard.signals;
    const bool was_allowed=scene_safe_guard.decision.allows();
    const uint64_t visit=(uint64_t(handoff.epoch)<<32)|handoff.actor.area;
    // The hand-off epoch also counts up when the party leader changes. Same module visit, so the entry wait is not due again.
    static uint32_t load355=0;
    if(world_ready&&load355&&load355==module_rt.epoch&&scene_safe_guard.have_visit&&scene_safe_guard.visit!=visit){
        log("TAB355 leader change keeps the scene clock module=%s epoch=%u",module,load355);
        scene_safe_guard.visit=visit;
    }
    load355=module_rt.epoch;
    const uint64_t now=GetTickCount64(), grace=scene_safe_grace(module);
    const uint64_t overlap=entryclk62_on
        ?entryclk62_overlap(script,module,now,visit,grace,signals,requested,world_ready):0;
    const auto decision=scene_safe_guard.update({now,visit,grace,
        signals,requested,world_ready,player_owned||scene_safe_npcs_owned(),overlap});
    if(previous!=signals||was_allowed!=decision.allows())
        log("SCENESAFE01 state module=%s frame=%u signals=%u cause=%u requested=%d "
            "approach=%d server_dialogue=%d client_dialogue=%d cutscene=%d stunt=%d movie=%d "
            "consumer=%d fault=%d mode=%u",
            module,frame,signals,unsigned(decision.cause),int(requested),int(script.approach),
            int(script.server_dialogue),int(script.client_dialogue),int(script.cutscene),int(script.stunt),
            int(script.movie),int(pre_consumer),int(script.fault),script.mode);
    if(decision.watchdog)
        log("SCENESAFE01 watchdog module=%s frame=%u signals=%u timeout_ms=%u",
            module,frame,signals,unsigned(kja_scene_safe::watchdog_ms));
    if(!decision.release)return;
    scene_safe_release_npcs(!requested?KJA_NPC_R_LIVE_OFF:
        (script.loading||script.no_world)?KJA_NPC_R_LOAD:script.fault?KJA_NPC_R_FAULT:KJA_NPC_R_SCRIPTED,
        {"signals,cause,watchdog,requested",signals,unsigned(decision.cause),decision.watchdog,requested});
    if(!player_owned)return;
    // In a live story, native already has the authoritative transform. Release
    // without projecting a JA pose into the scene or waiting for a peer ack.
    if(signals||decision.watchdog){
        party02.pending=false;
        handoff.tx.request.reserved=0;
        pose_stream.owner(false);
        classic_gameplay=classic_cursor=classic_hold_queue=false;
        k1intro_native_scene(script.stunt?HandoffReason::stunt:
            (script.cutscene||script.movie)?HandoffReason::cutscene:
            HandoffReason::dialogue,host,output);
    }
}

// ActionStartConversation (0066ad10) sets the
// "conversation pending" mark (+0xcc) and queues 0x18 on the speaker. CSWSDialog::ExecuteQueued (00545760) returns success without
// opening anything when the owner still has a dialog or its file does not load, and the mark then stays: JKA mode waits, doors to other
// areas are refused, and MainLoop (00533830) skips the fade after the next load. Here: the request is started once more, then the mark is
// cleared with the engine's own SetUIMode(0) (007ceb80), which also brings the picture back.
struct Talk355Request { uint32_t caller=0x7f000000u,target=0x7f000000u; int priv=0; char conv[33]{}; };
Talk355Request talkRequest355;
// A conversation a script queued on the PLAYER is watched until a dialogue opens (see talk53Tick).
struct Talk53Watch { Talk355Request q; uint64_t armed_at=0,calm_ms=0; bool armed=false,bound=false,ja_seen=false,seen_q=false,entry56=false,cleared56=false; char module[64]{}; };
// TALK53 guard: IsDead of a server creature (vtable +0x94, as K2's animator calls it); a fault counts as dead (no start).
bool talk53Dead(uintptr_t c){
    __try{return reinterpret_cast<int(__thiscall*)(uintptr_t)>(*reinterpret_cast<uintptr_t*>(*reinterpret_cast<uintptr_t*>(c)+0x94))(c)!=0;}
    __except(EXCEPTION_EXECUTE_HANDLER){return true;}
}
Talk53Watch talk53Watch;
// game"): TALK53 also watches an NPC's ask to the player; a request asked while the area loads or in its first talk56_entry_ms is
// always started when lost / stuck (whoever owned the player); outside entry a lost request is started unless a script cleared its
// caller's or target's actions after the ask. [kja] talk56_universal (1; 0 = TALK53 as before), talk56_entry_ms (8000).

bool talk57_on=true;bool talk57_told=false; // (patch_talk57_v001): [kja] talk57_hook_start
bool cell60_on=true;uint64_t cell60_at=0;unsigned cell60_runs=0; /* [kja] cell60_202tel */ bool talk56_on=true;unsigned talk56_entry_ms=8000;uint64_t talk56_area_at=0;uintptr_t talk56_clear_orig=0;unsigned talk56_clears=0;
static bool follow58_on=true; // [kja] follow58_stale_owner
static bool follow58_owner_closed(uint32_t id,uintptr_t body,const kja_enemy_native::Facts& f);
void talk56_configure(const wchar_t* ini){
    follow58_on=GetPrivateProfileIntW(L"kja",L"follow58_stale_owner",1,ini)!=0;
    kja_enemy_native::follow58_stale_owner=follow58_on?follow58_owner_closed:nullptr;
    log("FOLLOW58 v001 config stale_owner=%d",int(follow58_on));
    talk56_on=GetPrivateProfileIntW(L"kja",L"talk56_universal",1,ini)!=0;
    talk57_on=GetPrivateProfileIntW(L"kja",L"talk57_hook_start",1,ini)!=0;log("TALK57 v001 config hook_start=%d",int(talk57_on));
    const int e=int(GetPrivateProfileIntW(L"kja",L"talk56_entry_ms",8000,ini));talk56_entry_ms=unsigned(e<0?0:e>60000?60000:e);
    log("TALK56 v001 config universal=%d entry_ms=%u",int(talk56_on),talk56_entry_ms); cell60_on=GetPrivateProfileIntW(L"kja",L"cell60_202tel",1,ini)!=0;log("CELL60 v001 config on=%d",int(cell60_on));
}
bool talk56Keep(const Talk53Watch& w){return talk56_on&&(w.entry56||!w.cleared56);}
// (patch_talk57_v001, #13): our VERT02 hook owns 0x00545760 (jmp -> its dialogue observer -> original). The restart may
// call through that one detour; any other pattern is refused and logged. [kja] talk57_hook_start (1; 0 = refuse as before).
bool talk57Callable(const unsigned char* pre){
    const auto* p=reinterpret_cast<const unsigned char*>(0x545760);
    const char* why=nullptr;uintptr_t target=0;
    __try{
        if(!memcmp(p,pre,4)){if(!talk57_told){talk57_told=true;log("TALK57 v001 dialogue start path=%s target=%08x","original",0u);}return true;}
        if(!talk57_on)why="switched_off";
        else if(p[0]!=0xe9)why="foreign_bytes";
        else{
            int32_t rel=0;memcpy(&rel,p+1,4);target=0x545760u+5u+uintptr_t(intptr_t(rel));
            HMODULE mine=nullptr,theirs=nullptr;
            const DWORD fl=GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT;
            if(!GetModuleHandleExW(fl,reinterpret_cast<LPCWSTR>(&talk57Callable),&mine)||
               !GetModuleHandleExW(fl,reinterpret_cast<LPCWSTR>(target),&theirs)||mine!=theirs)why="foreign_jump";
        }
        if(!why){if(!talk57_told){talk57_told=true;log("TALK57 v001 dialogue start path=%s target=%08x","bridge_hook",unsigned(target));}return true;}
        log("TALK57 v001 start refused why=%s bytes=%02x %02x %02x %02x %02x",why,p[0],p[1],p[2],p[3],p[4]);
    }__except(EXCEPTION_EXECUTE_HANDLER){log("TALK57 v001 start refused why=%s bytes=%02x %02x %02x %02x %02x","fault",0,0,0,0,0);}
    return false;
}
// Script command ClearAllActions (routine 9) on OBJECT_SELF (+8 of the command implementer, as talkRemember355 reads the caller).
int __fastcall talk56ClearCmd(uintptr_t cmds,void*,int id,int argc){
    uint32_t self=0;
    __try{self=*reinterpret_cast<const uint32_t*>(cmds+8);}__except(EXCEPTION_EXECUTE_HANDLER){self=0;}
    const int r=reinterpret_cast<int(__thiscall*)(uintptr_t,int,int)>(talk56_clear_orig)(cmds,id,argc);
    auto& w=talk53Watch;
    if(w.armed&&self&&self!=0x7f000000u&&(self==w.q.caller||self==w.q.target)&&!w.cleared56){
        w.cleared56=true;++talk56_clears;
        log("TALK56 v001 script_clear obj=%08x caller=%08x target=%08x conv=%s entry=%d ms_after_ask=%u clears=%u",self,w.q.caller,
            w.q.target,w.q.conv,int(w.entry56),unsigned(GetTickCount64()-w.armed_at),talk56_clears);
    }
    return r;
}
uint32_t talk53Player=0x7f000000u; // the player's server id, refreshed every talk355 frame
void talk53Arm(const Talk355Request& q){
    if(q.caller==0x7f000000u||talk53Player==0x7f000000u)return;
    if(q.caller!=talk53Player&&!(talk56_on&&q.target==talk53Player))return; // An NPC's ask to the player is watched too
    talk53Watch={};talk53Watch.q=q;talk53Watch.armed_at=GetTickCount64();talk53Watch.armed=true;
    talk53Watch.entry56=talk56_on&&(!talk56_area_at||talk53Watch.armed_at-talk56_area_at<talk56_entry_ms); // Asked on entry
}

uintptr_t talkObject355(uint32_t id){
    __try{
        const auto s=kja_cb_native::server();
        const uintptr_t raw=s&&id&&id!=0x7f000000u?reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uint32_t)>(0x51c0a0)(s,id):0;
        return raw?(*reinterpret_cast<uintptr_t(__thiscall**)(uintptr_t)>(*reinterpret_cast<uintptr_t*>(raw)+0x10))(raw):0;
    }__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
const uint32_t* talkQueued355(uintptr_t object,uint32_t op){
    __try{return object?reinterpret_cast<const uint32_t*(__thiscall*)(uintptr_t,uint32_t)>(0x53f560)(object,op):nullptr;}
    __except(EXCEPTION_EXECUTE_HANDLER){return nullptr;}
}
// A party follower can keep the native dialog owner (+0x54) of a finished
// conversation; every JA regrant is then refused "dialog" for the rest of the area (Canderous after the Upper City North Banter).

static uint32_t follow58_frame=0;static unsigned follow58_quiet=0;static uint32_t follow58_logged[2][2]{};
static bool follow58_snapshot(uintptr_t object,uint32_t& owner,bool& pending){ // same reciprocal read as scripted_DLG01 / GH22
    if(!object)return false;
    __try{owner=*reinterpret_cast<const uint32_t*>(object+0x54);
        pending=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uint32_t)>(0x53f560)(object,0x18)!=0;return true;}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
static void follow58_sample(const kja_script::Sample& s){
    if(!follow58_on)return;
    const bool quiet=!s.loading&&!s.no_world&&!s.fault&&!s.server_dialogue&&!s.client_dialogue&&!s.approach&&
        !s.stunt&&!s.movie&&!s.cutscene;
    if(!quiet){follow58_quiet=0;follow58_frame=0;return;}
    if(frame!=follow58_frame&&follow58_quiet<2)++follow58_quiet;
    follow58_frame=frame;
}
static bool follow58_owner_closed(uint32_t id,uintptr_t body,const kja_enemy_native::Facts& f){
    if(!follow58_on||GetCurrentThreadId()!=game_thread||follow58_quiet<2||follow58_frame!=frame)return false;
    if(f.dialog_owner==kja_enemy_native::OBJECT_INVALID||f.dialog_owner==id||f.hp<=0||f.commandable!=1||f.scripted_queue)return false;
    const int party=kja_companion_native::party_index(id);
    if(party!=1&&party!=2)return false;
    uint32_t raw=0;bool pending=true;
    if(!follow58_snapshot(body,raw,pending)||raw!=f.dialog_owner||pending)return false;
    const uintptr_t ob=talkObject355(f.dialog_owner);
    uint32_t oo=0;bool op=true;
    if(ob&&(!follow58_snapshot(ob,oo,op)||oo!=kja_enemy_native::OBJECT_INVALID||op))return false;
    auto& L=follow58_logged[party-1];
    if(L[0]!=id||L[1]!=f.dialog_owner){L[0]=id;L[1]=f.dialog_owner;
        log("FOLLOW58 v001 closed_owner id=%08x owner=%08x party=%d owner_object=%d area=%08x frame=%u",id,f.dialog_owner,party,
            int(ob!=0),f.area,frame);}
    return true;
}
void talkRemember355(uintptr_t cmds){
    __try{
        if(*reinterpret_cast<int*>(cmds+4)!=1)return;
        const auto caller=*reinterpret_cast<uint32_t*>(cmds+8);
        const auto* r=talkQueued355(talkObject355(caller),0x18);
        if(!r)return;
        Talk355Request q;
        q.caller=caller;
        q.target=r[0x38/4];
        const auto text=r[0x3c/4]?*reinterpret_cast<const char* const*>(r[0x3c/4]):nullptr;
        for(int i=0;text&&i<32&&text[i];++i)q.conv[i]=text[i];
        q.priv=int(r[0x40/4]);
        if(q.caller!=talkRequest355.caller||q.target!=talkRequest355.target||strcmp(q.conv,talkRequest355.conv))
            log("TALK355 asked caller=%08x target=%08x conv=%s private=%d",q.caller,q.target,q.conv,q.priv);
        talkRequest355=q;talk53Arm(q); // (#10)
    }__except(EXCEPTION_EXECUTE_HANDLER){}
}
int __fastcall talkCommand355(uintptr_t cmds,void*,int id,int argc){
    const int result=reinterpret_cast<int(__thiscall*)(uintptr_t,int,int)>(0x66ad10)(cmds,id,argc);
    talkRemember355(cmds);
    return result;
}
void talkHook355(){
    kja_testkit_native::Vm vm{};
    if(kja_testkit_native::open_context(vm)!=kja_testkit_native::Open::ok)return;
    __try{
        if(talk56_on){ // Note script ClearAllActions (routine 9); once per command table
            auto* s9=reinterpret_cast<uintptr_t*>(vm.table)+9;
            if(*s9>0x401000u&&*s9<0xa00000u&&*s9!=reinterpret_cast<uintptr_t>(&talk56ClearCmd)){
                talk56_clear_orig=*s9;*s9=reinterpret_cast<uintptr_t>(&talk56ClearCmd);
                log("TALK56 v001 watching ClearAllActions orig=%08x",unsigned(talk56_clear_orig));
            }
        }
        auto* slot=reinterpret_cast<uintptr_t*>(vm.table)+204;
        if(*slot!=0x66ad10)return;
        *slot=reinterpret_cast<uintptr_t>(&talkCommand355);
        log("TALK355 watching conversations");
    }__except(EXCEPTION_EXECUTE_HANDLER){}
}
uint32_t talkField355(uintptr_t p,unsigned o){
    __try{return p?*reinterpret_cast<const uint32_t*>(p+o):0xffffffffu;}__except(EXCEPTION_EXECUTE_HANDLER){return 0xfffffffeu;}
}
void talkNote355(const char* what,const kja_script::Sample& s){
    const auto pc=talkObject355(s.player_id),c=talkObject355(talkRequest355.caller);
    log("TALK355 %s caller=%08x target=%08x conv=%s queued=%d/%d pc=%08x pc_cmd=%d pc_speaker=%08x pc_dialog=%08x pc_owner=%08x "
        "c_cmd=%d c_dialog=%08x c_done=%d c_owner=%08x c_ai=%d c_head=%02x",what,talkRequest355.caller,talkRequest355.target,talkRequest355.conv,
        int(talkQueued355(c,0x18)!=nullptr),int(talkQueued355(pc,0x18)!=nullptr),s.player_id,int(talkField355(pc,0xec)),talkField355(pc,0x1a0),
        talkField355(pc,0x34),talkField355(pc,0x54),int(talkField355(c,0xec)),talkField355(c,0x34),int(talkField355(c,0x240)),
        talkField355(c,0x54),int(talkField355(c,0x78)),kja_enemy_native::queue_head(c));
}
bool talkStart355(const kja_script::Sample& s){
    static char name[33];
    const auto& q=talkRequest355;
    if(q.caller!=s.player_id&&q.target!=s.player_id)return false;
    const auto owner=q.caller==s.player_id?q.target:q.caller;
    const auto o=talkObject355(owner),c=talkObject355(q.caller);
    if(!o||!c)return false;
    __try{
        static const unsigned char pre[4]={0x55,0x8b,0xec,0x6a};
        if(memcmp(reinterpret_cast<const void*>(0x54a920),pre,3)){log("TALK57 v001 start refused why=%s bytes=%02x %02x %02x %02x %02x","end_bytes",
            reinterpret_cast<const unsigned char*>(0x54a920)[0],reinterpret_cast<const unsigned char*>(0x54a920)[1],
            reinterpret_cast<const unsigned char*>(0x54a920)[2],0,0);return false;}
        if(!talk57Callable(pre))return false; // Also through our own VERT02 dialogue hook
        const auto clear=reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(0x541080);
        clear(c,1);
        if(o!=c)clear(o,1);
        if(*reinterpret_cast<uintptr_t*>(o+0x34))reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x54a920)(o); // its last conversation
        strcpy_s(name,q.conv);
        kja_testkit_native::ExoStr text{name,uint32_t(strlen(name))};
        const int r=reinterpret_cast<int(__thiscall*)(uintptr_t,uint32_t,kja_testkit_native::ExoStr*,int)>(0x545760)(o,s.player_id,&text,q.priv);
        log("TALK355 started again owner=%08x result=%d dialog=%08x",owner,r,*reinterpret_cast<uint32_t*>(o+0x34));
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){log("TALK355 start fault");return false;}
}
bool talkServerWaits355(){
    __try{
        const auto app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);
        const auto client=app?*reinterpret_cast<uintptr_t*>(app+4):0;
        return !client||reinterpret_cast<int(__thiscall*)(uintptr_t)>(0x740330)(client)!=0;
    }__except(EXCEPTION_EXECUTE_HANDLER){return true;}
}
void talkClear355(){
    __try{
        const auto app=*reinterpret_cast<uintptr_t*>(0xa1b4a4),client=*reinterpret_cast<uintptr_t*>(app+4);
        const auto gui=*reinterpret_cast<uintptr_t*>(*reinterpret_cast<uintptr_t*>(client+4)+0x40);
        reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(0x7ceb80)(gui,0);
        log("TALK355 pending mark cleared module=%s",scene_safe_module());
    }__except(EXCEPTION_EXECUTE_HANDLER){log("TALK355 clear fault");}
}
// ActionStartConversation(202_Gren) on the PLAYER; JKA mode took the player at that moment and the conversation never started. A request
// a script queued on the player is started once by the engine's own path (talkStart355) when the world is calm and no dialogue / bark
// opened: 1.5 s after it is gone, 4 s while it still sits queued, 15 s behind a move. TALK355 keeps a pending mark.


void talk53Tick(const kja_script::Sample& s,uint64_t now,uint64_t step){
    talk53Player=s.player_id;
    if(s.loading||s.no_world)talk56_area_at=0;else if(!talk56_area_at)talk56_area_at=now; // Module entry clock
    auto& w=talk53Watch;
    if(!w.armed)return;
    if(s.loading||s.no_world){
        if(w.bound){log("TALK53 dropped caller=%08x target=%08x conv=%s why=area_change module=%s",w.q.caller,w.q.target,w.q.conv,w.module);w={};}
        return;
    }
    if(w.q.caller!=s.player_id&&!(talk56_on&&w.q.target==s.player_id)){w={};return;} // Or an NPC's ask to the player
    // Only the live dialogue flags count: the owner's +0x34 keeps its LAST conversation (TALK355), e.g. Grenn's finished arrest talk.
    if(s.server_dialogue||s.client_dialogue){
        log("TALK53 opened caller=%08x target=%08x conv=%s",w.q.caller,w.q.target,w.q.conv);w={};return;
    }
    if(now-w.armed_at>120000){log("TALK53 dropped caller=%08x target=%08x conv=%s why=timeout",w.q.caller,w.q.target,w.q.conv);w={};return;}
    // Guard: only a request JKA mode held up is ours. One that left the queue while K2 owned the player was cancelled on purpose.
    const bool ja_now=control.active;if(ja_now)w.ja_seen=true;
    const uintptr_t pc=talkObject355(talk56_on?w.q.caller:s.player_id); // The CALLER's queue (the player's for its own ask)
    const bool q18=talkQueued355(pc,0x18)!=nullptr;
    if(q18)w.seen_q=true;
    else if(w.seen_q&&!ja_now&&!talk56Keep(w)){log("TALK53 stood down caller=%08x target=%08x conv=%s why=cancelled_while_k2_owned",w.q.caller,w.q.target,w.q.conv);w={};return;}
    if(s.pause||s.gui||s.party||s.cutscene||s.movie||s.stunt||s.fault||host.paused||!*scene_safe_module()||talkServerWaits355())return;
    if(!w.bound){w.bound=true;strncpy_s(w.module,scene_safe_module(),_TRUNCATE);}
    if(s.approach){w.calm_ms=0;return;} // a pending mark: TALK355's own watch restarts it
    const bool mv=q18&&talkQueued355(pc,1)!=nullptr;
    w.calm_ms+=step;
    if(w.calm_ms<(mv?15000u:q18?4000u:1500u))return;
    {const char* down=nullptr;const uintptr_t tc=kja_enemy_native::creature(w.q.target);
     if(!w.ja_seen&&!talk56Keep(w))down=w.cleared56?"script_cleared":"never_ja_owned";
     else if(!talkObject355(w.q.target))down="target_gone";
     else if(tc&&talk53Dead(tc))down="target_dead";
     else if(tc&&(kja_enemy_native::is_enemy(w.q.target,s.player_id)||kja_enemy_native::is_enemy(s.player_id,w.q.target)))down="target_hostile";
     if(down){log("TALK53 stood down caller=%08x target=%08x conv=%s why=%s",w.q.caller,w.q.target,w.q.conv,down);w={};return;}}
    const char* why=q18?(mv?"queued_behind_move":"queued_not_started"):"lost";
    if(talk56_on)log("TALK56 v001 start caller=%08x target=%08x conv=%s why=%s entry=%d ja_seen=%d cleared=%d requested=%d active=%d "
        "ms_after_ask=%u module=%s",w.q.caller,w.q.target,w.q.conv,why,int(w.entry56),int(w.ja_seen),int(w.cleared56),
        int(control.requested),int(control.active),unsigned(now-w.armed_at),scene_safe_module());
    talkRequest355=w.q;talkNote355(why,s);
    const bool ok=talkStart355(s);
    log("TALK53 started caller=%08x target=%08x conv=%s why=%s ok=%d module=%s",w.q.caller,w.q.target,w.q.conv,why,int(ok),w.module);
    talkRequest355={};w={};
}
// Saves made inside the Telos force cage after a lost arrest talk. In 202tel, when
// the world is calm, run kja_202_cell (K2 Override) on the PC 20 s after entry and then every 10 s; the script decides.
void cell60Tick(const kja_script::Sample& s,uint64_t now){
    if(!cell60_on)return;
    if(s.loading||s.no_world||_stricmp(scene_safe_module(),"202tel")!=0){cell60_at=0;return;}
    if(s.server_dialogue||s.client_dialogue||s.cutscene||s.movie||s.stunt||s.pause||s.gui||s.party||s.fault||host.paused)return;
    if(!cell60_at){cell60_at=now+20000;return;}
    if(now<cell60_at)return;
    cell60_at=now+10000;
    kja_testkit_native::Vm v{};const auto st=kja_testkit_native::open(v);
    if(st!=kja_testkit_native::Open::ok){log("CELL60 v001 skipped vm=%d",int(st));return;}
    char name[]="kja_202_cell";kja_testkit_native::ExoStr es{name,uint32_t(sizeof(name)-1)};bool ok=false;
    __try{reinterpret_cast<int(__thiscall*)(uintptr_t,kja_testkit_native::ExoStr*,uint32_t,int)>(0x6fd8d0)(v.vm,&es,s.player_id,1);ok=true;}
    __except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    if(++cell60_runs<=3||!ok)log("CELL60 v001 ran kja_202_cell on=%08x ok=%d runs=%u",s.player_id,int(ok),cell60_runs);
}
void talk355(const kja_script::Sample& s){
    static uint64_t last,hookAt,alone;
    static unsigned frames;
    static int tries;
    const auto now=GetTickCount64();
    if(now>=hookAt){hookAt=now+1000;talkHook355();} cell60Tick(s,now);  
    const auto step=last&&now>last?(now-last<50?now-last:50):0;
    last=now;
    talk53Tick(s,now,step); // (#10)
    if(s.loading||s.no_world){talkRequest355={};alone=0;frames=0;tries=0;return;}
    if(!s.approach||s.server_dialogue){alone=0;frames=0;tries=0;if(!s.approach)talkRequest355={};return;}
    if(s.client_dialogue||s.pause||s.gui||s.party||s.cutscene||s.movie||s.stunt||s.fault||host.paused||!*scene_safe_module()||talkServerWaits355())return;
    alone+=step;
    ++frames;
    const auto pc=talkObject355(s.player_id),c=talkObject355(talkRequest355.caller);
    const bool queued=talkQueued355(c,0x18)||talkQueued355(pc,0x18);
    const bool moving=queued&&(talkQueued355(c,1)||talkQueued355(pc,1));
    const uint64_t limit=moving?15000:queued?4000:c?900:2000;
    if(alone<limit||frames<20)return;
    alone=0;
    frames=0;
    talkNote355(tries?"stuck again":"stuck",s);
    if(!tries&&c&&talkStart355(s)){tries=1;return;}
    tries=0;
    talkRequest355={};
    talkClear355();
}

#include "playfix_policy_v001.h"
// Included inside bridge anonymous namespace AFTER holster_bridge_HOLSTER01_v002.inl.
// Reuses qualified retail Gob creation/attachment/identity/cleanup; no K2 item writes.
#include "holster13s1_core_v001.h"
#include "holster13s1_key1_v006.h"
#include "holster_npc_policy_HOLSTERNPC01_v001.h"
#include "holster_notice_PT1WEAPON01_v001.h"
#include "../../protocol/holster13s1_wire_v001.h"
namespace posecut53 {bool hand_in_scene(const kja_script::Sample&,const kja_loadout&,uint32_t);}
namespace holster13s1 {
namespace hc=kja_holster01;namespace hn=kja_holster01_native;
bool enabled=false;int dik=0x02;bool key_ok=false;
bool npc_enabled=true,npc_fault=false,npc_motion_qualified=false,npc_motion_refused=false;
uint64_t npc_scan_at=0;
unsigned npc_scan_cursor=0;
wchar_t npc_ini[MAX_PATH]{};
// Exact module and K2 runtime creature tags from the campaign resources.
constexpr const char* npc_keep_drawn[]={
    "262tel/Sister1Cut","262tel/Sister1Wind","262tel/Sister2Cut","262tel/Sister2Wind",
    "262tel/z2_brianna","262tel/z2_atris",
    "tar_m02ae/Bendakstar021","tar_m02ae/Twitch021","tar_m02ae/Marl021","tar_m02ae/Ice021","tar_m02ae/GerlonTwof021"
};
hc::Place6 pistol_hip{.18,-.06,-.17,-90,0,0}; // KJA target: pelvis, barrel down;
kja_h13::OneKey key;kja_h13::Channel channel;
uint32_t session=1,area_seen=0;uint64_t clock_ms=0,wall_ms=0;
kja_h13::AttackInput attack_input;
kja_saber01_native::Context save_context;
kja_h13::SaveJournal journal;
bool world_blocked=true,save_refused=false;
uint32_t slot_actor=KJA_ITEM_NONE,slot_area=KJA_ITEM_NONE;
uint64_t next_roster_probe=0;
int active_slot=-1;
uint32_t verdict_head=0,verdict_epoch=0;
struct Hidden {kja_fpv01::Root root;uintptr_t parent=0;};
struct Actor {
    hn::IO io;hc::Registry<hn::IO> registry;
    kja_h13::State state; kja_loadout gear{};
    int save_slot=-1,hp=0;bool hp_seen=false,seed_applied=false;
    uintptr_t body=0; kja_fpv01::Root identity;
    Hidden hidden[24]{};unsigned hidden_count=0;
    uintptr_t shadow_hand[2]{},shadow_hilt[2]{};
    hc::TRS trs[2]{};bool shown[2]{},seen=false,fp=false;
    char refused_model[2][33]{};uint32_t refused_revision[2]{};
    kja_h13::NoticeMemo notice[2];
    kja_holster_npc::Follow follow;
    kja_droid_native::Clip clip;
    uintptr_t clip_run=0;
    uint64_t clip_generation=0,npc_contact=0,npc_calm_since=0;
    uint32_t power[2]{};
    bool was_lit[2]{},npc_target=true,npc_carried=false;
    Actor():registry(io){}
    void forget() {
        registry.forget_all();hidden_count=0;body=0;identity={};
        state={};gear={};seen=false;notice[0]={};notice[1]={};
        save_slot=-1;hp_seen=seed_applied=false;
        follow={};clip={};clip_run=0;clip_generation=0;npc_contact=0;npc_calm_since=0;
        npc_target=true;npc_carried=false;power[0]=power[1]=0;
        refused_model[0][0]=refused_model[1][0]=0;
    }
};
Actor actors[3];
Actor ambient_actors[kja_holster_npc::ambient_capacity];
void drop_ambient(Actor& a,bool arm=false,bool cue=false);
void stop_npc_clip(Actor& a);
void npc_saber(Actor& a,const kja_loadout& gear,bool stowed,bool arm,bool cue=false);
uintptr_t body_now(uint32_t id) {
    const auto c=kja_enemy_native::creature(id);
    return c?kja_enemy_native::gob_of(kja_enemy_native::client_creature(c)):0;
}
bool current(Actor& a) {
    if(!a.body||body_now(a.state.actor)!=a.body)return false;
    const auto r=hn::root(a.body);return r.part&&r.same(a.identity);
}
void restore(Actor& a) {
    if(current(a))for(unsigned i=0;i<a.hidden_count;++i) {
        const auto& e=a.hidden[i];
        if(e.parent!=a.body&&!a.io.listed(a.body,e.parent))continue;
        if(!a.io.listed(e.parent,e.root.gob))continue;
        const auto r=hn::root(e.root.gob);if(!r.part||!r.same(e.root))continue;
        __try{auto& v=*reinterpret_cast<uint8_t*>(r.part+0x2c);if(!v)v=e.root.visible?e.root.visible:1;}
        __except(EXCEPTION_EXECUTE_HANDLER){}
    }
    a.hidden_count=0;
}
void release(Actor& a) {
    const uintptr_t body=current(a)?a.body:0;
    if(body)for(unsigned h=0;h<2;++h)if(a.registry.rec[h].child&&a.registry.mine(body,a.registry.rec[h].child)) {
        const auto r=hn::root(a.registry.rec[h].child);if(r.part)holster01_hide_raw(r.part);
    }
    a.registry.release_all(body);restore(a);
}
void forget_all() {
    for(auto& a:actors)a.forget();
    for(auto& a:ambient_actors)a.forget();
    npc_scan_at=0;npc_scan_cursor=0;
    if(++session==0)++session;
}
bool owned(uintptr_t gob) {
    if(!enabled)return false;
    for(auto& a:actors)if(a.registry.owned(gob)&&a.io.ours(gob))return true;
    for(auto& a:ambient_actors)if(a.registry.owned(gob)&&a.io.ours(gob))return true;
    return false;
}
void cut(uint32_t target) {
    if(!enabled)return;
    for(auto& a:ambient_actors)if(a.state.initialized&&a.state.actor==target)drop_ambient(a,true);
    for(auto& a:actors)if(a.state.initialized&&a.state.actor==target) {
        stop_npc_clip(a);
        a.npc_target=true;a.npc_carried=false;a.npc_contact=0;a.follow={};
        kja_loadout gear{};
        if((a.power[0]||a.power[1])&&kja_enemy_native::loadout(target,gear))npc_saber(a,gear,false,true);
        release(a);
        log("HOLSTER13S1 actor=%08x state=%s weapon=all attach=none reason=dism_release",
            target,kja_h13::name(a.state.sheath));
    }
}
bool scene(const kja_script::Sample& s) {
    return s.server_dialogue||s.client_dialogue||s.cutscene||s.stunt||s.movie;
}
bool restricted(uint32_t actor) {
    // Retail action83 GetPlayerRestrictMode (00687ec0): player object has
    // +11ac, server.GetModule(0051bd90), module.GetPlayer(00557ef0), +2e4.
    // Cross-checked against action58 setter -> 0052e170 writing that field.
    // No call to the setter and no script/VM execution. Both getters' original
    // entry bytes plus the existing exact-EXE/game-thread guard are required.
    if(!hn::guard())return false;
    __try {
        if(memcmp(reinterpret_cast<const void*>(0x51bd90),"\x55\x8b\xec\x51\x89\x4d\xfc\x8b",8)||
            memcmp(reinterpret_cast<const void*>(0x557ef0),"\x55\x8b\xec\x83\xec\x08\x89\x4d",8))return false;
        const auto c=kja_enemy_native::creature(actor);if(!c||!*reinterpret_cast<uintptr_t*>(c+0x11ac))return false;
        const auto server=kja_cb_native::server();if(!server)return false;
        using Get=uintptr_t(__thiscall*)(uintptr_t);
        const auto module=reinterpret_cast<Get>(0x51bd90)(server);if(!module)return false;
        const auto player=reinterpret_cast<Get>(0x557ef0)(module);
        return player&&*reinterpret_cast<uint32_t*>(player+0x2e4)!=0;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
// CONSOLE04's cached 5faaf0 lookup is read-only with arguments (slot,0,0).
// The GetIsPC stats flag distinguishes the original PC from the active leader.
bool save_pin(uintptr_t address) {
    for(const auto& p:kja_console04::code_pins)
        if(p.at==address)return kja_saber01_native::bytes(save_context,p.at,p.bytes,8);
    return false;
}
int roster_slot(uint32_t id) {
    if(!id||id==KJA_ITEM_NONE||!save_pin(0x51c8d0)||!save_pin(0x5faaf0))return -1;
    __try {
        const auto c=kja_enemy_native::creature(id);
        if(!c)return -1;
        const auto stats=kja_cb_native::field<uintptr_t>(c,0x1198);
        const auto srv=kja_cb_native::server();
        const auto pm=srv?reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x51c8d0)(srv):0;
        if(!pm)return -1;
        using Lookup=uint32_t(__thiscall*)(uintptr_t,int,int,int);
        const auto lookup=reinterpret_cast<Lookup>(0x5faaf0);
        for(unsigned n=0;n<kja_h13::roster_slots;++n)
            if(lookup(pm,int(n),0,0)==id)return int(n)+1;
        if(stats&&kja_cb_native::field<uint32_t>(stats,0x6c))return 0;
    }__except(EXCEPTION_EXECUTE_HANDLER){save_context.faulted=true;}
    return -1;
}
bool save_loading() {
    if(!save_pin(0x51c8d0))return false;
    __try {return kja_form_native::save_load_flag();}
    __except(EXCEPTION_EXECUTE_HANDLER){save_context.faulted=true;return false;}
}
namespace tn=kja_testkit_native;
namespace sg=kja_sabergui_native;
bool save_vm(tn::Vm& vm) {
    if(!save_pin(tn::push_string_fn)||!save_pin(tn::stack_resize_fn)||
        !save_pin(0x6fda70)||!save_pin(0x733780))return false;
    __try {
        if(tn::open(vm)!=tn::Open::ok||tn::depth(vm)!=0||!sg::globals_handlers(vm))return false;
        for(const auto& p:kja_console04::pins)
            if((p.slot==160||p.slot==194)&&!kja_saber01_native::bytes(save_context,p.at,p.bytes,8))return false;
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){save_context.faulted=true;return false;}
}
void persist(bool writing) {
    tn::Vm vm{};
    if(!save_vm(vm))return;
    __try {
        char text[33]{},readback[33]{};
        if(writing) {
            journal.state.encode(text);
            journal.pending=0;
            save_refused=!sg::vm_set_string(vm,kja_h13::save_global,text)||
                !sg::vm_get_string(vm,kja_h13::save_global,readback)||strcmp(text,readback)||tn::depth(vm)!=0;
            if(save_refused)log("HOLSTERKEEP01 save state=refused reason=global_write_readback");
            else log("HOLSTERKEEP01 save state=committed sheath=%s",text);
        } else {
            if(sg::vm_get_string(vm,kja_h13::save_global,readback)&&tn::depth(vm)==0) {
                save_refused=!journal.restore(readback);
                if(save_refused)log("HOLSTERKEEP01 save state=refused reason=global_format");
                else log("HOLSTERKEEP01 save state=restored sheath=%s",readback[0]?readback:"default");
            }
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){save_context.faulted=true;}
}
void block_world() {
    world_blocked=true;journal={};save_refused=false;
    active_slot=-1;slot_actor=slot_area=KJA_ITEM_NONE;next_roster_probe=0;
}
void prepare(bool blocked) {
    if(!enabled||!native_enabled||GetCurrentThreadId()!=game_thread)return;
    if(blocked||save_loading()){block_world();return;}
    world_blocked=false;
    if(!host.player_valid)return;
    if(!journal.loaded&&!save_refused)persist(false);
    const uint32_t id=polled_equipment.player_id,area=input02_area();
    const uint64_t now=GetTickCount64();
    if(id!=slot_actor||area!=slot_area||(active_slot<0&&now>=next_roster_probe)) {
        slot_actor=id;slot_area=area;active_slot=roster_slot(id);next_roster_probe=now+250;
    }
}
kja_h13::Choice choice_for(int slot) {
    return slot<0?kja_h13::Choice::Automatic:journal.state.choice[slot];
}
bool action_drawn(bool& drawn) {
    if(!enabled||!native_enabled||!control.requested||control.combat_mode!=KJA_COMBAT_ACTION||
        world_blocked||!host.player_valid||!kja_valid_loadout(&polled_equipment))return false;
    const auto id=polled_equipment.player_id;
    for(const auto& a:actors)if(a.state.initialized&&a.state.actor==id&&a.state.area==slot_area) {
        if(a.seed_applied||!journal.loaded){drawn=a.state.drawn;return true;}
        break;
    }
    drawn=kja_h13::initial_draw(choice_for(active_slot),host.in_combat);
    return true;
}
void publish_action_drawn() {
    output.flags&=~(kja_party01::sheath_valid|kja_party01::sheath_drawn);
    bool drawn=false;
    if(action_drawn(drawn))output.flags|=kja_party01::sheath_valid|(drawn?kja_party01::sheath_drawn:0u);
}
bool incoming_verdict(uint32_t actor,uint32_t area) {
    const auto& feed=combat_stream.state;
    if(feed.area_id!=area||feed.host_epoch!=verdict_epoch)return false;
    const uint32_t delta=feed.verdict_head-verdict_head;
    if(delta>=0x80000000u)return false;
    const uint32_t count=(std::min)(delta,uint32_t(KJA_CB_VERDICTS));
    for(uint32_t i=0;i<count;++i) {
        const uint32_t ordinal=feed.verdict_head-i;
        const auto& v=feed.verdicts[(ordinal-1u)%KJA_CB_VERDICTS];
        if(v.ordinal==ordinal&&v.host_epoch==feed.host_epoch&&v.target==actor&&
            v.status==KJA_CB_VS_ROLLED&&(v.flags&KJA_CB_VF_INCOMING))return true;
    }
    return false;
}
void drain_verdicts() {
    verdict_epoch=combat_stream.state.host_epoch;verdict_head=combat_stream.state.verdict_head;
}
bool native_hold() {
    return kja_int04_flow::held()||control.lease_now()||control.resume_wait||
        control.script_hold||kja_item_runtime::animation.live();
}
bool native_weapon_action() {
    const auto cls=kja_int04_flow::state.cls;
    return kja_saberunlock::pending.active||kja_doorbash::pending.active||
        (kja_int04_flow::held()&&(cls==kja_int04::Cls::cut||cls==kja_int04::Cls::bash));
}
kja_h13::KeyContext key_context() {
    return {polled_equipment.player_id,input02_area(),polled_equipment.revision,uint32_t(control.combat_mode)};
}
bool eligible(const kja_script::Sample& s) {
    // JKA asked for but not running here = KOTOR owns the player.
    const bool waiting=control.combat_mode!=KJA_COMBAT_CLASSIC&&!control.active&&!input02_active;
    const bool mode=waiting||(control.combat_mode==KJA_COMBAT_CLASSIC?classic_gameplay:input02_active);
    return enabled&&key_ok&&native_enabled&&mask_keys&&control.requested&&mode&&host.foreground&&host.player_valid&&
        kja_valid_loadout(&polled_equipment)&&!devcon_capture()&&!host.paused&&
        !world_blocked&&!s.fault&&!s.loading&&!s.no_world&&!s.gui&&!s.party&&!s.pause&&!scene(s)&&!s.approach&&
        (waiting||!native_hold());
}
bool claims_native(unsigned scan,const kja_script::Sample& s) {
    return scan==unsigned(dik)&&eligible(s);
}
void keyboard(kja::KeyEvent** pack,uint32_t* count,const kja_script::Sample& s) {
    if(!enabled||!key_ok||!pack||!*pack||!count||*count>256)return;
    auto ev=*pack;unsigned out=0;const bool accept=eligible(s);const auto context=key_context();
    for(unsigned i=0;i<*count;++i) {
        if(ev[i].offset==unsigned(dik)&&key.event((ev[i].data&0x80)!=0,accept,context))continue;
        ev[out++]=ev[i];
    }*count=out;
}
// Reuse the found per-hand powered-state setter through its existing consumer.
// This supplies presentation only, including KOTOR-mode and scene extinguishing.
bool blade_control(bool& drawn) {
    if(!enabled||!native_enabled||!control.requested||!host.player_valid||!hn::guard())return false;
    const auto s=kja_script::read();
    if(world_blocked||native_weapon_action()||s.fault||s.loading||s.no_world||
        (!scene(s)&&(host.paused||s.pause||s.gui||s.party)))return false;
    for(const auto& a:actors)if(a.seen&&a.state.controlled&&a.state.actor==polled_equipment.player_id&&
        a.gear.revision==polled_equipment.revision&&a.state.right==polled_equipment.right.object_id&&
        a.state.left==polled_equipment.left.object_id) {drawn=a.state.drawn;return true;}
    return false;
}
void configure(const wchar_t* ini) {
    enabled=GetPrivateProfileIntW(L"kja",L"holster13s1",1,ini)!=0;
    // The NPC arms gate asks whether we put a companion's weapon away.
    kja_enemy::runtime.weapon_away=enabled?+[](uint32_t id)->bool{
        for(const auto& a:actors)if(a.state.initialized&&a.seen&&a.state.actor==id)return !a.state.drawn;
        return false;}:nullptr;
    npc_enabled=GetPrivateProfileIntW(L"kja",L"holsterNpc",1,ini)!=0;
    if(ini&&wcslen(ini)<_countof(npc_ini))wcscpy_s(npc_ini,ini);
    // Follow the EXISTING signed semantic saber path. A stale holster13s1_key=H
    // is deliberately ignored. No independent key binding or keymap mutation.
    dik=input01.special("saber");key_ok=dik==0x02&&input01.valid;
    if(key_ok)key_ok=input01.owners[kja_input::Action][dik]==kja_input::JA&&
        input01.action[kja_input::Action][dik]=="saber"&&
        input01.owners[kja_input::Classic][dik]==kja_input::K2&&
        (input01.action[kja_input::Classic][dik].empty()||input01.action[kja_input::Classic][dik]=="action226:TargetLeftAct");
    if(dik==int(keymap.toggle_dik)||dik==input01.special("pause")||dik==fphud02_cfg.party_key[0]||dik==fphud02_cfg.party_key[1])key_ok=false;
    const UINT reserved[]={testkit_vk,debug_form_vk,debug_script_vk[0],debug_script_vk[1]};
    for(UINT vk:reserved)if(vk&&dik==int(MapVirtualKeyW(vk,MAPVK_VK_TO_VSC)))key_ok=false;
    if(!key_ok)enabled=false; // conflicting/custom 1 keeps its existing meaning and JA gate
    if(!holster01_place_key(ini,L"holster13s1_pistol_hip",pistol_hip))
        log("HOLSTER13S1 actor=0 state=config weapon=pistol attach=pelvis_g reason=invalid_hip_setting_default_used");
    hn::context.configure(game_thread,measured_exe_sha,enabled||holster01_cfg.enabled);
    save_context.configure(game_thread,measured_exe_sha,enabled);
    input02_authoritative_draw=enabled?action_drawn:nullptr;
    if(enabled)holster01_wrap_cuts();
    wall_ms=GetTickCount64();session=uint32_t(wall_ms)^GetCurrentProcessId();if(!session)session=1;
    if(!enabled) {kja_h13::Packet off;off.producer=GetCurrentProcessId();off.session=session;off.qpc=kja::now();
        if(channel.open(true))channel.write(off);}
    log("HOLSTER13S1 actor=0 state=config weapon=all attach=body reason=%s enabled=%d key=1 path=saber H=native signature=%u unchanged=1 credit=the_kjk_contributors MIT commit=6e751483",
        key_ok?"resolved_one_key":"key_conflict",int(enabled),input01.signature);
}
hc::Stow stow(const kja_equipped_weapon& w) {return hc::Stow(uint32_t(kja_h13::place(w.weapon_class,w.base_item)));}
void note(Actor& a,unsigned hand,const char* attach,const char* reason) {
    const auto& w=hand?a.gear.left:a.gear.right;
    char line[192];sprintf_s(line,"state=%s weapon=%u:%08x:%c attach=%s reason=%s",kja_h13::name(a.state.sheath),
        w.weapon_class,w.object_id,hand?'l':'r',attach,reason);
    if(a.notice[hand].accept(w.object_id,reason,line))log("HOLSTER13S1 actor=%08x %s",a.state.actor,line);
}
void paint(Actor& a,bool alive,bool can_write,int npc_carry=-1) {
    const uintptr_t body=body_now(a.state.actor);
    if(!body)return;
    const auto identity=hn::root(body);
    if(!identity.part||!hn::body_ok(body))return;
    if(a.body&&(a.body!=body||!identity.same(a.identity))) {
        // Engine owns disposal on a replaced tree. Never chase old handles.
        a.registry.forget_all();a.hidden_count=0;
        a.refused_model[0][0]=a.refused_model[1][0]=0;
    }
    a.body=body;a.identity=identity;a.registry.validate(body);
    restore(a); // restore only still-attached roots; fresh graph below
    if(!can_write||!alive||a.registry.faulted||hn::context.faulted) {release(a);return;}
    hn::Graph graph{};if(!hn::graph(body,graph)) {release(a);return;}
    char model[33]{};if(!hn::model_name(body,model)) {release(a);return;}
    unsigned fitted_count=0;
    const auto* fitted=kja_holster01_sockets::for_body(model,fitted_count);
    const kja_equipped_weapon* held[2]={&a.gear.right,&a.gear.left};
    int hands[2]={-1,-1};bool want[2]{},refused=false;
    unsigned carried=0;
    // Let JA/KJA's existing drop/put-away finish. No body copy while a saber
    // is thrown. Conversation/cutscene immediately carries and leaves pose K2.
    const bool carrying=npc_carry>=0?npc_carry!=0:
        !a.state.drawn&&(!strcmp(a.state.reason,"scene")||!a.state.transition||clock_ms-a.state.transition>=200);
    for(unsigned h=0;h<2;++h) {
        a.shown[h]=false;hands[h]=graph.body_child(h?"lhand":"rhand",a.registry.rec[0].child,a.registry.rec[1].child);
        const auto place=stow(*held[h]);
        if(place==hc::Stow::none) {a.registry.release(h,body);note(a,h,"none",held[h]->weapon_class?"no_carried_model":"empty");continue;}
        ++carried;
        if(!carrying) {a.registry.release(h,body);note(a,h,"hand",a.state.reason);continue;}
        char item[33]{};
        hc::Socket socket;
        if(held[h]->weapon_class==KJA_W_PISTOL && place==hc::Stow::hip) {
            auto cfg=holster01_cfg;
            // A custom INI pistol transform is an explicit override.
            const auto& p=pistol_hip;
            cfg.rows=cfg.rows && p.x==.18 && p.y==-.06 && p.z==-.17 && p.rx==-90 && p.ry==0 && p.rz==0;
            cfg.places[int(place)]=p;
            socket=hc::resolve(cfg,place,h,model,fitted,fitted_count,held[h]->weapon_class);
        } else socket=hc::resolve(holster01_cfg,place,h,model,fitted,fitted_count,held[h]->weapon_class);
        bool ok=hands[h]>0&&hn::model_name(graph.gob[hands[h]],item)&&hc::resref_ok(item)&&socket.ok;
        if(ok&&holster01_cfg.rows)kja_holster01_sockets::apply_variant(socket,model,item,place,h);
        if(ok&&hc::saber_class(held[h]->weapon_class)) {
            const int hilt=graph.child_at(hands[h],"ref_hilt");hc::TRS chain{};
            ok=hilt>0&&hn::model_name(graph.gob[hilt],item)&&hc::resref_ok(item)&&hn::ref_chain(graph.gob[hands[h]],"ref_hilt",chain);
            if(ok)socket.trs=hc::compose(socket.trs,chain);
        }
        const bool latched=ok&&a.refused_revision[h]==a.gear.revision&&hc::ieq(a.refused_model[h],item);
        if(latched)ok=false;
        hc::Result result=hc::Result::guard;
        if(ok&&hn::guard())result=a.registry.ensure(h,a.state.actor,body,place,item,socket,a.gear.revision);
        a.shown[h]=result==hc::Result::ok||result==hc::Result::kept;
        if(a.shown[h]) {
            a.trs[h]=socket.trs;want[h]=true;
            a.shadow_hand[h]=graph.gob[hands[h]];
            const int hilt=graph.child_at(hands[h],"ref_hilt");
            a.shadow_hilt[h]=hilt>0?graph.gob[hilt]:0;
        }
        else {refused=true;if(item[0]&&ok&&result!=hc::Result::guard){strcpy_s(a.refused_model[h],item);a.refused_revision[h]=a.gear.revision;}}
        const char* why=a.shown[h]?a.state.reason:latched?"latched_refused":!socket.ok?"clearance_row_refused":
            hands[h]<=0?"hand_model_refused":ok?hc::result_name(result):"socket_or_model_refused";
        if(!a.shown[h]&&a.notice[h].detail(held[h]->object_id,why))
            log("HOLSTER13S1 actor=%08x state=%s weapon=%u:%08x:%c attach=hand reason=%s base=%u body=%s item=%s node=%s hand=%d",
                a.state.actor,kja_h13::name(a.state.sheath),held[h]->weapon_class,held[h]->object_id,h?'l':'r',why,
                held[h]->base_item,model,item[0]?item:"-",socket.hook?socket.hook:"-",hands[h]);
        note(a,h,a.shown[h]?socket.hook:"hand",why);
    }
    // Pair rule: fail visibly in hand, never lose one of a pair silently.
    if(refused&&carried==2) {a.registry.release_all(body);want[0]=want[1]=a.shown[0]=a.shown[1]=false;
        note(a,0,"hand","pair_refused");note(a,1,"hand","pair_refused");}
    unsigned needed=0;
    for(unsigned h=0;h<2;++h)if(want[h]&&!a.fp)for(unsigned n=1;n<graph.count;++n)
        if(int(n)==hands[h]||graph.parent[n]==hands[h])++needed;
    if(needed>24){release(a);note(a,0,"hand","hidden_capacity");note(a,1,"hand","hidden_capacity");return;}
    for(unsigned h=0;h<2;++h)if(want[h]) {
        if(!a.io.place(a.registry.rec[h].child,a.trs[h])){release(a);note(a,h,"hand","placement_fault");return;}
        // FPV01 owns the controlled body's visibility in its own camera pass.
        // Keep a body copy registered so its graph can identify and hide it.
        if(a.fp)continue;
        for(unsigned n=1;n<graph.count&&a.hidden_count<24;++n) {
            if(int(n)!=hands[h]&&graph.parent[n]!=hands[h])continue;
            const auto r=hn::root(graph.gob[n]);
            if(!r.part){if(npc_carry>=0){release(a);return;}continue;}
            Hidden e{};e.root=r;e.parent=graph.gob[graph.parent[n]];
            if(!e.root.visible)e.root.visible=1;
            if(holster01_hide_raw(r.part))a.hidden[a.hidden_count++]=e;
            else if(npc_carry>=0){release(a);return;}
        }
    }
}
#include "holster_npc_native_HOLSTERNPC01_v001.inl"

static kja_playfix::InteractionPress interaction_press;
void tick(const kja_ja_block* j,bool loading,bool no_world) {
    if(!enabled||GetCurrentThreadId()!=game_thread)return;
    // Consume once, even if this frame fails the existing eligibility checks.
    const bool pad_y=fppad53_pad_y_edge;
    fppad53_pad_y_edge=false;
    // INT04 dispatch runs earlier in this frame. Its normal click and the raw
    // attack button are the same physical press. Keep it owned until release.
    const auto& use=kja_int04_flow::state;
    const bool use_click=kja_int04_flow::held()&&use.hold.player==polled_equipment.player_id&&
        use.hold.origin==uint8_t(kja_int03::Origin::click)&&
        use.cls!=kja_int04::Cls::bash&&use.cls!=kja_int04::Cls::cut;
    const bool primary_attack=interaction_press.attack(input02_attack_down[0],use_click);
    const auto s=kja_script::read();
    const bool barrier=world_blocked||no_world||loading||s.no_world||s.loading||s.fault;
    key.sync(key_context(),eligible(s)&&!barrier);
    bool bridge_drawn=false;
    action_drawn(bridge_drawn);
    const bool action_attack=attack_input.step(primary_attack,input02_attack_down[1],
        !barrier&&eligible(s)&&input02_active,bridge_drawn);
    if(barrier) {
        block_world();
        if(area_seen)forget_all();
        area_seen=0;drain_verdicts();
        kja_h13::Packet off;off.producer=GetCurrentProcessId();off.session=session;off.qpc=kja::now();
        if(channel.open(true))channel.write(off);wall_ms=GetTickCount64();return;
    }
    const auto wall=GetTickCount64();if(wall>=wall_ms&&!s.pause&&!host.paused)clock_ms+=wall-wall_ms;wall_ms=wall;
    const uint32_t area=input02_area();
    if(area==KJA_ITEM_NONE||!area){key.sync(key_context(),false);drain_verdicts();return;}
    if(area_seen!=area){if(area_seen)forget_all();drain_verdicts();}
    area_seen=area;
    const bool accept=eligible(s);
    // Keyboard seam observes complete buffered taps BEFORE native filtering.
    // Never sample the raw bitmap as another press source: it can lag the DI
    // release and create a second toggle. Context changes drain queued intent.
    const bool pad_toggle=pad_y&&accept&&input02_active;
    const bool toggle=key.take(accept,key_context())||pad_toggle;
    uint32_t ids[3]={polled_equipment.player_id,KJA_ITEM_NONE,KJA_ITEM_NONE};unsigned count=1;
    __try{for(int n=0;n<3;++n){const uint32_t id=kja_companion_native::member_raw(n);
        bool exists=id==KJA_ITEM_NONE||!id;for(unsigned k=0;k<count;++k)exists=exists||ids[k]==id;
        if(!exists&&count<3)ids[count++]=id;}}
    __except(EXCEPTION_EXECUTE_HANDLER){}
    for(auto& a:actors) {
        a.seen=false;
        bool present=false;for(unsigned n=0;n<count;++n)present=present||ids[n]==a.state.actor;
        if(a.state.initialized&&!present)drop_ambient(a);
    }
    // Retire an ambient instance before the same creature can become a party actor.
    for(auto& a:ambient_actors)if(a.state.initialized&&party_id(a.state.actor,ids))drop_ambient(a);
    const bool party_mode=npc_mode()&&!npc_fault&&hn::context.allowed();
    const bool party_scene=scene(s);
    const bool party_suspended=s.gui||s.party||s.approach||s.pause||host.paused||native_hold();
    const bool party_combat_allowed=!party_scene&&!party_suspended;
    bool party_danger=party_combat_allowed&&host.in_combat;
    bool leader_known=false,leader_drawn=true;
    struct Witness {
        kja_enemy_native::Facts facts;
        bool valid=false,incoming=false,ja_motion=false,ja_attack=false,ja_busy=false,ja_threat=false;
    } observed[3]{};
    const auto tick_qpc=kja::now();
    for(unsigned n=0;n<count;++n) {
        auto& w=observed[n];
        if(!ids[n]||ids[n]==KJA_ITEM_NONE)continue;
        w.valid=kja_enemy_native::facts(ids[n],w.facts,false)&&w.facts.area==area;
        if(!w.valid||w.facts.hp<=0)continue;
        w.incoming=incoming_verdict(ids[n],area);
        for(const auto& a:actors)if(a.state.actor==ids[n]&&a.hp_seen&&w.facts.hp<a.hp&&
            w.facts.last_damager!=ids[n]&&w.facts.last_damager!=KJA_ITEM_NONE&&
            kja_enemy_native::is_enemy(ids[n],w.facts.last_damager))w.incoming=true;
        if(n&&kja_enemy::runtime.area==area&&kja_enemy::runtime.peer_fresh)
            for(const auto& slot:kja_enemy::runtime.slot)
                if(slot.grant.object_id==ids[n]&&slot.active_echo&&kja_npc::echoes(slot.status,slot.grant)&&
                    kja_npc::fresh(slot.status.qpc,tick_qpc,kja::frequency())) {
                    w.ja_motion=!slot.transform_only;
                    w.ja_attack=(slot.status.flags&KJA_NPC_S_ATTACKING)!=0;
                    w.ja_busy=(slot.status.flags&(KJA_NPC_S_ATTACKING|KJA_NPC_S_TORSO_BUSY|KJA_NPC_S_BLOCKING))!=0;
                    w.ja_threat=kja_follow::status_enemy_m(slot.status.reserved[2])>=0.f;
                    break;
                }
        party_danger=party_danger||w.incoming||(party_combat_allowed&&
            (w.facts.combat_state!=0||kja_classic::combat_action(w.facts.head)||w.ja_attack||w.ja_threat));
    }
    kja_h13::Packet packet;packet.enabled=1;packet.producer=GetCurrentProcessId();packet.session=session;packet.area=area;
    for(unsigned n=0;n<count;++n) {
        if(!ids[n]||ids[n]==KJA_ITEM_NONE)continue;
        Actor* item=nullptr;for(auto& a:actors)if(a.state.initialized&&a.state.actor==ids[n])item=&a;
        if(!item)for(auto& a:actors)if(!a.state.initialized){item=&a;break;}
        if(!item)continue;auto& a=*item;a.seen=true;
        const auto& witness=observed[n];
        const auto& facts=witness.facts;
        kja_loadout gear{};
        if(!witness.valid||!kja_enemy_native::loadout(ids[n],gear)||!kja_valid_loadout(&gear)) {
            stop_npc_clip(a);release(a);continue;
        }
        if(a.body&&!current(a)) {
            a.registry.forget_all();a.hidden_count=0;a.body=0;a.identity={};
            a.clip={};a.clip_run=0;a.clip_generation=0;a.power[0]=a.power[1]=0;
            a.follow={};a.npc_target=true;a.npc_carried=false;a.npc_contact=0;
            a.refused_model[0][0]=a.refused_model[1][0]=0;
        }
        if(a.state.initialized&&(a.state.controlled!=(n==0)||a.gear.right.object_id!=gear.right.object_id||
            a.gear.left.object_id!=gear.left.object_id)) {
            stop_npc_clip(a);npc_saber(a,gear,false,false);release(a);
            a.follow={};a.npc_target=true;a.npc_carried=false;a.npc_contact=0;
        }
        uint32_t generation=0,epoch=0;
        if(n==0)gear=polled_equipment;
        else for(const auto& slot:kja_enemy::runtime.slot)if(slot.grant.object_id==ids[n]&&kja_enemy::runtime.area==area) {
            gear.revision=slot.grant.loadout_revision;generation=slot.grant.generation;epoch=slot.grant.owner_epoch;
        }
        const bool flourish_before_draw=a.state.drawn;
        a.gear=gear;
        const int old_slot=a.save_slot;
        if(n==0&&active_slot>=0)a.save_slot=active_slot;
        else if(!a.state.initialized)a.save_slot=roster_slot(ids[n]);
        if(old_slot<0&&a.save_slot>=0&&a.seed_applied)
            journal.choose(unsigned(a.save_slot),a.state.choice);
        kja_h13::Input in;in.actor=ids[n];in.area=area;in.right=gear.right.object_id;in.left=gear.left.object_id;in.now=clock_ms;in.frame=frame;
        in.controlled=n==0;in.combat=facts.combat_state!=0;in.paused=s.pause||host.paused;
        in.scene=scene(s);
        if(n==0&&control.requested&&control.combat_mode==KJA_COMBAT_ACTION) {
            in.resume_ranged=gear.right.weapon_class>=KJA_W_PISTOL&&
                gear.right.weapon_class<=KJA_W_HEAVY&&
                kja_fpweapon::present(gear.right.object_id)&&
                (!kja_fpweapon::present(gear.left.object_id)||
                 (gear.right.weapon_class==KJA_W_PISTOL&&gear.left.weapon_class==KJA_W_PISTOL));
            if(in.scene)in.cinematic=s.cutscene||s.stunt||s.movie
                ?kja_fpcut01::Scene::cutscene:kja_fpcut01::Scene::dialogue;
        }
        const bool waiting355=n==0&&control.combat_mode!=KJA_COMBAT_CLASSIC&&!control.active&&!input02_active;
        in.suspended=s.gui||s.party||s.approach||(!waiting355&&native_hold());
        in.seed=choice_for(a.save_slot);
        in.incoming=witness.incoming;
        a.hp=facts.hp;a.hp_seen=true;
        // Commandable is cleared by JA ownership as well: use the actual
        // GetPlayerRestrictMode chain, never that unrelated ownership byte.
        in.restricted=n==0&&restricted(ids[n]);
        if(n)in.combat=in.combat||witness.ja_threat;
        in.toggle=n==0&&toggle;in.draw=n==0&&accept&&input02_draw_edge&&input02_active;
        in.attack=n==0?accept&&(action_attack||
            (control.combat_mode==KJA_COMBAT_CLASSIC&&classic_sample.player==ids[n]&&
             (classic_sample.queued||classic_sample.started))||(waiting355&&facts.combat_state!=0&&kja_classic::combat_action(facts.head))):
            facts.combat_state!=0&&kja_classic::combat_action(facts.head);
        // Native KOTOR attacks remain K2's. The native combat state draws for
        // its round; never consume a native click or mutate an action queue.
        const unsigned busy53=n==0?((kja_throw::yielding()?1u:0u)|(kja_item_runtime::animation.live()?2u:0u)|
            (flourish.phase!=kja_flourish::idle?4u:0u)|(blaster02_arms.firing?8u:0u)):0u; // The busy sources, kept for the log
        in.busy=busy53!=0;
        if(n==0) {
            kja_input_state ack{};
            if(input02_channel.read(ack)&&ack.signature==input01.signature&&
                kja_input02::valid(ack,kja::now(),kja::frequency(),ids[n],gear.revision))
                in.busy=in.busy||(ack.capabilities&kja_h13::input_busy)!=0;
        } else {
            in.busy=witness.ja_busy;
            in.attack=in.attack||witness.ja_attack;
        }
        // Rehydrate a newly resolved roster identity once. A local combat or
        // key event takes precedence over an older save value for that actor.
        if(a.save_slot>=0&&journal.loaded&&!a.seed_applied) {
            if(a.state.initialized)a.state.choice=in.seed;
            a.seed_applied=true;
        }
        const auto previous=a.state.initialized?a.state.choice:in.seed;
        const bool scene_hand=posecut53::hand_in_scene(s,gear,area);
        if(scene_hand&&n==0&&a.state.initialized&&a.state.drawn){
            // Pause the automatic draw deadline while native presentation borrows the hand.
            if(a.state.until>a.state.last&&in.now>=a.state.last){
                const auto remaining=a.state.until-a.state.last;
                a.state.until=remaining>UINT64_MAX-in.now?UINT64_MAX:in.now+remaining;
            }
            a.state.last=in.now;
        }else a.state.step(in);
        if(n==0&&a.state.choice==kja_h13::Choice::Away&&a.state.drawn&&in.busy){ // Which move keeps the weapon out
            static uint64_t last53=0;
            if(in.now<last53||in.now-last53>=500){last53=in.now;
                log("HOLSTERWAIT53 busy actor=%08x throw=%u item=%u flourish=%u arms=%u ja=%u waited_ms=%llu",ids[n],busy53&1u,(busy53>>1)&1u,
                    (busy53>>2)&1u,(busy53>>3)&1u,unsigned(busy53==0),(unsigned long long)(in.now-a.state.away_at));}}
        a.fp=n==0&&(fpv08_fp_on()||fpv01_render);
        if(n==0&&pad_toggle){
            static uint64_t last_pad_y=0;
            if(!last_pad_y||wall-last_pad_y>=200){
                last_pad_y=wall;
                log("FPPAD53 holster source=pad_y camera=%s actor=%08x result=%s drawn=%d",
                    j&&!(j->flags&KJA_JA_THIRD_PERSON)?"fp":"3p",ids[n],a.state.reason,int(a.state.drawn));
            }
        }
        if(a.state.choice!=previous||(!a.seed_applied&&
            (in.incoming||(!in.scene&&!in.restricted&&!in.paused&&!in.suspended&&in.attack)))) {
            if(a.save_slot>=0)journal.choose(unsigned(a.save_slot),a.state.choice);
            a.seed_applied=true;
        }
        const bool native_weapon=n==0&&(kja_throw::yielding()||native_weapon_action());
        bool npc_blocked=false,display_drawn=a.state.drawn;
        if(n==0) {
            const auto& cinematic=a.state.cinematic_draw;
            // A drawn hand that the scene borrowed belongs to the native actor.
            // Release only our matching carried copy and saved visibility.
            if(scene_hand||(in.scene&&cinematic.pending!=kja_fpcut01::Scene::none))release(a);
            else paint(a,facts.hp>0,!native_weapon);
            if(cinematic.resumed!=kja_fpcut01::Scene::none&&a.state.drawn&&facts.hp>0)
                log("FPCUT01 resume reason=%s frame=%u actor=%08x area=%08x rev=%u right=%08x left=%08x class=%u drawn=1",
                    kja_fpcut01::name(cinematic.resumed),frame,ids[n],area,gear.revision,
                    gear.right.object_id,gear.left.object_id,gear.right.weapon_class);
            input02_drawn=a.state.drawn;party01_memory.put(ids[n],input02_drawn);party01_valid=true;
            leader_known=facts.hp>0;leader_drawn=a.state.drawn;
            if(facts.hp>0&&input02_active&&
               kja_flourish::confirmed_manual_draw(flourish_before_draw,a.state.drawn,!strcmp(a.state.reason,"draw_key")))
                flourish_draw_committed=true;
            party_danger=party_danger||(party_combat_allowed&&in.attack);
        } else if(scene_hand) {
            npc_blocked=true;display_drawn=true;
            present_npc(a,true,false,false,witness.ja_motion);
        } else if(party_mode) {
            // too"): a JA-posed party member with BOTH hands empty counted as blocked (npc_armed=false), so JA never got drawn=0
            // and kept its fists ready stance. Bare hands now follow the leader like a carried weapon (JA: WP_NONE = normal idle).

            const bool bare55=witness.ja_motion&&gear.right.object_id==KJA_ITEM_NONE&&gear.left.object_id==KJA_ITEM_NONE;
            const auto sheath55=a.state.sheath;
            npc_blocked=party_scene||facts.scripted_queue||facts.hp<=0||(!npc_armed(gear)&&!bare55);
            const bool danger=party_danger||in.incoming||(party_combat_allowed&&(in.attack||in.busy));
            const bool drawn=a.follow.step({clock_ms,n,!npc_blocked,party_suspended,leader_known,leader_drawn,danger});
            display_drawn=drawn;
            a.state.sheath=drawn?kja_h13::Sheath::Drawn:kja_h13::Sheath::Holstered;
            a.state.reason=drawn?(danger?"party_combat":"leader_drawn"):"leader_holstered";
            if(bare55&&a.state.sheath!=sheath55)log("COMPHOL55 actor=%08x bare_hands=1 drawn=%d reason=%s blocked=%d",
                ids[n],int(drawn),a.state.reason,int(npc_blocked));
            if(!party_suspended||danger||npc_blocked)
                present_npc(a,drawn,danger&&!npc_blocked,!npc_blocked,witness.ja_motion);
        } else {
            if(a.npc_contact||a.npc_carried||a.clip.active||a.power[0]||a.power[1])
                present_npc(a,true,false,false,witness.ja_motion);
            a.follow={};
            paint(a,facts.hp>0,true);
        }
        if(packet.count<kja_h13::actors) {
            auto& w=packet.actor[packet.count++];w.actor=ids[n];w.area=area;w.right=gear.right.object_id;w.left=gear.left.object_id;
            w.revision=gear.revision;w.drawn=display_drawn;w.sheath=uint32_t(a.state.sheath);w.serial=a.state.serial;w.controlled=n==0;
            w.blocked=in.scene||in.restricted||npc_blocked;
            w.generation=generation;w.epoch=epoch;
        }
    }
    tick_ambient(area,ids,s);
    drain_verdicts();
    if(journal.pending&&journal.loaded&&!save_refused)persist(true);
    packet.qpc=kja::now();if(channel.open(true))channel.write(packet);
}
template<unsigned N>
bool skin_actors(Actor (&group)[N],uintptr_t gob) {
    for(auto& a:group) {
        bool child=a.registry.owned(gob),hand=false;
        for(unsigned i=0;i<a.hidden_count;++i)if(a.hidden[i].root.gob==gob)hand=true;
        if(!child&&!hand)continue;if(!current(a))return true;
        if(child)for(unsigned h=0;h<2;++h)if(a.registry.rec[h].child==gob&&a.registry.mine(a.body,gob)) {
            a.io.place(gob,a.trs[h]);const auto r=hn::root(gob);if(!r.part)return true;
            const bool fp=a.state.controlled&&fpv01_render;
            __try{*reinterpret_cast<uint8_t*>(r.part+0x2c)=!fp&&a.hidden_count?1:0;}__except(EXCEPTION_EXECUTE_HANDLER){}
        }
        if(hand&&!(a.state.controlled&&fpv01_render))for(unsigned i=0;i<a.hidden_count;++i) {
            const auto& e=a.hidden[i];if(e.root.gob!=gob)continue;
            if(e.parent!=a.body&&!a.io.listed(a.body,e.parent))continue;
            if(!a.io.listed(e.parent,gob))continue;
            const auto r=hn::root(gob);if(r.part&&r.same(e.root))holster01_hide_raw(r.part);
        }
        return true;
    }
    return false;
}
void before_skin(uintptr_t gob) {
    if(!enabled||!gob||GetCurrentThreadId()!=game_thread||hn::context.faulted)return;
    const auto s=kja_script::read();if(s.fault||s.loading||s.no_world)return;
    if(!skin_actors(actors,gob))skin_actors(ambient_actors,gob);
}
} // namespace holster13s1

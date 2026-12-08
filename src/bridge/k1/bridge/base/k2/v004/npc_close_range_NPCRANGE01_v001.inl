// Runtime members. Only fixed names are dispatched, through the already used
// exact-EXE/game-thread idle-VM RunScript boundary. No caller-supplied script.
bool npcr_enabled=false,npcr_k1_foundry=false;
bool meleegrant13s=true; // 0 = byte-identical 13r script dispatch/policy
kja_npcr::Config npcr_config{};
kja_npcr::State npcr_memo[64]{};
uint32_t npcr_area=NONE,npcr_host=0,npcr_visit=0,npcr_player=NONE;
bool npcr_sidearm_installed=false;
// admission was the arena tag KJA_AT_OWNED through strcmp. Native tags read lower case and the Foundry terminal spawns carry
// kja_s2_owned, so no actor ever passed. Scope 1 = every hostile humanoid
// JA-owned enemy in any module, like KOTOR 2 itself (GN_EquipAppropriateWeapon draws a melee weapon inside 3 m).

int npcr_scope=1;
bool melee57_boss=true;uint32_t melee57_seen[KJA_NPC_SLOTS]{}; // Boss-flagged gunners draw a blade too
uint8_t npcr_why[KJA_NPC_SLOTS]{};
// A non-Force humanoid
// enemy holding a blade with a gun in its OWN inventory is managed like a shooter (gun beyond leave_m, blade inside enter_m).
// [kja] owngun57=1 (0 = as shipped), owngun57_recheck_ms=2000.
bool owngun57_on=true;unsigned owngun57_recheck_ms=2000;
struct Owngun57Memo{uint32_t id=0,gen=0,item=0;uint64_t next=0;};
Owngun57Memo owngun57_memo[KJA_NPC_SLOTS]{};

using GripActor=kja_grip_equip::Actor;
using GripGroup=kja_grip_equip::Group;
using GripProbe=kja_grip_equip::Probe;
using GripEquip=kja_grip_equip::Equipment;
bool (*grip_rank_candidate)(uint32_t caster,uint32_t actor)=nullptr;
uint32_t equipped_grip_aim=NONE,equipped_grip_spell=NONE;
GripGroup equipped_grip_group{};
uint64_t equipped_grip_refresh=0;

void grip_equipment_focus(uint32_t spell,uint32_t aim,bool held) {
    if(!held){spell=NONE;aim=NONE;}
    if(aim!=equipped_grip_aim || spell!=equipped_grip_spell){
        equipped_grip_group={};equipped_grip_refresh=0;
    }
    equipped_grip_aim=aim;
    equipped_grip_spell=spell;
}
float grip_distance(const kja_vec3& a,const kja_vec3& b) const {
    const float dx=a.x-b.x,dy=a.y-b.y,dz=a.z-b.z;
    return dx*dx+dy*dy+dz*dz;
}
bool grip_actor(GripActor identity,nat::Facts& actor) const {
    const auto* entity=snapshot_entity(combat_context,identity.id);
    return identity.generation && entity && kja_cb::valid(*entity) &&
        entity->generation==identity.generation && entity->hp>0 &&
        nat::facts(identity.id,actor,false) && actor.valid && actor.area==area && actor.hp>0;
}
bool grip_seat_ready(GripActor actor) const {
    const int seat=live_slot02(actor.id);
    return seat>=0 && slot[seat].active_echo && owner.slot[seat].generation==actor.generation &&
        out.grants[seat].state==KJA_NPC_OWNED && out.grants[seat].generation==actor.generation;
}
bool grip_auto_switch(GripActor actor) const {
    const kja_npcr::Key key{area,actor.id,actor.generation,out.host_epoch};
    for(const auto& memo:npcr_memo)
        if(memo.initialized && memo.key==key && memo.requests && memo.pending!=kja_npcr::Mode::none &&
           ms()>=memo.pending_at && ms()-memo.pending_at<kja_grip_equip::WaitMs)return true;
    return false;
}
GripGroup grip_rank(uint32_t spell,GripActor aim,const nat::Facts& caster) const {
    GripGroup result;
    if(spell!=kja_grip_equip::Dominion){result.add(aim);return result;}
    if(!grip_rank_candidate)return result;
    struct Candidate {GripActor key; float distance; unsigned order;};
    std::array<Candidate,KJA_CB_ENTITIES> candidates{};
    unsigned count=0;
    for(unsigned i=0;i<combat_context.entity_count && i<KJA_CB_ENTITIES;++i){
        const auto& entity=combat_context.entities[i];
        if(entity.object_id==player || !kja_cb::valid(entity) || entity.hp<=0 ||
           kja_companion_native::member(entity.object_id) || !nat::is_enemy(entity.object_id,player))continue;
        const GripActor key{entity.object_id,entity.generation};
        nat::Facts facts{};
        if(!grip_actor(key,facts))continue;
        const float distance=grip_distance(facts.feet,caster.feet);
        if(std::isfinite(distance) && distance<=64.f)candidates[count++]={key,distance,i};
    }
    std::sort(candidates.begin(),candidates.begin()+count,[](const Candidate& a,const Candidate& b){
        return a.distance==b.distance?a.order<b.order:a.distance<b.distance;
    });
    kja_grip_equip::Near nearest;
    for(unsigned i=0;i<count && nearest.group.count<3;++i)
        if(grip_rank_candidate(player,candidates[i].key.id))nearest.offer(candidates[i].key,candidates[i].distance);
    return nearest.group;
}
GripProbe grip_equipment_probe(uint32_t spell,uint32_t aim,uint32_t caster_id,uint32_t cast_area,
                               const GripProbe* waiting) {
    GripProbe result;
    if(waiting)result.equipment=GripEquip::invalid;
    if(!live() || !npcr_enabled || !s.takeover || !frame_ok || !in.requested || !in.action || in.scripted ||
       in.loading || in.gui || in.paused || !in.focus || !peer_fresh || area!=cast_area || player!=caster_id ||
       area!=npcr_area || out.host_epoch!=npcr_host || combat_context.area_id!=area ||
       combat_context.host_epoch!=out.host_epoch || combat_context.player_id!=player)return result;
    nat::Facts caster{},target{};
    if(!nat::facts(player,caster,false) || !caster.valid || caster.area!=area || caster.hp<=0)return result;
    const auto* target_snapshot=snapshot_entity(combat_context,aim);
    if(!target_snapshot)return result;
    result.scope={out.host_epoch,area,player};
    result.aim={aim,target_snapshot->generation};
    if(!grip_actor(result.aim,target) || !nat::is_enemy(aim,player))return result;
    if(waiting){
        if(!(result.scope==waiting->scope) || !(result.aim==waiting->aim))return result;
        bool all_ready=true;
        for(unsigned i=0;i<waiting->switches.count;++i){
            const auto key=waiting->switches.actors[i];
            nat::Facts facts{};
            if(!grip_actor(key,facts) || !nat::is_enemy(key.id,player) || facts.scripted_queue ||
               facts.dialog_owner!=DIALOG_NONE || !scene_actor_allowed02(key.id,facts) ||
               (spell==kja_grip_equip::Dominion && grip_distance(facts.feet,caster.feet)>64.f))return result;
            if(!grip_seat_ready(key))all_ready=false;
        }
        if(!all_ready){result.equipment=GripEquip::switching;return result;}
        const auto current=grip_rank(spell,result.aim,caster);
        for(unsigned i=0;i<waiting->switches.count;++i)
            if(!current.contains(waiting->switches.actors[i]))return result;
        for(unsigned i=0;i<current.count;++i){
            const auto key=current.actors[i];
            if(grip_auto_switch(key) && !grip_seat_ready(key)){
                result.equipment=GripEquip::switching;return result;
            }
        }
        result.equipment=GripEquip::ready;
        return result;
    }
    const bool group=spell==kja_grip_equip::Dominion;
    bool possible=false;
    for(const auto& memo:npcr_memo){
        const GripActor candidate{memo.key.actor,memo.key.generation};
        if(!memo.initialized || (!group && !(candidate==result.aim)) ||
           !grip_auto_switch(candidate) || grip_seat_ready(candidate))continue;
        nat::Facts facts{};
        if(grip_actor(candidate,facts) && nat::is_enemy(candidate.id,player) &&
           scene_actor_allowed02(candidate.id,facts) && !facts.scripted_queue && facts.dialog_owner==DIALOG_NONE &&
           (!group || grip_distance(facts.feet,caster.feet)<=64.f)){possible=true;break;}
    }
    if(!possible)return result;
    const auto current=grip_rank(spell,result.aim,caster);
    for(unsigned i=0;i<current.count;++i){
        const auto key=current.actors[i];
        if(grip_auto_switch(key) && !grip_seat_ready(key))result.switches.add(key);
    }
    if(result.switches.count)result.equipment=GripEquip::switching;
    return result;
}


void npcr_configure(const wchar_t* dir) {
    wchar_t path[MAX_PATH]{};swprintf_s(path,L"%s\\kja_enemy_ai.ini",dir);
    npcr_enabled=GetPrivateProfileIntW(L"close_range",L"enabled",0,path)!=0;
    wchar_t mgini[MAX_PATH]{};swprintf_s(mgini,L"%s\\kja_bridge.ini",dir);
    meleegrant13s=GetPrivateProfileIntW(L"kja",L"meleegrant13s",1,mgini)!=0;
    owngun57_on=GetPrivateProfileIntW(L"kja",L"owngun57",1,mgini)!=0;
    owngun57_recheck_ms=GetPrivateProfileIntW(L"kja",L"owngun57_recheck_ms",2000,mgini);if(owngun57_recheck_ms<500)owngun57_recheck_ms=500;
    for(auto& m:owngun57_memo)m={};
    if(log)log("OWNGUN57 config enabled=%d recheck_ms=%u",int(owngun57_on),owngun57_recheck_ms);
    if(log)log("MELEEGRANT13S config enabled=%d legacy_scripts=unchanged item_authority=K2",int(meleegrant13s));
    npcr_config={};
    auto value=[&](const wchar_t* name,int def){return int(GetPrivateProfileIntW(L"close_range",name,def,path));};
    npcr_config.enter_m=.01f*float(value(L"enter_cm",400));
    npcr_config.leave_m=.01f*float(value(L"leave_cm",700));
    npcr_config.dwell_ms=uint64_t(value(L"dwell_ms",800));
    npcr_k1_foundry=value(L"hosted_k1_foundry",0)!=0;
    npcr_scope=value(L"scope",1)!=0?1:0;for(auto& w:npcr_why)w=0;
    melee57_boss=value(L"boss_sidearm",1)!=0;for(auto& m:melee57_seen)m=0;
    if(log)log("MELEE57 config boss_sidearm=%d",int(melee57_boss));
    if(!npcr_config.valid()||npcr_config.enter_m>4.f||npcr_config.leave_m<7.f)npcr_enabled=false;
    for(auto& m:npcr_memo)m={};npcr_area=NONE;npcr_host=0;
    wchar_t sidearm[MAX_PATH]{};
    std::string sidearm_sha;
    uint64_t sidearm_bytes=0;
    npcr_sidearm_installed=npcr_enabled&&npcr_scope&&
        swprintf_s(sidearm,L"%s\\..\\Override\\kja_npc_sidearm.uti",dir)>0&&
        kja_modrt::sha256_file(sidearm,sidearm_sha,sidearm_bytes)&&sidearm_bytes==787&&
        sidearm_sha=="7c47c1d6ba08eb004bc81c4b50f67ad3a59624001048a687960b9612d1bd8585";
    if(log)log("HUMANOIDDRAW228 sidearm_provider=%d",int(npcr_sidearm_installed));
    if(log)log("NPCRANGE01 config enabled=%d enter=%.2f leave=%.2f dwell=%llu scope=%s",int(npcr_enabled),
        double(npcr_config.enter_m),double(npcr_config.leave_m),static_cast<unsigned long long>(npcr_config.dwell_ms),npcr_scope?"hostile_humanoid":"arena_tag");
}
bool npcr_script(const kja_testkit_native::Vm& v,uint32_t actor,kja_npcr::Mode mode,bool mg13s) {
    namespace tn=kja_testkit_native;
    char name[17]{};
    if(mode==kja_npcr::Mode::melee)strcpy_s(name,mg13s?"kja_mg13s_near":"kja_npcr_near");
    else if(mode==kja_npcr::Mode::ranged)strcpy_s(name,mg13s?"kja_mg13s_far":"kja_npcr_far");
    else return false;
    tn::ExoStr text{name,uint32_t(strlen(name))};
    // Signature is the same scoped RunScript primitive used by CREATURE02.
    __try {const int result=reinterpret_cast<int(__thiscall*)(uintptr_t,tn::ExoStr*,uint32_t,int)>(0x6fd8d0)(v.vm,&text,actor,1);
        if(log)log("PT1WEAPON01 script id=%08x name=%s native_result=%d confirmation=loadout_readback_required",actor,name,result);
        return true;} // queued retains its dispatch meaning; native_result is not equip confirmation
    __except(EXCEPTION_EXECUTE_HANDLER){nat::fail("NPCRANGE01 script");return false;}
}
// These two stock handlers enumerate this actor's native item repository.
bool npcr_inventory_next(const kja_testkit_native::Vm& v,uint32_t actor,bool first,uint32_t& id) {
    namespace tn=kja_testkit_native;
    const int action=first?339:340;
    constexpr uintptr_t entry=0x680830;
    bool ok=false,restore=false;
    __try {
        if(tn::depth(v)!=0||reinterpret_cast<const uintptr_t*>(v.table)[action]!=entry||
            memcmp(reinterpret_cast<const void*>(entry),"\x55\x8b\xec\x81\xec\xd4\x00\x00",8))return false;
        restore=true;
        ok=tn::push_object(v,actor)&&tn::run(v,action,1)>=0&&tn::pop_object(v,&id);
    } __except(EXCEPTION_EXECUTE_HANDLER) {ok=false;}
    if(restore)tn::restore(v,0);
    return ok;
}
enum class CloseInventory { invalid, absent, blade };
static constexpr char npcr_sidearm_resref[]="kja_npc_sidearm";
static constexpr int npcr_sidearm_base=5;

bool npcr_native_pinned(const kja_testkit_native::Vm& v,int action,uintptr_t address,const char* bytes) {
    namespace tn=kja_testkit_native;
    __try {
        return tn::depth(v)==0&&reinterpret_cast<const uintptr_t*>(v.table)[action]==address
            &&memcmp(reinterpret_cast<const void*>(address),bytes,8)==0;
    } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
bool npcr_item_owner(const kja_testkit_native::Vm& v,uint32_t item,uint32_t& owner_id) {
    namespace tn=kja_testkit_native;
    owner_id=tn::invalid_object;
    if(!npcr_native_pinned(v,29,0x681350,"\x55\x8b\xec\x83\xec\x28\x89\x4d"))return false;
    bool ok=false;
    __try {
        ok=tn::push_object(v,item)&&tn::run(v,29,1)>=0&&tn::pop_object(v,&owner_id);
    } __except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    tn::restore(v,0);
    return ok;
}
bool npcr_carries(const kja_testkit_native::Vm& v,uint32_t actor,uint32_t item) {
    uint32_t actual=0;
    return item&&npcr_item_owner(v,item,actual)&&actual==actor;
}
bool npcr_knows_melee(uint32_t actor) {
    const uint16_t feat=44;
    uint16_t known=0;
    return nat::feats(actor,&feat,1,&known,1)==1&&known==feat;
}
bool npcr_proficiency(const kja_testkit_native::Vm& v,uint32_t actor) {
    namespace tn=kja_testkit_native;
    if(npcr_knows_melee(actor))return true;
    if(!npcr_native_pinned(v,786,0x6884b0,"\x55\x8b\xec\x83\xec\x2c\x89\x4d"))return false;
    bool ok=false;
    __try {
        ok=tn::push_object(v,actor)&&tn::push_int(v,44)&&tn::run(v,786,2)>=0;
    } __except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    tn::restore(v,0);
    return ok&&npcr_knows_melee(actor);
}
// Return the exact runtime object's tag and flags. A tag identifies our custom
// inventory item for reuse, while fresh creation is authorized only by its return ID.
bool npcr_sidearm_state(uint32_t item,bool& special,uint32_t* flags=nullptr,bool clear_fresh=false) {
    namespace tn=kja_testkit_native;
    special=false;
    __try {
        const uintptr_t app=*reinterpret_cast<const uintptr_t*>(tn::app_global);
        const uintptr_t srv=app?tn::at<uintptr_t>(app,8):0;
        if(!srv)return false;
        const auto at=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uint32_t)>(tn::item_by_id_fn)(srv,item);
        if(!at)return false;
        const auto tag=tn::at<tn::ExoStr>(at,0x28);
        if(!tag.c||tag.len!=sizeof(npcr_sidearm_resref)-1||
            memcmp(tag.c,npcr_sidearm_resref,sizeof(npcr_sidearm_resref)-1)!=0)return !clear_fresh;
        special=true;
        if(tn::at<int>(at,0x0c)!=npcr_sidearm_base||(tn::at<uint32_t>(at,0x2cc)&0xffffu)!=1)return false;
        auto& item_flags=tn::at<uint32_t>(at,0x2c8);
        const uint32_t before=item_flags;
        if(clear_fresh)item_flags=kja_npcr::without_drop(before);
        if(flags)*flags=item_flags;
        return !clear_fresh||item_flags==kja_npcr::without_drop(before);
    } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
bool npcr_discard_new_sidearm(const kja_testkit_native::Vm& v,uint32_t actor,uint32_t item) {
    namespace tn=kja_testkit_native;
    if(!npcr_carries(v,actor,item)||!npcr_native_pinned(v,241,0x670760,"\x55\x8b\xec\x83\xec\x7c\x89\x4d"))return false;
    bool ok=false;
    __try {
        ok=reinterpret_cast<int(__thiscall*)(uintptr_t,float)>(0x6fda00)(v.vm,0.f)!=0
            &&tn::push_object(v,item)&&tn::run(v,241,2)>=0;
    } __except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    tn::restore(v,0);
    return ok;
}
CloseInventory npcr_find_blade(const kja_testkit_native::Vm& v,uint32_t actor,uint32_t& selected,bool vibro_only=false) {
    namespace tn=kja_testkit_native;
    uint32_t backup=0,prior=0;
    selected=0;
    for(int i=0;i<128;++i) {
        uint32_t item=0;
        if(!npcr_inventory_next(v,actor,i==0,item)||!item||item==prior)return CloseInventory::invalid;
        if(item==tn::invalid_object){
            selected=backup;
            return backup?CloseInventory::blade:CloseInventory::absent;
        }
        prior=item;
        tn::ItemInfo facts{};
        if(!tn::item(item,facts)||!facts.valid)return CloseInventory::invalid;
        if(facts.base<0||facts.base>7)continue;
        if(vibro_only) {
            // Effective hosted K2 baseitems in both campaigns: Vibro_Sword.
            // Vibro_Blade and Vibro_Double_Blade.
            if(facts.base!=3 && facts.base!=5 && facts.base!=7)continue;
            bool plot=false;
            if(!npcr_native_pinned(v,455,0x687790,"\x55\x8b\xec\x83\xec\x1c\x89\x4d")||
               !kja_sabergui_native::sbr2host::plot_flag(v,item,plot))return CloseInventory::invalid;
            if(plot)continue;
        }
        bool special=false;
        uint32_t flags=0;
        if(!npcr_sidearm_state(item,special,&flags)||!npcr_carries(v,actor,item))return CloseInventory::invalid;
        if(!special){selected=item;return CloseInventory::blade;}
        if(backup||kja_npcr::droppable(flags))return CloseInventory::invalid;
        backup=item;
    }
    return CloseInventory::invalid;
}
uint32_t npcr_create_sidearm(const kja_testkit_native::Vm& v,uint32_t actor) {
    namespace tn=kja_testkit_native;
    if(!npcr_sidearm_installed||
        !npcr_native_pinned(v,31,0x66f480,"\x55\x8b\xec\x6a\xff\x68\xeb\x9d"))return 0;
    tn::ItemInfo prior{},created{};
    if(!tn::possessed(v,actor,npcr_sidearm_resref,prior)||prior.valid)return 0;
    if(!tn::create(v,npcr_sidearm_resref,actor,1,true,created)||!created.valid
       ||created.base!=npcr_sidearm_base||created.stack!=1||!npcr_carries(v,actor,created.id))return 0;
    bool special=false;
    uint32_t flags=0;
    if(!npcr_sidearm_state(created.id,special,&flags,true)||!special||kja_npcr::droppable(flags)){
        const bool discarded=special&&npcr_discard_new_sidearm(v,actor,created.id);
        if(log)log("HUMANOIDDRAW228 sidearm_refused actor=%08x item=%08x cleanup_queued=%d",actor,created.id,int(discarded));
        return 0;
    }
    if(log)log("HUMANOIDDRAW228 sidearm_prepared actor=%08x item=%08x drop=0 flags=%08x",actor,created.id,flags);
    return created.id;
}

enum class CloseEquip { right,left,stow_left };
kja_npcr::Hands npcr_hands(const kja_loadout& load)const {
    const auto id=[](const kja_equipped_weapon& w){return w.object_id==KJA_ITEM_NONE?0u:w.object_id;};
    return {id(load.right),id(load.left)};
}
// Weapon class of an inventory item, read exactly like the equipped-weapon reader (equipment_v001: GetBase
// 0x006d6e30 on the item, then kja_classify_weapon on the effective baseitems row).
uint32_t owngun57_class(uint32_t id)const{
    namespace tn=kja_testkit_native;
    __try{
        const uintptr_t app=*reinterpret_cast<uintptr_t*>(tn::app_global),srv=app?tn::at<uintptr_t>(app,8):0;if(!srv)return KJA_W_UNKNOWN;
        const uintptr_t it=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uint32_t)>(tn::item_by_id_fn)(srv,id);if(!it)return KJA_W_UNKNOWN;
        const uintptr_t base=reinterpret_cast<uintptr_t(__thiscall*)(void*)>(0x006d6e30)(reinterpret_cast<void*>(it));if(!base)return KJA_W_UNKNOWN;
        return kja_classify_weapon(tn::at<uint32_t>(it,0x0c),*reinterpret_cast<uint8_t*>(base+0xac),*reinterpret_cast<uint8_t*>(base+8),
            *reinterpret_cast<uint8_t*>(base+9),*reinterpret_cast<uint8_t*>(base+0x1a));
    }__except(EXCEPTION_EXECUTE_HANDLER){return KJA_W_UNKNOWN;}
}
// The first gun the actor itself owns (never the KJA sidearm or a special item).
uint32_t owngun57_find(const kja_testkit_native::Vm& v,uint32_t actor){
    uint32_t prior=0;
    for(int i=0;i<128;++i){
        uint32_t item=0;
        if(!npcr_inventory_next(v,actor,i==0,item)||!item||item==prior||item==kja_testkit_native::invalid_object)return 0;
        prior=item;
        if(!kja_blaster::ranged(owngun57_class(item)))continue;
        bool special=false;uint32_t flags=0;
        if(!npcr_sidearm_state(item,special,&flags)||special||!npcr_carries(v,actor,item))continue;
        return item;
    }
    return 0;
}
uint32_t owngun57_lookup(int i,uint32_t id,uint32_t gen){
    auto& m=owngun57_memo[i];const uint64_t now=ms();
    if(m.id==id&&m.gen==gen&&now<m.next)return m.item;
    kja_testkit_native::Vm v{};
    if(kja_testkit_native::open(v)!=kja_testkit_native::Open::ok)return 0; // VM busy: ask again next frame
    const uint32_t before=m.id==id&&m.gen==gen?m.item:0u,item=owngun57_find(v,id);
    m.id=id;m.gen=gen;m.item=item;m.next=now+owngun57_recheck_ms;
    if(item!=before&&log)log("OWNGUN57 carried id=%08x gen=%u gun=%08x class=%u",id,gen,item,item?owngun57_class(item):0u);
    return item;
}
bool npcr_gun_shape(const kja_loadout& load)const {
    const auto hands=npcr_hands(load);
    return hands.right&&kja_blaster::ranged(load.right.weapon_class)
        &&((!hands.left&&load.left.weapon_class==KJA_W_NONE)
            ||(hands.left!=hands.right&&hands.left&&load.right.weapon_class==KJA_W_PISTOL
               &&load.left.weapon_class==KJA_W_PISTOL));
}
bool npcr_melee_class(uint32_t w)const {
    return w==KJA_W_MELEE||w==KJA_W_MELEE_STAFF;
}
bool npcr_equip_by_item(const kja_testkit_native::Vm& v,uint32_t item,CloseEquip operation) {
    namespace tn=kja_testkit_native;
    char name[17]{};
    const char* script=operation==CloseEquip::left?"kja_gun_eql":
        operation==CloseEquip::stow_left?"kja_gun_stow":"kja_rifle_equip";
    strcpy_s(name,script);
    tn::ExoStr text{name,uint32_t(strlen(name))};
    __try {
        return reinterpret_cast<int(__thiscall*)(uintptr_t,tn::ExoStr*,uint32_t,int)>(0x6fd8d0)(v.vm,&text,item,1)>=0;
    } __except(EXCEPTION_EXECUTE_HANDLER) {nat::fail("RIFLEDRAW225 equip");return false;}
}
void npcr_world(uint32_t next_area,uint32_t next_player,uint32_t visit,bool load) {
    if(load||npcr_area!=next_area||npcr_player!=next_player||npcr_visit!=visit) {
        for(auto& memo:npcr_memo)memo={};
        for(auto& why:npcr_why)why=0;
        equipped_grip_refresh=0;equipped_grip_group={};
    }
    npcr_area=next_area;npcr_player=next_player;npcr_visit=visit;
}
kja_npcr::State* npcr_rebind(uint32_t id,uint32_t generation,const kja_loadout& load,bool& hold) {
    hold=false;
    const kja_npcr::Key next{area,id,generation,combat_context.host_epoch};
    for(auto& memo:npcr_memo) {
        if(!memo.initialized||memo.key.area!=area||memo.key.actor!=id||!memo.original_guns.right)continue;
        if(memo.key==next)return &memo;
        const auto actor=nat::creature(id);
        const auto hands=npcr_hands(load);
        if(!kja_npcr::can_resume(memo,actor,npcr_visit,hands,npcr_melee_class(load.right.weapon_class),
                                 npcr_gun_shape(load))){
            memo={};
            return nullptr;
        }
        kja_testkit_native::Vm vm{};
        if(kja_testkit_native::open(vm)!=kja_testkit_native::Open::ok){
            const auto now=ms();
            if(!memo.rebind_at)memo.rebind_at=now;
            hold=now>=memo.rebind_at&&now-memo.rebind_at<npcr_config.retry_ms;
            if(!hold)memo={};
            return nullptr;
        }
        nat::Facts facts{};
        if(!nat::facts(id,facts,false)||!facts.valid||facts.hp<=0||facts.area!=area
            ||!facts.commandable||facts.dialog_owner!=DIALOG_NONE||facts.scripted_queue
            ||!scene_actor_allowed02(id,facts)||!nat::is_enemy(id,player)||kja_companion_native::member(id)
            ||!npcr_carries(vm,id,memo.original_guns.right)
            ||(memo.original_guns.left&&!npcr_carries(vm,id,memo.original_guns.left))){
            memo={};
            return nullptr;
        }
        if(log)log("HUMANOIDDRAW228 ledger_rebound id=%08x visit=%u old=%u/%u new=%u/%u right=%08x left=%08x",
            id,npcr_visit,memo.key.host,memo.key.generation,next.host,next.generation,memo.original_guns.right,memo.original_guns.left);
        memo.key=next;memo.rebind_at=0;
        memo.release_acked=false; // Never reuse the old peer's ownership evidence.
        memo.release_epoch=0;
        return &memo;
    }
    return nullptr;
}

void npcr_note_release(const kja_npc_grant& key,const kja_npc_status* st) {
    if(!st||key.release_reason!=KJA_NPC_R_LOADOUT||st->state!=KJA_NPC_JA_RELEASED||
       !kja_npc::echoes(*st,key)||!kja_npc::fresh(st->qpc,now_qpc,freq))return;
    const kja_npcr::Key actor{area,key.object_id,key.generation,out.host_epoch};
    for(auto& memo:npcr_memo)
        if(memo.initialized&&memo.key==actor&&memo.expected_hands.right&&memo.release_epoch==key.owner_epoch)
            memo.release_acked=true;
}
bool npcr_wait_for_item(uint32_t actor,uint32_t gen,const kja_loadout& load) {
    if(!npcr_enabled||in.loading||in.scripted||in.gui||in.paused||!in.focus)return false;
    bool hold=false;
    const auto* state=npcr_rebind(actor,gen,load,hold);
    if(hold)return true;
    if(state) {
        const auto& memo=*state;
        const auto now=ms();
            const bool mode_matches=memo.pending==kja_npcr::Mode::ranged
                ?npcr_gun_shape(load):npcr_melee_class(load.right.weapon_class);
            if(memo.expected_hands.right&&memo.expected_hands==npcr_hands(load)&&mode_matches) {
                if(memo.sidearm==memo.expected_hands.right){
                    bool special=false;
                    uint32_t flags=0;
                    if(!npcr_sidearm_state(memo.sidearm,special,&flags)||!special||kja_npcr::droppable(flags))
                        return now>=memo.pending_at&&now-memo.pending_at<npcr_config.request_ms;
                }
                // The old JA entity is gone, and both expected physical hands are verified.
                if(memo.release_acked)owner.backoff.clear(actor);
                return false;
            }
            if(load.right.weapon_class==KJA_W_NONE&&now>=memo.last_at&&
                now-memo.last_at<npcr_config.request_ms+npcr_config.retry_ms)return true;
            if(memo.expected_hands.right&&now>=memo.pending_at&&now-memo.pending_at<npcr_config.request_ms)return true;
        }
    return false;
}


// Read KOTOR's active attack order when the peer has not yet named an opponent.
// The two fields are the existing Classic combat adapter's GetAttackTarget and
// attempted-target reads. A native order is never a substitute for a newer.
// explicitly reported target that has died, left the area or become friendly.
uint32_t npcr_native_opponent(uint32_t actor) const {
    const uintptr_t creature=nat::creature(actor);
    if(!creature)return KJA_ITEM_NONE;
    __try {
        for(const unsigned off:{0x548u,0x550u}) {
            const uint32_t candidate=nat::field<uint32_t>(creature,off);
            if(candidate && candidate!=actor && candidate!=KJA_ITEM_NONE && candidate!=nat::OBJECT_INVALID)
                return candidate;
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {}
    return KJA_ITEM_NONE;
}

bool npcr_fighting_target(int index,const nat::Facts& leader,uint32_t& target_id,kja_vec3& feet) const {
    const auto& grant=slot[index].grant;
    const auto& report=nm_peer.actors[index];
    const bool fresh=nm_cfg.enabled && nm_peer.host_epoch==out.host_epoch && nm_peer.area==area &&
        kja_npcmodes::fresh(nm_peer.qpc,now_qpc,freq) && report.id==grant.object_id &&
        report.epoch==grant.owner_epoch;
    const bool reported=fresh && report.target && report.target!=KJA_ITEM_NONE && report.target!=nat::OBJECT_INVALID;
    target_id=reported?report.target:npcr_native_opponent(grant.object_id);
    if(target_id==KJA_ITEM_NONE || target_id==grant.object_id || !nat::is_enemy(target_id,grant.object_id))return false;
    if(target_id==player) {
        feet=leader.feet;
        return leader.valid && leader.hp>0 && leader.area==area;
    }
    if(combat_context.host_epoch!=out.host_epoch || combat_context.area_id!=area)return false;
    const auto* entity=kja_npc_core::snapshot_entity(combat_context,target_id);
    if(!entity || !entity->generation || entity->hp<=0 || !kja_cb::valid(*entity))return false;
    nat::Facts facts{};
    if(!nat::facts(target_id,facts,false) || !facts.valid || facts.hp<=0 || facts.area!=area ||
       facts.dialog_owner!=DIALOG_NONE || facts.scripted_queue)return false;
    feet=facts.feet;
    return true;
}

void npcr_frame() {
    if(!npcr_enabled)return;
    const bool hold_old_foundry_route=k1_campaign()&&!npcr_k1_foundry&&!_stricmp(module,"kja_foundry");
    if(out.host_epoch!=npcr_host) {
        npcr_host=out.host_epoch;
        for(auto& why:npcr_why)why=0;
        equipped_grip_refresh=0;equipped_grip_group={};
    }
    if(!live()||!s.takeover||!in.requested||!in.action||in.loading||in.scripted||in.paused||in.gui||!in.focus||
       !peer_fresh||faulted||nat::faulted||GetCurrentThreadId()!=thread)return;
    if(!npcr_scope&&strcmp(module,"plcaa")&&strcmp(module,"kja_foundry"))return;
    nat::Facts target{};
    if(!nat::facts(player,target,false)||!target.valid||target.area!=area||target.hp<=0)return;
    if(equipped_grip_aim!=NONE && ms()>=equipped_grip_refresh){
        equipped_grip_refresh=ms()+120;
        const auto* entity=snapshot_entity(combat_context,equipped_grip_aim);
        equipped_grip_group=entity?grip_rank(equipped_grip_spell,{entity->object_id,entity->generation},target):GripGroup{};
    }
    for(int i=0;i<int(KJA_NPC_SLOTS);++i) {
        auto& r=slot[i];const auto g=r.grant;
        if(owner.slot[i].state!=KJA_NPC_OWNED||!r.active_echo||kja_companion::ally(g)||
           kja_eai05::tagged(g)||(g.flags&(KJA_NPC_G_TRANSFORM_ONLY|kja_eai05::Stationary))||
           r.status.object_id!=g.object_id||r.status.generation!=g.generation||r.status.owner_epoch!=g.owner_epoch)continue;
        // One "skip" line per actor per new reason while the player is inside the switch distance.
        const bool close_in=std::hypot(r.feet.x-target.feet.x,r.feet.y-target.feet.y)<=npcr_config.enter_m;
        auto skip=[&](uint8_t why,const char* text){
            if(!close_in)return;
            if(npcr_why[i]!=why&&log)log("NPCRANGE01 skip slot=%d id=%08x why=%s",i,g.object_id,text);
            npcr_why[i]=why;};
        if(equipped_grip_group.contains({g.object_id,g.generation})){
            skip(10,"grip_equipment");continue;
        }
        if(r.cast.active||nm_windup(i)||kja_stun::held(r.effects.mask)||
           (r.effects.mask&KJA_NPC_E_KNOCKDOWN)||!(r.status.flags&KJA_NPC_S_GROUND)){skip(1,"busy");continue;}
        char tag[32]{};kja_companion_native::tag(g.object_id,tag);
        if (storygear60_authored(module, tag)) continue; // Authored hand draw stays with the encounter.
        if(!npcr_scope){if(_stricmp(tag,"KJA_AT_OWNED")){skip(2,"tag");continue;}}
        else if(!humanoid_body(g.object_id)){skip(3,"not_humanoid");continue;}
        if(!nat::is_enemy(g.object_id,player)){skip(4,"not_enemy");continue;}
        kja_loadout current{};
        if(!nat::loadout(g.object_id,current)||current.right.object_id!=g.right.object_id||
           current.left.object_id!=g.left.object_id){skip(5,"loadout_changing");continue;}

        const bool pack=boba162Equipped(g.object_id,area);
        const auto pack_status=pack?kja_calo_host::jetStatus(unsigned(i),g):0u;
        const auto flight_request=jetstate241::equipRequest(pack_status,pack);
        const auto jet_want=flight_request==jetstate241::Draw::blade?kja_npcr::Mode::melee:
            flight_request==jetstate241::Draw::guns?kja_npcr::Mode::ranged:kja_npcr::Mode::none;
        if (pack_status&jetstate241::attackLock)continue;
        if(meleegrant13s){
            uint32_t cls13s[8]{};const int n13s=nat::classes(g.object_id,cls13s,8);bool force13s=false;
            for(int c13s=0;c13s<n13s;++c13s)if(cls13s[c13s]==3u||cls13s[c13s]==4u||cls13s[c13s]==5u||cls13s[c13s]==11u||cls13s[c13s]==12u||cls13s[c13s]==13u||cls13s[c13s]==14u||cls13s[c13s]==15u||cls13s[c13s]==16u||cls13s[c13s]==17u)force13s=true;
            if(n13s<=0||force13s){skip(8,"meleegrant13s_force_or_class_unknown");continue;}
        }
        kja_npcr::Mode mode=kja_blaster::ranged(current.right.weapon_class)?kja_npcr::Mode::ranged:
            (current.right.weapon_class==KJA_W_MELEE||(meleegrant13s&&current.right.weapon_class==KJA_W_MELEE_STAFF))?kja_npcr::Mode::melee:kja_npcr::Mode::none;
        kja_npcr::Key key{area,g.object_id,g.generation,out.host_epoch};
        int index=-1,empty=-1;
        for(int j=0;j<64;++j) {
            if(npcr_memo[j].initialized&&npcr_memo[j].key==key){index=j;break;}
            const auto& entry=npcr_memo[j];
            if(empty<0&&(!entry.initialized||(!entry.original_guns.right&&ms()>entry.last_at+15000)
                ||(entry.original_guns.right&&ms()>entry.last_at+15000&&nat::creature(entry.key.actor)!=entry.native_actor)))empty=j;
        }
        const bool tracked_guns=index>=0&&npcr_memo[index].original_guns.right;
        if(pack&&!tracked_guns&&jet_want==kja_npcr::Mode::none){skip(9,"jet_loadout_no_current_request");continue;}
        const bool boss57=melee57_boss&&!pack&&(g.flags&KJA_NPC_G_BOSS)&&npcr_gun_shape(current);
        const bool carry_policy=npcr_scope&&(pack||!(g.flags&KJA_NPC_G_BOSS)||boss57)
            &&!kja_e07::machine(g)&&!kja_d13::tagged(g.reserved[2])&&!kja_companion_native::member(g.object_id);
        // A blade in hand and a gun in its own pack (KOTOR draws it beyond 3 m): managed like a shooter.
        const uint32_t owngun57_item=owngun57_on&&carry_policy&&!pack&&!tracked_guns&&mode==kja_npcr::Mode::melee
            ?owngun57_lookup(i,g.object_id,g.generation):0u;
        const bool carried_guns=carry_policy&&(tracked_guns||npcr_gun_shape(current)||owngun57_item);
        if(boss57&&carry_policy&&melee57_seen[i]!=g.object_id){melee57_seen[i]=g.object_id;
            if(log)log("MELEE57 boss_gunner id=%08x gen=%u distance=%.2f",g.object_id,g.generation,
                double(std::hypot(r.feet.x-target.feet.x,r.feet.y-target.feet.y)));}
        uint32_t opponent=player;
        auto opponent_feet=target.feet;
        if(carried_guns && !npcr_fighting_target(i,target,opponent,opponent_feet))continue;
        if(hold_old_foundry_route&&!carried_guns)continue;
        if(mode==kja_npcr::Mode::none){
            if(tracked_guns){skip(11,"weapon_switch_unconfirmed");continue;}
            if(npcr_scope)continue;
            // unarmed and fight me with their fists"). Seen in his session: melee request, ranged request 3 s later, then
            // profile=brawler and "skip why=weapon_class" for the rest of the fight: the draw of the second switch was lost and
            // nothing asked again. An actor that this code has switched before and whose hand is now empty is armed again: the
            // near script (blade) inside the middle distance, the far script (gun from the pack, blade when there is none)
            // beyond it; one request per retry interval until a weapon is read back. Actors never switched here (unarmed by
            // design: Echani duels, beasts) are left alone.

            const int at=index;
            if(at<0||!npcr_memo[at].requests||current.right.weapon_class!=KJA_W_NONE){skip(6,"weapon_class");continue;}
            auto& lost=npcr_memo[at];const uint64_t now=ms();lost.last_at=now;
            if(now<lost.retry_at||(lost.pending!=kja_npcr::Mode::none&&now-lost.pending_at<npcr_config.request_ms))continue;
            kja_testkit_native::Vm vm{};
            if(kja_testkit_native::open(vm)!=kja_testkit_native::Open::ok){skip(7,"vm_busy");continue;}
            const float dist=std::hypot(r.feet.x-target.feet.x,r.feet.y-target.feet.y);
            const auto want=dist<=.5f*(npcr_config.enter_m+npcr_config.leave_m)?kja_npcr::Mode::melee:kja_npcr::Mode::ranged;
            lost.pending=want;lost.pending_at=now;lost.actual=want;lost.retry_at=now+npcr_config.retry_ms;++lost.requests;
            release(i,KJA_NPC_R_LOADOUT);
            const bool queued=npcr_script(vm,g.object_id,want,meleegrant13s);npcr_why[i]=0;
            if(log)log("NPCRANGE01 rearm id=%08x mode=%s distance=%.2f queued=%d (empty hand after a switch)",g.object_id,
                want==kja_npcr::Mode::melee?"melee":"ranged",double(dist),int(queued));
            continue;
        }
        if(index<0)index=empty;if(index<0)continue;
        auto& memo=npcr_memo[index];
        const float x=r.feet.x-opponent_feet.x,y=r.feet.y-opponent_feet.y;
        kja_npcr::In input{key,ms(),mode,std::hypot(x,y),r.feet.z-opponent_feet.z,true,false,
            mode==kja_npcr::Mode::melee&&bool(r.status.flags&(KJA_NPC_S_ATTACKING|KJA_NPC_S_TORSO_BUSY)),
            npcr_hands(current),pack,jet_want};
        input.own_gun=owngun57_item;
        kja_testkit_native::Vm vm{};
        if(kja_testkit_native::open(vm)!=kja_testkit_native::Open::ok){skip(7,"vm_busy");continue;}
        auto proposed=memo;
        const auto want=kja_npcr::step(npcr_config,input,proposed);
        if(owngun57_item&&!(memo.initialized&&memo.key==key)&&proposed.initialized&&proposed.key==key&&log)
            log("OWNGUN57 start id=%08x gen=%u epoch=%u gun=%08x blade=%08x distance=%.2f",g.object_id,g.generation,g.owner_epoch,
                owngun57_item,current.right.object_id,double(input.distance_m));
        if(log&&memo.expected_hands.right&&proposed.confirmed>memo.confirmed)
            log("HUMANOIDDRAW228 confirmed id=%08x gen=%u epoch=%u right=%08x left=%08x class=%u",
                g.object_id,g.generation,g.owner_epoch,current.right.object_id,current.left.object_id,current.right.weapon_class);
        if(want==kja_npcr::Mode::none){memo=proposed;continue;}
        if(carried_guns) {
            nat::Facts actor{};
            const auto identity=nat::creature(g.object_id);
            if(!identity||identity!=r.identity02||!k1boss_killable(identity,hangar355(g.object_id))||
                !nat::facts(g.object_id,actor,false)||!actor.valid||actor.area!=area||actor.hp<=0||!actor.commandable||
                actor.dialog_owner!=DIALOG_NONE||actor.scripted_queue||!scene_actor_allowed02(g.object_id,actor))continue;
            const bool close=want==kja_npcr::Mode::melee;
            const auto old_hands=npcr_hands(current);
            const auto original=close?old_hands:memo.original_guns;
            if(!npcr_carries(vm,g.object_id,original.right)
                ||(original.left&&!npcr_carries(vm,g.object_id,original.left))){
                skip(13,"original_blaster_pair_not_owned");
                memo.retry_at=input.now+npcr_config.retry_ms;
                continue;
            }
            kja_npcr::Hands wanted=original;
            if(close){
                uint32_t blade=0;
                const auto inventory=npcr_find_blade(vm,g.object_id,blade,pack);
                bool qualified=false;
                if(inventory==CloseInventory::absent&&!pack)
                    blade=npcr_create_sidearm(vm,g.object_id);
                else if(inventory==CloseInventory::absent&&jet_want==kja_npcr::Mode::melee&&npcr_sidearm_installed){
                    qualified=npcr_proficiency(vm,g.object_id);
                    if(qualified){
                        const auto created=npcr_create_sidearm(vm,g.object_id);
                        // Apply the pack's vibro and Plot rules to the newly carried item too.
                        if(created&&(npcr_find_blade(vm,g.object_id,blade,true)!=CloseInventory::blade||blade!=created))
                            blade=0;
                    }
                }
                bool special=false;
                uint32_t flags=0;
                if(!blade||!npcr_sidearm_state(blade,special,&flags)||(special&&kja_npcr::droppable(flags))
                    ||(!qualified&&!npcr_proficiency(vm,g.object_id))){
                    skip(12,"no_qualified_melee");
                    memo.retry_at=input.now+npcr_config.retry_ms;
                    continue;
                }
                wanted={blade,0};
                proposed.sidearm=special?blade:0;
            }
            proposed.original_guns=original;
            proposed.native_actor=identity;
            proposed.visit=npcr_visit;
            proposed.expected_hands=wanted;
            proposed.release_acked=false;
            release(i,KJA_NPC_R_LOADOUT);
            proposed.release_epoch=owner.slot[i].owner_epoch;
            memo=proposed;
            const bool stowed=!close||!old_hands.left||
                npcr_equip_by_item(vm,old_hands.left,CloseEquip::stow_left);
            const bool right=stowed&&npcr_equip_by_item(vm,wanted.right,CloseEquip::right);
            const bool left=!wanted.left||(right&&npcr_equip_by_item(vm,wanted.left,CloseEquip::left));
            npcr_why[i]=0;
            if(pack&&log)log("JETSTATE241 native_equip id=%08x gen=%u epoch=%u target=%08x status=%08x right=%08x left=%08x original_right=%08x original_left=%08x",
                g.object_id,g.generation,g.owner_epoch,opponent,pack_status,wanted.right,wanted.left,original.right,original.left);
            if(log)log("HUMANOIDDRAW228 request id=%08x gen=%u from_epoch=%u right=%08x left=%08x original_right=%08x original_left=%08x target=%08x distance=%.2f actions=%d/%d/%d",
                g.object_id,g.generation,g.owner_epoch,wanted.right,wanted.left,original.right,original.left,
                opponent,double(input.distance_m),int(stowed),int(right),int(left));
            continue;
        }
        if(npcr_scope||pack)continue;
        memo=proposed;
        // Release the outgoing ownership BEFORE a real K2 equipment action.
        // Normal item readback/profile selection regrants the resulting loadout.
        // This runs before out.grants is copied: no stale gun grant is published.
        release(i,KJA_NPC_R_LOADOUT);
        const bool queued=npcr_script(vm,g.object_id,want,meleegrant13s);npcr_why[i]=0;
        if(log)log("NPCRANGE01 request id=%08x mode=%s distance=%.2f queued=%d confirmation=pending",g.object_id,
            want==kja_npcr::Mode::melee?"melee":"ranged",double(input.distance_m),int(queued));
    }
}

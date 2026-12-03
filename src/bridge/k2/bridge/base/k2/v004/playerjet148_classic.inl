// Included inside kja_bhabil_classic. The existing native item queue owns the
// cast and animation. Only a witnessed commit can produce a new item effect.
struct PlayerJetCast {
    uintptr_t source=0, action=0, victim=0;
    uint32_t actor=0, target=0, area=0, epoch=0, item=0, ability=0;
    bool paid=false, cancelled=false;
};
PlayerJetCast playerJetCast{};
bool playerJetDispatching=false;
uint64_t playerJetRecoverAt=0;
uint32_t playerJetRecoveryActor=0, playerJetRecoveryEpoch=0;

unsigned playerJetAbility(uintptr_t source,uint32_t item,uint32_t property=0) {
    auto& rt=kja_enemy::runtime;
    const auto inventory=field<uintptr_t>(source,0x1150);
    const auto stats=field<uintptr_t>(source,0x1198);
    if (!inventory || !stats) return 0;
    for (DWORD slot : {1024ul,128ul,256ul}) {
        const auto worn=rt.hk47_slot(source,slot);
        if (!worn || field<uint32_t>(worn,0x14)!=item) continue;
        DWORD rejected=0;
        const auto ability=bhgear02_host::readSlot(inventory,stats,slot,rejected,true);
        if (!ability) return rejected ? 6u : 0u;
        if (ability==1 && companionkit181::forbid_flight(field<uint32_t>(source,4))) return 6u;
        if (property && !(bhgear02_host::allInOne355(worn) && int(property)==bhgear02_host::wristProperty355(worn,bhwire::Flame))) return 0; // WRISTALL355
        const auto prop=rt.ek04_item_property(worn,int(property));
        const auto row=prop && field<uint16_t>(prop,0)==10 ?
            kja_item_native::row(field<uint16_t>(prop,2)) : 0;
        return row && kja_item_native::script_is(row,"kja_bhselect") ? (property ? unsigned(bhwire::Flame) : ability) : 6u;
    }
    return 0;
}

// WRIST355: the gear sits on the personal bar (K2 never lists worn gear against a target), so without a current attack
// target it takes the nearest enemy in sight and in range.
uint32_t nearest355(uint32_t id,uintptr_t source,const nat::Facts& from,unsigned ability) {
    const auto a=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(source);
    if (!a) return 0;
    const int count=field<int>(a,0x198);
    const auto ids=field<uintptr_t>(a,0x194);
    if (!ids || count<=0 || count>65536) return 0;
    uint32_t best=0; float bestDistance=1e30f;
    for (int i=0;i<count;++i) {
        const auto other=field<uint32_t>(ids,4u*unsigned(i));
        const auto victim=other && other!=id ? nat::creature(other) : 0;
        nat::Facts to{};
        if (!victim || !nat::is_enemy(other,id) || !safe(other,to)) continue;
        const float distance=policy::distance2(to.feet.x-from.feet.x,to.feet.y-from.feet.y,to.feet.z-from.feet.z);
        if (distance<bestDistance && target_ok(id,other,victim,from,ability)) { best=other; bestDistance=distance; }
    }
    return best;
}

int playerJetClassic(uintptr_t source,uintptr_t action,uint32_t id,uint32_t item,uint32_t property) {
    if (property>1 || !kja_item_runtime::original) return -1;
    auto& cast=playerJetCast;
    const bool owned=cast.source==source && cast.action==action && cast.actor==id && cast.item==item;
    if (!nativeClassicSelected() && !owned) return -1;
    if (id!=player && !owned) return -1;
    const auto ability=playerJetAbility(source,item,property);
    if ((!ability || ability==1) && !owned) return -1;
    if (nativeClassicPaused()) return 1;
    if (owned && cast.paid) {
        const int result=kja_item_runtime::original(source,action);
        if (result!=1 && result!=4) cast={};
        return result;
    }
    if (playerJetDispatching) return 1;

    const auto epoch=module_rt.epoch;
    const auto now=classicNow();
    nat::Facts from{};
    const bool active=ability>=2 && ability<=5 && nativeClassicRunning() && !fault && id==player &&
        nat::creature(id)==source && epoch && kja_script::reason(kja_script::read(),true)==KJA_SCRIPT_NONE &&
        nat::facts(id,from,false) && from.area==area && from.hp>0 &&
        kja_vert::finite(from.feet) &&
        !(kja_enemy::runtime.read_effects(source)&(kja_stun::hold_bits|KJA_NPC_E_KNOCKDOWN));
    if (!active || (owned && (cast.cancelled || cast.area!=area || cast.epoch!=epoch || cast.ability!=ability))) {
        if (owned) {
            const policy::Cast cleanup{};
            abort_owned(source,cleanup);
            cast={};
        }
        return 3;
    }
    if (!owned) {
        if (playerJetRecoveryActor==id && playerJetRecoveryEpoch==epoch && now<playerJetRecoverAt)
            return 3;
        uint32_t target=0;
        uintptr_t victim=0;
        if (ability!=1) {
            target=field<uint32_t>(source,0x548);
            const auto queued=field<uint32_t>(action,0x44);
            if (queued && queued!=id && queued!=policy::invalid) target=queued;
            else if (!target || target==id || target==policy::invalid) target=field<uint32_t>(source,0x550);
            victim=nat::creature(target);
            if (!target_ok(id,target,victim,from,ability)) {
                target=nearest355(id,source,from,ability);
                victim=target ? nat::creature(target) : 0;
                if (!target) {
                    log("WRIST355 classic no target actor=%08x ability=%u",id,ability);
                    return 3;
                }
            }
        }
        cast={source,action,victim,id,target,area,epoch,item,ability,false};
    }
    if (!cast.paid && ability!=1 &&
        (nat::creature(cast.target)!=cast.victim || !target_ok(id,cast.target,cast.victim,from,ability))) {
        const policy::Cast cleanup{};
        abort_owned(source,cleanup);
        cast={};
        return 3;
    }
    auto& rt=kja_enemy::runtime;
    uintptr_t round=0,afterRound=0;
    const auto before=rt.hk47_cast_count(source,round);
    const auto wrist=rt.hk47_slot(source,ability==policy::flame?0x80u:0x100u);
    const auto left=ability==policy::hook?rt.hk47_slot(source,0x80u):0;
    const auto tool=left && field<uint32_t>(left,0x14)==item ? left : wrist;
    const auto prop=tool && field<uint32_t>(tool,0x14)==item ? rt.ek04_item_property(tool,0) : 0;
    if (!prop) return 3;
    const kja_e08::Item device{item,property,field<uint16_t>(prop,2),true};
    const bool finite=field<uint16_t>(prop,6)==6u;
    uint16_t charges=0;
    // WRIST355 (director: "The ability method might be more fun"): in Classic the gear never runs dry; it has a cooldown instead.
    const bool ability355=finite && (ability==policy::flame || ability==policy::rocket);
    auto& charges355=*reinterpret_cast<int*>(tool+0x298);
    if (ability355 && charges355==0) charges355=1;
    if (finite && (!rt.hk_flame_uses(device,charges) || !charges)) {
        const policy::Cast cleanup{};
        abort_owned(source,cleanup);
        cast={};
        return 3;
    }
    playerJetDispatching=true;
    int result=3;
    __try { result=kja_item_runtime::original(source,action); }
    __finally { playerJetDispatching=false; }
    if (!cast.paid && round && nat::creature(id)==source &&
        rt.hk47_cast_count(source,afterRound)==before+1u && round==afterRound) {
        cast.paid=true;
        playerJetRecoveryActor=id;
        playerJetRecoveryEpoch=epoch;
        playerJetRecoverAt=now+(ability==policy::rocket?10000:ability==policy::flame?6000:3000);
        using namespace calokit01_native;
        const auto move=ability==2?Grapnel:ability==3?Flame:ability==4?Bolt:Rocket;
        bool effect=false;
        uint16_t leftAfter=charges;
        const bool readAfter=finite && rt.hk_flame_uses(device,leftAfter);
        const bool once=playergear256::paid(true,before,before+1u,finite,charges,readAfter,leftAfter);
        if (ability355 && readAfter && leftAfter+1u==charges && charges355==int(leftAfter)) ++charges355;
        log("PLAYERGEAR256 charge mode=classic actor=%08x area=%08x epoch=%u item=%08x ability=%u cast=%u finite=%d before=%u after=%u observed=%d paid=%d",
            id,area,epoch,item,ability,before+1u,int(finite),unsigned(charges),unsigned(leftAfter),int(readAfter),int(once));
        if (once && nat::creature(cast.target)==cast.victim &&
            target_ok(id,cast.target,cast.victim,from,ability)) {
            bool pull=false;
            effect=nativeImpact(id,cast.target,area,move,false,&pull,before+1u,true,ability==4?1u:0u);
            if (effect && ability==policy::bolt) {
                const policy::Cast receipt{id,cast.target,item,property,device.spell,now,ability};
                classic_burst(receipt,source,cast.victim,before+1u,from.hp);
            }
            if (pull) {
                const policy::Cast receipt{id,cast.target,item,property,0,now,ability};
                classic_pull(receipt,source,cast.victim,before+1u);
            }
        }
        log("PLAYERJET148 classic actor=%08x item=%08x ability=%u cast=%u target=%08x effect=%d",
            id,item,ability,before+1u,cast.target,int(effect));
    }
    if (result!=1 && result!=4) cast={};
    return result;
}

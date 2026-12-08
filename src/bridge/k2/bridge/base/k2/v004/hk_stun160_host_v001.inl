// Included inside the keyed HK sideband owner on the pinned K2 game thread.
bool hk160StunItem(kja_enemy::Runtime& rt,uint32_t actor,kja_e08::Item& selected,uint16_t& uses,
                   const kja_e08::Item* expected=nullptr) {
    const auto creature=nat::creature(actor);
    if (!creature) return false;
    kja_e08::Item items[32]{};
    const int count=kja_e08_native::equipped(creature,items);
    for (int i=0;i<count;++i) {
        const auto& item=items[i];
        if (item.spell!=116 && item.spell!=117) continue;
        if (expected && (item.item!=expected->item || item.property!=expected->property || item.spell!=expected->spell))
            continue;
        const kja_enemykit04::Item device{"hc161_hkutil",76,item.spell};
        if (rt.ek04_binding(item.item,device,"k_sup_droid") && rt.hk_flame_uses(item,uses) && uses) {
            selected=item;
            return true;
        }
    }
    return false;
}

// An HKAI01 HK with no equipped stun device uses a built-in projector (spell 116, no item, no charges).
bool hkstun57Builtin(kja_enemy::Runtime& rt,uint32_t actor,kja_e08::Item& selected) {
    if (!rt.hkstun57_on || !actor || !nat::creature(actor) || kja_companion_native::member(actor)) return false;
    selected={};
    selected.spell=116;
    selected.usable=true;
    return true;
}
inline bool hkstun57Is(const kja_e08::Item& item) { return item.item==kja_e08::None && item.spell==116 && item.usable; }

namespace hk160vm = kja_testkit_native;
bool hk160VmReady(hk160vm::Vm& vm) {
    using namespace hk160vm;
    if (open(vm)!=Open::ok) return false;
    __try {
        const auto table=reinterpret_cast<const uintptr_t*>(vm.table);
        return depth(vm)==0 && table[220]==0x66d780 && table[110]>=0x401000 && table[110]<0x900000 &&
            table[161]>=0x401000 && table[161]<0x900000 && table[207]>=0x401000 && table[207]<0x900000 &&
            memcmp(reinterpret_cast<const void*>(0x6fda00),"\x55\x8b\xec\x51\x89\x4d\xfc\x51",8)==0;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}

bool hk160StunEffect(const hk160vm::Vm& vm,uint32_t actor,uint32_t target,int dc,int& saved,bool& applied,float seconds=huntertactics160::stunSeconds) {
    using namespace hk160vm;
    using PushFloat=int(__thiscall*)(uintptr_t,float);
    using PopInt=int(__thiscall*)(uintptr_t,int*);
    const auto pushFloat=reinterpret_cast<PushFloat>(0x6fda00);
    uint32_t oldMode=0,oldSelf=0;
    bool staged=false,ok=false;
    __try {
        oldMode=at<uint32_t>(vm.cmds,4);
        oldSelf=at<uint32_t>(vm.cmds,8);
        staged=true;
        at<uint32_t>(vm.cmds,4)=1;
        at<uint32_t>(vm.cmds,8)=actor;
        // Retail Will save versus mind-affecting, then the native hand beam.
        ok=push_object(vm,actor) && push_int(vm,10) && push_int(vm,dc) && push_object(vm,target) &&
           run(vm,110,4)>=0 && reinterpret_cast<PopInt>(0x6fd9a0)(vm.vm,&saved) && saved>=0 && saved<=2 &&
           pushFloat(vm.vm,1.f) && push_object(vm,target) && push_int(vm,0) && push_int(vm,0) &&
           push_object(vm,actor) && push_int(vm,2052) && run(vm,207,4)>=0 &&
           push_int(vm,1) && run(vm,220,4)>=0;
        if (ok && !saved && nat::creature(target)) {
            ok=pushFloat(vm.vm,seconds) && push_object(vm,target) && run(vm,161,0)>=0 &&
                push_int(vm,1) && run(vm,220,4)>=0;
            const auto victim=nat::creature(target);
            applied=ok && hk181StatusStunned(victim);
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) { ok=false; }
    __try {
        if (staged) {
            at<uint32_t>(vm.cmds,4)=oldMode;
            at<uint32_t>(vm.cmds,8)=oldSelf;
        }
        restore(vm,0);
        return ok && depth(vm)==0;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}

bool hk160StunPay(kja_enemy::Runtime& rt,uint32_t actor,uint32_t target,const kja_e08::Item& item,
                  uint16_t& before,uint16_t& after) {
    kja_e08::Item equipped{};
    if (!hk160StunItem(rt,actor,equipped,before,&item)) return false;
    __try {
        kja_item_native::consume({actor,rt.area,item.item,item.property,item.spell,target,{}});
        return rt.hk_flame_uses(item,after) && after+1==before;
    } __except(EXCEPTION_EXECUTE_HANDLER) { nat::fail("HUNTERTACTICS160 stun debit"); return false; }
}

void hk160Stun(kja_enemy::Runtime& rt,unsigned i,HkAttackLease& lease,const kja_calo::Status& peer,uint64_t now) {
    const auto& g=rt.slot[i].grant;
    const hkreal148::Target target{peer.kitTarget,peer.kitTargetGen};
    kja_e08::Context context{};
    const auto source=nat::creature(g.object_id);
    if (peer.kitAttack!=kja_calo::Stun || !source || nat::queued(source,0x2e) ||
        !hk181LiveTarget(rt,g,target) || !rt.scene_actor_allowed02(g.object_id) ||
        !rt.device_context08(g.object_id,target.id,nullptr,context) || context.target_held ||
        !hktactic181::stunRange(context.range)) {
        lease.stun.retire();
        return;
    }
    if (!lease.stun.matches(peer.kitTell,target)) {
        lease.stun.retire();
        uint16_t uses=0;
        if (now<lease.nextStun || !hkreal148::newer(peer.kitTell,lease.stun.retired) ||
            !(hk160StunItem(rt,g.object_id,lease.stunItem,uses)||hkstun57Builtin(rt,g.object_id,lease.stunItem)) ||
            !sound("k18_click",rt.slot[i].feet) ||
            !hk148Clip(rt,i,kja_hkai01::Clip::launcher,700)) return;
        rt.slot[i].native_firing=true;
        lease.stun.begin(peer.kitTell,target,0);
        lease.stunAt=now;
        log("HUNTERTACTICS160 stun_armed host=%u id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u spell=%u",
            lease.key.host,g.object_id,g.generation,g.owner_epoch,peer.kitTell,target.id,target.generation,lease.stunItem.spell);
        return;
    }
    hk160vm::Vm vm{};
    if (peer.cue!=peer.kitTell || !kja_bhkitbeta::mountedFresh(peer.qpc,kja::now(),kja::frequency()) ||
        now<lease.stunAt+hkreal148::flame_tell_ms || !hk160VmReady(vm) ||
        !lease.stun.release(peer.kitTell,target)) return;
    uint16_t before=0,after=0;
    const bool builtin57=hkstun57Is(lease.stunItem); // The built-in projector has nothing to debit
    if (!builtin57 && !hk160StunPay(rt,g.object_id,target.id,lease.stunItem,before,after)) return;
    lease.nextStun=now+(builtin57?uint64_t(rt.hkstun57_rearm_ms):uint64_t(huntertactics160::stunRearmMs));
    if (builtin57) log("HKSTUN57 builtin_stun id=%08x gen=%u target=%08x tgen=%u cue=%u rearm_ms=%d",
        g.object_id,g.generation,target.id,target.generation,peer.kitTell,rt.hkstun57_rearm_ms);
    int saved=-1;
    bool applied=false;
    const auto prior=hk181EffectSerial(target.id,g.object_id);
    const bool resolved=hk160StunEffect(vm,g.object_id,target.id,lease.stunItem.spell==116?15:20,saved,applied);
    lease.stunDone=peer.kitTell;
    const auto effect=resolved && applied ? hk181EffectSerial(target.id,g.object_id) : 0;
    lease.stunEffect=effect && effect!=prior ? effect : 0;
    if (lease.stunEffect) {
        lease.stunApplied=peer.kitTell;
        lease.stunVictim=target;
        log("HKSTUN235 own_stun actor=%08x target=%08x tgen=%u cue=%u serial=%016llx",
            g.object_id,target.id,target.generation,peer.kitTell,lease.stunEffect);
    }
    log("HKTACTIC181 stun host=%u area=%08x id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u will=%d applied=%d",
        lease.key.host,rt.area,g.object_id,g.generation,g.owner_epoch,peer.kitTell,target.id,target.generation,
        saved,int(resolved&&applied));
    if(resolved)rt.device_cue53(g.object_id,target.id,lease.stunItem.spell);
    log("HUNTERTACTICS160 stun_commit host=%u id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u item=%08x before=%u after=%u will=%d cap_ms=1250 applied=%d resolved=%d damage=0",
        lease.key.host,g.object_id,g.generation,g.owner_epoch,peer.kitTell,target.id,target.generation,
        lease.stunItem.item,unsigned(before),unsigned(after),saved,int(applied),int(resolved));
}

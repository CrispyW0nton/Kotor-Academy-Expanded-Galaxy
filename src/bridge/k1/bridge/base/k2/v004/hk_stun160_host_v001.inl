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
            applied=ok && victim && kja_stun::held(kja_enemy::runtime.read_effects(victim));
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
        !hk148Target(rt,target) || !rt.scene_actor_allowed02(g.object_id) ||
        !rt.device_context08(g.object_id,target.id,nullptr,context) || context.target_held ||
        !huntertactics160::stunRange(context.range)) {
        lease.stun.retire();
        return;
    }
    if (!lease.stun.matches(peer.kitTell,target)) {
        lease.stun.retire();
        uint16_t uses=0;
        if (now<lease.nextStun || !hkreal148::newer(peer.kitTell,lease.stun.retired) ||
            !hk160StunItem(rt,g.object_id,lease.stunItem,uses) ||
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
    if (!hk160StunPay(rt,g.object_id,target.id,lease.stunItem,before,after)) return;
    lease.nextStun=now+huntertactics160::stunRearmMs;
    int saved=-1;
    bool applied=false;
    const bool resolved=hk160StunEffect(vm,g.object_id,target.id,lease.stunItem.spell==116?15:20,saved,applied);
    lease.stunDone=peer.kitTell;
    if(resolved)rt.device_cue53(g.object_id,target.id,lease.stunItem.spell);
    log("HUNTERTACTICS160 stun_commit host=%u id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u item=%08x before=%u after=%u will=%d cap_ms=1250 applied=%d resolved=%d damage=0",
        lease.key.host,g.object_id,g.generation,g.owner_epoch,peer.kitTell,target.id,target.generation,
        lease.stunItem.item,unsigned(before),unsigned(after),saved,int(applied),int(resolved));
}

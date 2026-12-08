// Included by the K2 game-thread Calo sideband owner, after the native sink.
#include "huntertactics160_policy_v001.h"
struct HkAttackLease {
    kja_calo::Key key{};
    hkreal148::Tell flame{}, wrist{}, stun{};
    kja_e08::Item stunItem{};
    uint64_t nextStun=0,stunAt=0;
    uint32_t stunDone=0;
    bool stunAvailable=false;
    hkreal148::Tell bolt57{};
    kja_e08::Item boltItem57{};
    uint64_t nextBolt57=0,boltAt57=0;
    uint32_t boltDone57=0,boltPaid57=0,boltPulses57=0;
    hkreal148::Target boltVictim57{};
    bool boltAvailable57=false;
    kja_e08::Item flameItem{};
    kja_forcefix06::RocketPermit catchPermit{};
    hkreal148::Target paidTarget{};
    uint64_t checkAt = 0, nextFlame = 0, nextWrist = 0, nextShield = 0, paidAt = 0;
    uint64_t flameOutAt = 0;
    uint32_t wristItem = 0, paid = 0, terminal = 0, flameDone = 0;
    uint32_t flameAuditCue=0;
    const char* flameAuditReason=nullptr;
    bool flameAvailable = false, wristAvailable = false, wristShown = false;

    void interrupt() {
        flame.retire();
        wrist.retire();
        stun.retire();
        stunDone=0;
        bolt57.retire(); boltDone57=boltPaid57=boltPulses57=0;
        catchPermit.retire();
        paid = flameDone = 0;
        flameOutAt = 0;
    }
};

HkAttackLease hkRockets[kja_calo::Slots];
uint32_t hkAttackArea = 0;

bool hk148Target(kja_enemy::Runtime& rt, hkreal148::Target target) {
    if (target.id == rt.player) return target.generation == 0 && rt.scene_actor_allowed02(target.id);
    for (unsigned j = 0; j < rt.combat_context.entity_count && j < KJA_CB_ENTITIES; ++j) {
        const auto& row = rt.combat_context.entities[j];
        if (row.object_id == target.id && row.generation == target.generation &&
            kja_cb::valid(row) && row.hp > 0)
            return rt.scene_actor_allowed02(target.id);
    }
    return false;
}

bool hk148Safe(kja_enemy::Runtime& rt, unsigned i, hkreal148::Target target, bool rocket) {
    const uint32_t actor = rt.slot[i].grant.object_id;
    const auto source = nat::creature(actor);
    nat::Facts facts{}, victim{};
    kja_e08::Context context{};
    if (!source || !nat::facts(actor, facts, false) || !rt.scene_actor_allowed02(actor, facts) ||
        nat::queued(source, 0x2e) || !hk148Target(rt, target) ||
        !rt.device_context08(actor, target.id, nullptr, context)) return false;
    if (!rocket) return rt.ek04_hk_clear(actor, target.id, true);
    return kja_hkai01::rocket_range(context.range) && nat::facts(target.id, victim, false) &&
        rt.nm_friends(actor, target.id, victim.feet);
}

bool hk148Clip(kja_enemy::Runtime& rt, unsigned i, kja_hkai01::Clip clip, unsigned duration = 0) {
    const auto& s = rt.slot[i];
    const auto serverActor=nat::creature(s.grant.object_id);
    const auto clientActor=serverActor ? nat::client_creature(serverActor) : 0;
    return clientActor && s.gob && nat::gob_of(clientActor)==s.gob &&
        rt.hkai01_play(i, s.gob, clip, duration);
}

#include "hk_stun160_host_v001.inl"

// The HK utility's wrist blaster (spell 333) in JKA mode (patch_hkbolt57j_v001 docstring).
bool hk57BoltItem(kja_enemy::Runtime& rt,uint32_t actor,kja_e08::Item& selected,uint16_t& uses,const kja_e08::Item* expected=nullptr) {
    const auto creature=nat::creature(actor);
    if (!creature) return false;
    kja_e08::Item items[32]{};
    const int count=kja_e08_native::equipped(creature,items);
    for (int k=0;k<count;++k) {
        const auto& item=items[k];
        if (item.spell!=333) continue;
        if (expected && (item.item!=expected->item || item.property!=expected->property)) continue;
        if (rt.hk_flame_uses(item,uses) && uses) { selected=item; return true; }
    }
    return false;
}
bool hk57BoltPay(kja_enemy::Runtime& rt,uint32_t actor,uint32_t target,const kja_e08::Item& item,uint16_t& before,uint16_t& after) {
    kja_e08::Item equipped{};
    if (!hk57BoltItem(rt,actor,equipped,before,&item)) return false;
    __try {
        kja_item_native::consume({actor,rt.area,item.item,item.property,item.spell,target,{}});
        return rt.hk_flame_uses(item,after) && after+1==before;
    } __except(EXCEPTION_EXECUTE_HANDLER) { nat::fail("HKBOLT57J bolt debit"); return false; }
}
void hk57Bolt(kja_enemy::Runtime& rt,unsigned i,HkAttackLease& lease,const kja_calo::Status& peer,uint64_t now) {
    const auto& g=rt.slot[i].grant;
    const hkreal148::Target target{peer.kitTarget,peer.kitTargetGen};
    kja_e08::Context context{};
    const auto source=nat::creature(g.object_id);
    if (peer.kitAttack!=kja_calo::Bolt || !source || nat::queued(source,0x2e) ||
        !hk148Target(rt,target) || !rt.scene_actor_allowed02(g.object_id) ||
        !rt.device_context08(g.object_id,target.id,nullptr,context) || context.target_held ||
        context.range<hk147::bolt_min_m-.5f || context.range>hk147::bolt_max_m+1.f) {
        lease.bolt57.retire();
        return;
    }
    if (!lease.bolt57.matches(peer.kitTell,target)) {
        lease.bolt57.retire();
        uint16_t uses=0;
        if (now<lease.nextBolt57 || !hkreal148::newer(peer.kitTell,lease.bolt57.retired) ||
            !hk57BoltItem(rt,g.object_id,lease.boltItem57,uses) || !sound("k18_click",rt.slot[i].feet)) return;
        lease.bolt57.begin(peer.kitTell,target,0);
        lease.boltAt57=now;
        log("HKBOLT57 jka_armed host=%u id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u item=%08x property=%u uses=%u",
            lease.key.host,g.object_id,g.generation,g.owner_epoch,peer.kitTell,target.id,target.generation,
            lease.boltItem57.item,unsigned(lease.boltItem57.property),unsigned(uses));
        return;
    }
    if (peer.cue!=peer.kitTell || !kja_bhkitbeta::mountedFresh(peer.qpc,kja::now(),kja::frequency()) ||
        now<lease.boltAt57+hkreal148::flame_tell_ms || !lease.bolt57.release(peer.kitTell,target)) return;
    uint16_t before=0,after=0;
    if (!hk57BoltPay(rt,g.object_id,target.id,lease.boltItem57,before,after)) {
        log("HKBOLT57 jka_refused id=%08x cue=%u reason=debit before=%u after=%u",g.object_id,peer.kitTell,unsigned(before),unsigned(after));
        return;
    }
    lease.nextBolt57=now+uint64_t(hk147::bolt_rearm_ms);
    lease.boltDone57=lease.boltPaid57=peer.kitTell;
    lease.boltVictim57=target;
    lease.boltPulses57=0;
    log("HKBOLT57 jka_commit host=%u id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u item=%08x before=%u after=%u range_m=%.2f",
        lease.key.host,g.object_id,g.generation,g.owner_epoch,peer.kitTell,target.id,target.generation,
        lease.boltItem57.item,unsigned(before),unsigned(after),double(context.range));
}
// One JA pulse window (kitHit attack Bolt): the paid cue, pulses 1..3 once each, the same live victim.
void hk57BoltHit(kja_enemy::Runtime& rt,unsigned i,HkAttackLease& lease,const kja_calo::HitWindow& hit) {
    const auto& g=rt.slot[i].grant;
    const uint32_t cue=hit.targets[1].id, pulse=hit.targets[1].generation;
    const hkreal148::Target victim{hit.targets[0].id,hit.targets[0].generation};
    const bool valid=hit.count==1 && cue && cue==lease.boltPaid57 && pulse>=1 && pulse<=3 &&
        !(lease.boltPulses57&(1u<<pulse)) && lease.boltVictim57.same(victim) && hk148Target(rt,victim);
    bool resolved=false;
    if (valid) {
        lease.boltPulses57|=1u<<pulse;
        resolved=calokit01_native::nativeImpact(g.object_id,victim.id,rt.area,calokit01_native::Bolt,victim.id==rt.player,
            nullptr,cue,false,pulse);
    }
    log("HKBOLT57 jka_pulse actor=%08x gen=%u cue=%u pulse=%u target=%08x tgen=%u paid=%u valid=%d resolved=%d",
        g.object_id,g.generation,cue,pulse,victim.id,victim.generation,lease.boltPaid57,int(valid),int(resolved));
}

void hk148Flame(kja_enemy::Runtime& rt, unsigned i, HkAttackLease& lease,
                const kja_calo::Status& peer, uint64_t now) {
    const auto& g = rt.slot[i].grant;
    const hkreal148::Target target{peer.kitTarget, peer.kitTargetGen};
    const auto report=[&](const char* reason){
        if (peer.kitTell!=lease.flameAuditCue || !lease.flameAuditReason || strcmp(lease.flameAuditReason,reason)) {
            lease.flameAuditCue=peer.kitTell;
            lease.flameAuditReason=reason;
            log("HKACTOR170 flame actor=%08x target=%08x cue=%u reason=%s",g.object_id,target.id,peer.kitTell,reason);
        }
    };
    if (peer.kitAttack != kja_calo::Flame) {lease.flame.retire();return;}
    if (!hk148Safe(rt,i,target,false)) {
        report("target_or_corridor");
        lease.flame.retire();
        return;
    }
    if (!lease.flame.matches(peer.kitTell, target)) {
        lease.flame.retire();
        uint16_t uses = 0;
        if (now<lease.nextFlame) {report("rearm");return;}
        if (!hkreal148::newer(peer.kitTell,lease.flame.retired)) {report("retired");return;}
        if (!rt.hk148_flame_item(g.object_id,lease.flameItem,uses)) {report("item");return;}
        if (!hk148Clip(rt,i,kja_hkai01::Clip::flamethrower,hkreal148::flame_tell_ms)) {report("clip");return;}
        report("armed");
        rt.slot[i].native_firing=true;
        lease.flame.begin(peer.kitTell, target, 0);
        log("HKREALTIME148 flame_armed qpc=%llu actor=%08x gen=%u ep=%u cue=%u target=%08x tgen=%u item=%08x",
            kja::now(), g.object_id, g.generation, g.owner_epoch, peer.kitTell, target.id, target.generation,
            lease.flameItem.item);
        return;
    }
    if (peer.cue != peer.kitTell || !lease.flame.release(peer.kitTell, target)) return;
    uint16_t before = 0, after = 0;
    if (!rt.hk148_pay_flame(g.object_id, target.id, lease.flameItem, before, after)) return;
    lease.nextFlame = now + rt.ek04_hk_rearm_ms;
    lease.checkAt = 0;
    const bool resolved = calokit01_native::nativeImpact(g.object_id, target.id, rt.area,
        calokit01_native::Flame, true, nullptr, peer.kitTell);
    if (resolved) {
        lease.flameDone = peer.kitTell;
        if (hk148Clip(rt, i, kja_hkai01::Clip::flame_loop, hk147::flame_loop_ms)) {
            rt.slot[i].native_firing = true;
            lease.flameOutAt = now + hk147::flame_loop_ms;
        }
    }
    if(resolved)rt.device_cue53(g.object_id,target.id,lease.flameItem.spell);
    log("HKREALTIME148 flame_commit qpc=%llu actor=%08x gen=%u ep=%u cue=%u target=%08x tgen=%u item=%08x before=%u after=%u resolved=%d",
        kja::now(), g.object_id, g.generation, g.owner_epoch, peer.kitTell, target.id, target.generation,
        lease.flameItem.item, unsigned(before), unsigned(after), int(resolved));
}

void hk148RocketTerminal(kja_enemy::Runtime& rt, unsigned i, HkAttackLease& lease,
                         const kja_calo::HitWindow& hit, uint32_t catchState) {
    if (!hkreal148::newer(hit.stamp, lease.terminal)) return;
    lease.terminal = hit.stamp;
    if (hit.attack == kja_calo::Bolt) { hk57BoltHit(rt, i, lease, hit); return; } // A JA wrist-blaster pulse
    if (!lease.paid) return;
    const auto& g = rt.slot[i].grant;
    const uint32_t paid = lease.paid;
    lease.paid = 0;
    bool resolved = false;
    if (hit.attack == kja_calo::Rocket && hit.count <= kja_calo::HitTargets) {
        for (unsigned j = 0; j < hit.count; ++j) {
            const hkreal148::Target victim{hit.targets[j].id, hit.targets[j].generation};
            if (!victim.same(lease.paidTarget) || !hk148Target(rt, victim)) continue;
            kja_e08::Context context{};
            if (rt.device_context08(g.object_id, victim.id, nullptr, context))
                resolved = calokit01_native::nativeImpact(g.object_id, victim.id, rt.area,
                    calokit01_native::Rocket, true, nullptr, paid);
            break;
        }
    } else if ((hit.attack == kja_forcefix06::rocketReturned || hit.attack == kja_forcefix06::rocketRetired) &&
               lease.paidTarget.id == rt.player && hit.count == 2 && hit.targets[0].id == g.object_id &&
               hit.targets[0].generation == g.generation && hit.targets[1].id == rt.player &&
               hit.targets[1].generation == paid && lease.catchPermit.consume(paid) &&
               hit.attack == kja_forcefix06::rocketReturned && kja_forcefix05::catcher_present(catchState)) {
        resolved = calokit01_native::nativeImpact(rt.player, g.object_id, rt.area,
            calokit01_native::Rocket, true, nullptr, paid);
    }
    lease.catchPermit.retire();
    log("HKREALTIME148 rocket_terminal qpc=%llu actor=%08x gen=%u ep=%u cue=%u contact=%u target=%08x tgen=%u count=%u resolved=%d",
        kja::now(), g.object_id, g.generation, g.owner_epoch, paid, hit.stamp, lease.paidTarget.id,
        lease.paidTarget.generation, hit.count, int(resolved));
}

void hk148Rocket(kja_enemy::Runtime& rt, unsigned i, HkAttackLease& lease,
                 const kja_calo::Status& peer, uint64_t now, uint32_t catchState) {
    hk148RocketTerminal(rt, i, lease, peer.kitHit, catchState);
    if (lease.paid && now - lease.paidAt > 3500) {
        lease.paid = 0;
        lease.catchPermit.retire();
    }
    const hkreal148::Target target{peer.kitTarget, peer.kitTargetGen};
    if (lease.paid || peer.kitAttack != kja_calo::Rocket || !hk148Safe(rt, i, target, true)) {
        lease.wrist.retire();
        return;
    }
    const auto& g = rt.slot[i].grant;
    if (!lease.wrist.matches(peer.kitTell, target)) {
        lease.wrist.retire();
        kja_item_native::Use use{};
        uint16_t charges = 0;
        if (now < lease.nextWrist || !hkreal148::newer(peer.kitTell, lease.wrist.retired) ||
            !rt.hkai01_wrist_round(g.object_id, use, charges) || !sound("k18_click", rt.slot[i].feet)) return;
        lease.wrist.begin(peer.kitTell, target, 0);
        lease.wristItem = use.item;
        lease.wristShown = false;
        return;
    }
    if (peer.action == kja_calo::Rocket && !lease.wristShown)
        lease.wristShown = hk148Clip(rt, i, kja_hkai01::Clip::launcher, 900);
    if (!lease.wristShown || peer.cue != peer.kitTell || !lease.wrist.release(peer.kitTell, target)) return;
    if (!rt.hkai01_pay_round(g.object_id, lease.wristItem)) return;
    lease.paid = peer.kitTell;
    lease.paidAt = now;
    lease.paidTarget = target;
    lease.nextWrist = now + kja_hkai01::rocket_rearm_ms;
    lease.checkAt = 0;
    lease.catchPermit.authorize(target.id == rt.player && kja_forcefix05::catcher_present(catchState) ? lease.paid : 0);
    rt.device_log53(g.object_id,target.id,"rocket");
    log("HKREALTIME148 rocket_paid qpc=%llu actor=%08x gen=%u ep=%u cue=%u target=%08x tgen=%u item=%08x",
        kja::now(), g.object_id, g.generation, g.owner_epoch, lease.paid, target.id, target.generation, lease.wristItem);
}

void hk148Shield(kja_enemy::Runtime& rt, unsigned i, HkAttackLease& lease,
                 const kja_calo::Status& peer, uint64_t now) {
    if (now < lease.nextShield || peer.kitAttack != kja_calo::None) return;
    const auto& g = rt.slot[i].grant;
    const hkreal148::Target target{peer.kitTarget, peer.kitTargetGen};
    kja_e08::Context context{};
    nat::Facts source{};
    const auto creature = nat::creature(g.object_id);
    if (!creature || !hk148Target(rt, target) || !rt.device_context08(g.object_id, target.id, nullptr, context) ||
        context.shield_up || !kja_hkai01::shield_threat(context.hp, context.max_hp, context.range) ||
        !nat::facts(g.object_id, source, false) || !rt.scene_actor_allowed02(g.object_id, source) ||
        nat::queued(creature, 0x2e)) return;
    lease.nextShield = now + 1000;
    constexpr kja_enemykit04::Item shield{"d_shield_01",75,kja_hkai01::shield_spell};
    kja_e08::Item items[32]{};
    const int count = kja_e08_native::equipped(creature, items);
    for (int j = 0; j < count; ++j) {
        const auto& item = items[j];
        if (item.spell != shield.spell || !rt.ek04_binding(item.item, shield, "k_sup_bands")) continue;
        const kja_item_native::Use use{g.object_id, rt.area, item.item, item.property,
            item.spell, g.object_id, kja_items::Self};
        lease.nextShield = now + 12000;
        const bool applied = rt.ranged_kit_commit(use, source.feet);
        if(applied)rt.device_cue53(g.object_id,g.object_id,item.spell);
        log("HKREALTIME148 shield qpc=%llu actor=%08x gen=%u ep=%u item=%08x dispatched=%d",
            kja::now(), g.object_id, g.generation, g.owner_epoch, item.item, int(applied));
        break;
    }
}

void hkRocketFrame(kja_enemy::Runtime& rt, unsigned i, bool world,
                   uint64_t stamp, uint64_t frequency, kja_calo::Host& host) {
    if (hkAttackArea != rt.area) {
        for (auto& old : hkRockets) old = {};
        hkAttackArea = rt.area;
    }
    auto& lease = hkRockets[i];
    auto& s = rt.slot[i];
    const auto& g = s.grant;
    host.key = {rt.out.host_epoch, g.object_id, g.generation, g.owner_epoch};
    if (!lease.key.same(host.key)) {
        const bool sameActor = lease.key.host == host.key.host && lease.key.id == host.key.id &&
            lease.key.generation == host.key.generation;
        const auto flame = sameActor ? lease.nextFlame : 0;
        const auto wrist = sameActor ? lease.nextWrist : 0;
        const auto shield = sameActor ? lease.nextShield : 0;
        const auto stun = sameActor ? lease.nextStun : 0;
        lease = {};
        lease.key = host.key;
        lease.nextFlame = flame;
        lease.nextWrist = wrist;
        lease.nextShield = shield;
        lease.nextStun = stun;
    }
    if (!world || !rt.devices_live08() || !rt.ek04_on || !rt.ek04_hk_on ||
        !rt.hkai01_owned(i) || !s.transform_only ||
        rt.suppression_slot02(g.object_id) != int(i) || (!channel.data && !channel.open(true))) {
        lease.interrupt();
        return;
    }
    const auto now = rt.ms();
    if (now >= lease.checkAt) {
        kja_item_native::Use use{};
        kja_e08::Item flame{};
        uint16_t charges = 0;
        lease.wristAvailable = rt.hkai01_wrist_round(g.object_id, use, charges);
        lease.flameAvailable = rt.hk148_flame_item(g.object_id, flame, charges);
        lease.stunAvailable = hk160StunItem(rt,g.object_id,flame,charges);
        lease.boltAvailable57 = hk57BoltItem(rt,g.object_id,flame,charges);
        lease.checkAt = now + 1000;
    }
    host.pad = rt.nm_catch_player(rt.nm_rocket_catch_enabled);
    kja_calo::Status peer{};
    if (!kja_calo::read(channel.data->ja[i], peer) || !kja_calo::fresh(peer.qpc, stamp, frequency) ||
        !peer.key.same(host.key)) {
        lease.interrupt();
    } else {
        hk148Rocket(rt, i, lease, peer, now, host.pad);
        hk148Flame(rt, i, lease, peer, now);
        hk160Stun(rt,i,lease,peer,now);
        hk57Bolt(rt,i,lease,peer,now);
        hk148Shield(rt, i, lease, peer, now);
    }
    if (lease.flameOutAt && now >= lease.flameOutAt) {
        lease.flameOutAt = 0;
        if (s.gob && s.native_clip.active && !strcmp(s.native_clip.name, "kja_hk_flmlp") &&
            kja_droid_native::play(s.gob, "kja_hk_flmout", hk147::flame_out_ms, now, s.native_clip))
            log("HKREALTIME148 flame_recover qpc=%llu actor=%08x gen=%u ep=%u cue=%u",
                kja::now(), g.object_id, g.generation, g.owner_epoch, lease.flameDone);
    }
    host.ready = hkreal148::paired | (lease.flameAvailable && now >= lease.nextFlame ? hk147::flame_ready : 0) |
        (lease.wristAvailable && !lease.paid && now >= lease.nextWrist ? hk147::rocket_ready : 0) |
        (lease.stunAvailable && now>=lease.nextStun ? huntertactics160::stunReady : 0);

        (lease.boltAvailable57 && now>=lease.nextBolt57 ? hk147::bolt_ready : 0);
    host.pullAck = lease.stun.cue ? lease.stun.cue : lease.flame.cue;
    host.pullCue = hkreal148::newer(lease.stunDone,lease.flameDone) ? lease.stunDone : lease.flameDone;
    if (hkreal148::newer(lease.boltDone57,host.pullCue)) host.pullCue=lease.boltDone57;
    host.kitCueAck = lease.paid ? lease.paid : lease.wrist.cue;
    host.cueAck = lease.paid;
    host.kitImpactAck = lease.terminal;
}

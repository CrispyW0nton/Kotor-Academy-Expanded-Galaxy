// Included inside kja_calo_host after the native HK VM and mounted wrist owners.
namespace beam294 {
using namespace stun294;
struct Lease {
    Message reply{};
    BetaDevice device{};
    uint64_t opened=0, armedAt=0, nextOffer=0;
    uintptr_t body=0, victim=0, itemBody=0, outlet=0;
    uint32_t outletId=0;
};
Lease leases[kja_calo::Slots];
Channel bus;
uint32_t serial=0;

// A variant of the trained left projector must carry its own single, finite
// Cast Spell 116. Normal flame/rocket items and base-76 droid utilities fail.
BetaDevice inspect(kja_enemy::Runtime& rt,uint32_t actor,uintptr_t it,uint32_t slot) {
    if (!bhgear02_host::enabled || bhgear02_host::fault || nat::faulted) return {};
    using kja_item_native::field;
    __try {
        const auto c=nat::creature(actor);
        const auto stats=c ? field<uintptr_t>(c,0x1198) : 0;
        if (!stats) return {};
        if (!it || field<uint32_t>(it,0x0c)!=bhgear02_host::devices[2].base ||
            field<uint32_t>(it,0x0c)==76 || !bhgear02_host::learned(stats,2,true)) return {};
        const auto tag=field<const char*>(it,0x28);
        if (!tag || _stricmp(tag,"sb294_stun")) return {};
        const auto prop=rt.ek04_item_property(it,0);
        const auto row=kja_item_native::row(116);
        if (!row || !kja_item_native::script_is(row,"k_sup_droid") || !prop ||
            field<uint16_t>(prop,0)!=10 || field<uint16_t>(prop,2)!=116 ||
            field<uint16_t>(prop,6)!=6 || field<uint8_t>(prop,17)!=255 ||
            !field<uint8_t>(prop,12) || rt.ek04_item_property(it,1)) return {};
        const uint32_t id=field<uint32_t>(it,0x14);
        const auto server=kja_item_native::server();
        uint16_t uses=0;
        if (!server || !id || kja_item_native::resolve(server,id,true)!=it ||
            !rt.hk_flame_uses({id,0,116,true},uses) || !uses || uses>3 ||
            !reinterpret_cast<bool(__thiscall*)(uintptr_t,uintptr_t,int,int)>(0x5d2f80)(c,it,0,0)) return {};
        return {id,slot,116,uses};
    } __except(EXCEPTION_EXECUTE_HANDLER) { nat::fail("STUN294 equipment"); return {}; }
}

BetaDevice wornDevice(kja_enemy::Runtime& rt,uint32_t actor) {
    if (!bhgear02_host::enabled || bhgear02_host::fault || nat::faulted) return {};
    __try {
        const auto c=nat::creature(actor);
        return c ? inspect(rt,actor,rt.hk47_slot(c,128),128) : BetaDevice{};
    } __except(EXCEPTION_EXECUTE_HANDLER) { nat::fail("STUN294 left wrist"); return {}; }
}

#include "inventory308.inl"

bool holdsWrist(unsigned i,const kja_calo::Key& key,uint32_t area) {
    const auto& reply=leases[i].reply;
    const auto& id=reply.id;
    return active(reply.stage) && area==id.area && key.same({id.host,id.actor,id.generation,id.epoch});
}

bool effectSerial(uintptr_t victim,uint32_t caster,uint64_t& serialOut) {
    serialOut=0;
    __try {
        if (!victim || !caster) return false;
        const auto count=nat::field<int>(victim,0x14c);
        const auto list=nat::field<uintptr_t>(victim,0x148);
        if (count<0 || count>512 || (count && !list)) return false;
        for (int n=0;n<count;++n) {
            const auto eff=nat::field<uintptr_t>(list,n*sizeof(uintptr_t));
            if (!eff) return false;
            if (nat::field<uint16_t>(eff,8)!=8 || nat::field<uint32_t>(eff,0x18)!=caster) continue;
            const auto instance=nat::field<uint64_t>(eff,0);
            if (!instance || serialOut) return false;
            serialOut=instance;
        }
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}

void stop(unsigned i,Lease& lease,bool world) {
    auto& m=lease.reply;
    if (active(m.stage)) {
        m.stage=Stage::done;
        m.verdict=Verdict::blocked;
        log("STUN294 blocked actor=%08x cue=%u token=%u target=%08x",m.id.actor,m.id.cue,m.token,m.id.target);
    }
    auto& pose=mountedWrist::seats[i];
    if (pose.stunBeam && pose.serial==m.id.cue && pose.item==m.item &&
        pose.key.host==m.id.host && pose.key.actor==m.id.actor && pose.key.generation==m.id.generation &&
        pose.key.epoch==m.id.epoch && pose.key.area==m.id.area)
        mountedWrist::retire(i,world);
}

bool seatOwns(kja_enemy::Runtime& rt,unsigned i,const kja_calo::Host& host,
              uint64_t stamp,uint64_t frequency) {
    const auto& s=rt.slot[i];
    const auto& g=s.grant;
    kja_npc_grant seat{};
    rt.owner.publish(i,seat);
    const kja_calo::Key key{rt.out.host_epoch,g.object_id,g.generation,g.owner_epoch};
    return key.id && key.generation && host.key.same(key) &&
        !kja_companion::ally(g) && !kja_e07::machine(g) && !kja_hkai01::tagged(g.reserved[2]) &&
        (host.ready&wristair163::readyBit) && bobaflight139::permitted(host.ready,false) &&
        !s.cast.active && !rt.owner.disabled && rt.peer_fresh && s.active_echo && !s.transform_only &&
        rt.owner.slot[i].state==KJA_NPC_OWNED && seat.owner_epoch==key.epoch &&
        kja_enemy_ownership::peer_live(rt.peer,rt.seat_session02,key.host,stamp,frequency) &&
        kja_enemy_ownership::seat_live(seat,s.status,key.id,key.generation,stamp,frequency) &&
        mountedWrist::poseAllowed(rt,i) && betaActorSafe(rt,key.id,nat::creature(key.id));
}

bool owns(kja_enemy::Runtime& rt,unsigned i,const Message& req,const kja_calo::Host& host,
          uint64_t stamp,uint64_t frequency) {
    const auto& id=req.id;
    return id.same(id) && id.session==rt.seat_session02 && id.area==rt.area &&
        id.revision==rt.slot[i].grant.loadout_revision && host.key.same({id.host,id.actor,id.generation,id.epoch}) &&
        seatOwns(rt,i,host,stamp,frequency);
}

#include "enrol308.inl"

bool target(kja_enemy::Runtime& rt,const Identity& id) {
    kja_e08::Context context{};
    return kja_bhkitbeta::targetMatches(rt.player,id.target,id.targetGen,rt.generation(id.target)) &&
        nat::is_enemy(id.actor,id.target) && !beam294SceneIssue(rt,id.actor,id.target,id.targetGen) &&
        rt.device_context08(id.actor,id.target,nullptr,context) && !context.target_held &&
        huntertactics160::stunRange(context.range);
}

bool sampleMatches(unsigned i,const Message& p,uint64_t stamp,uint64_t frequency) {
    const auto& a=mountedWrist::seats[i];
    auto key=a.key;
    key.cue=p.id.cue;
    for (const auto& shot:a.recentShots) {
        if (shot.stamp==p.sample && shot.frame==p.frame && shot.item==p.item && a.motion &&
            shot.elapsed>=a.motion->release && wristair163::qualified(shot,key,p.id.target,p.id.targetGen,
                wristair163::Bolt,stamp,frequency)) return true;
    }
    return false;
}

void update(kja_enemy::Runtime& rt,unsigned i,const kja_calo::Host& permit,bool enabled,bool world,
            uint64_t stamp,uint64_t frequency,Lease& lease) {
    auto& reply=lease.reply;
    const auto now=rt.ms();
    Message p{};
    if (!enabled || !kja_calo::read(bus.data->peer[i],p) ||
        !kja_bhkitbeta::mountedFresh(p.qpc,stamp,frequency) || !owns(rt,i,p,permit,stamp,frequency) ||
        rt.nm_slot>=0 || rt.devices08.pending.active || !target(rt,p.id) ||
        nat::queued(nat::creature(p.id.actor),0x2e) || nat::faulted) {
        stop(i,lease,world);
        return;
    }
    const auto& s=rt.slot[i];
    kja_calo::Status peer{};
    if (!channel.data || !kja_calo::read(channel.data->ja[i],peer) || !peer.key.same(permit.key) ||
        !kja_bhkitbeta::mountedFresh(peer.qpc,stamp,frequency) || (peer.busy&jetstate241::attackLock) ||
        peer.kitAttack!=kja_calo::None || peer.kitHit.stamp!=permit.kitImpactAck ||
        betaLeases[i].ticket.attack ||
        (mountedWrist::seats[i].motion && !mountedWrist::seats[i].stunBeam) || !mountedWrist::offered(i,kja_calo::Stun,
            (s.status.flags&KJA_NPC_S_GROUND)==0)) { stop(i,lease,true); return; }
    if (active(reply.stage) && (now-lease.opened>=offerMs || !p.id.same(reply.id) ||
        p.stage==Stage::cancel || p.stage==Stage::miss)) { stop(i,lease,true); return; }
    // Authority and the two publications can arrive on successive frames.
    if (!kja_bhkitbeta::currentTell(true,p.qpc,s.status.qpc)) return;
    if (p.stage==Stage::request) {
        if (active(reply.stage) || now<lease.nextOffer || (lease.armedAt && p.id.same(reply.id))) return;
        const auto wrist=device(rt,p.id.actor);
        if (!wrist.uses) return;
        lease={};
        lease.body=nat::creature(p.id.actor);
        lease.victim=nat::creature(p.id.target);
        lease.opened=now;
        lease.device=wrist;
        lease.itemBody=itemObject(wrist.id);
        lease.outlet=wrist.slot ? lease.itemBody : nozzle(rt,p.id.actor,&lease.outletId);
        if (!lease.itemBody || !lease.outlet) return;
        reply.id=p.id;
        reply.token=serial=next(serial);
        reply.item=wrist.id;
        reply.stage=Stage::reserved;
        return;
    }
    if (!reply.matches(p) || !active(reply.stage)) return;
    const auto wrist=device(rt,p.id.actor);
    if (nat::creature(p.id.actor)!=lease.body || nat::creature(p.id.target)!=lease.victim ||
        !wrist.same(lease.device) || wrist.uses!=lease.device.uses || itemObject(wrist.id)!=lease.itemBody ||
        !sameOutlet(rt,p.id.actor,lease)) { stop(i,lease,true); return; }
    if (reply.stage==Stage::reserved && p.stage==Stage::accepted) {
        kja_calo::Status pose{};
        pose.key=permit.key;
        pose.kitAttack=kja_calo::Stun;
        pose.kitTell=p.id.cue;
        pose.action=p.id.target;
        pose.caloJetThrust=p.id.targetGen;
        const auto& mount=mountedWrist::seats[i];
        if (!mountedWrist::begin(i,pose,wrist,(s.status.flags&KJA_NPC_S_GROUND)==0) ||
            !mount.stunBeam || mount.right || !mount.motion ||
            !sound("k18_click",s.feet)) { stop(i,lease,true); return; }
        lease.armedAt=now;
        reply.stage=Stage::armed;
        reply.marker=mount.motion->release;
        log("STUN294 tell host=%u session=%u area=%08x actor=%08x gen=%u epoch=%u cue=%u token=%u target=%08x tgen=%u item=%08x spell=116",
            p.id.host,p.id.session,p.id.area,p.id.actor,p.id.generation,p.id.epoch,p.id.cue,p.token,
            p.id.target,p.id.targetGen,p.item);
        return;
    }
    if (reply.stage!=Stage::armed || p.stage!=Stage::hit || now-lease.armedAt<tellMs) return;
    const auto& pose=mountedWrist::seats[i];
    hk160vm::Vm vm{};
    uint64_t beforeEffect=0;
    if (!pose.stunBeam || !sampleMatches(i,p,stamp,frequency) ||
        !mountedWrist::release(i,wrist,stamp,frequency) || !hk160VmReady(vm) ||
        !effectSerial(lease.victim,p.id.actor,beforeEffect) || beforeEffect) { stop(i,lease,true); return; }
    uint16_t after=wrist.uses;
    int will=-1;
    lease.nextOffer=now+huntertactics160::stunRearmMs;
    settle(reply,p,[&] { return debit(rt,p.id.actor,lease,after); },[&](uint64_t& evidence) {
        mountedWrist::paid(i);
        bool applied=false;
        const bool resolved=hk160StunEffect(vm,p.id.actor,p.id.target,15,will,applied);
        uint64_t instance=0;
        uint16_t status=0;
        const bool sameVictim=nat::creature(p.id.target)==lease.victim;
        const bool observed=sameVictim && applied && kja_stun_native::status(lease.victim,status) &&
            (status==4 || status==3) && effectSerial(lease.victim,p.id.actor,instance);
        const auto result=classify(resolved,will,observed,beforeEffect,instance);
        if (result==Verdict::applied) evidence=instance;
        return result;
    });
    log("STUN294 terminal host=%u session=%u area=%08x actor=%08x gen=%u epoch=%u cue=%u token=%u target=%08x tgen=%u item=%08x before=%u after=%u will=%d verdict=%u effect=%016llx damage=0",
        p.id.host,p.id.session,p.id.area,p.id.actor,p.id.generation,p.id.epoch,p.id.cue,p.token,
        p.id.target,p.id.targetGen,p.item,unsigned(wrist.uses),unsigned(after),will,unsigned(reply.verdict),reply.effect);
}

void frame(kja_enemy::Runtime& rt,unsigned i,const kja_calo::Host& permit,bool enabled,bool world,
           uint64_t stamp,uint64_t frequency) {
    if (!bus.data && (!enabled || !bus.open(true))) return;
    auto& lease=leases[i];
    const auto prior=lease.reply.stage;
    update(rt,i,permit,enabled,world,stamp,frequency,lease);
    if (lease.reply.stage==Stage::armed) lease.reply.tellAge=unsigned(rt.ms()-lease.armedAt);
    // A readable old terminal cannot acquire a newer settlement time.
    if (lease.reply.stage!=Stage::done || prior!=Stage::done) lease.reply.qpc=stamp;
    kja_calo::write(bus.data->host[i],lease.reply);
}
}

// Consume-once command is closed under the ledger mutex before entering the VM.
bool grappleImpact361(DWORD actor,DWORD area,DWORD target,DWORD generation) {
    auto& rt=kja_enemy::runtime;
    if (!rt.live() || !rt.in.action || !rt.in.focus || rt.in.paused || rt.in.loading || rt.in.scripted ||
        actor!=rt.player || area!=rt.area || actor==target || !generation || generation!=rt.generation(target))
        return false;
    const auto victim=nat::creature(target);
    if (!victim || kja_stun::held(rt.read_effects(victim)) || beam294SceneIssue(rt,actor,target,generation) ||
        !betaActorSafe(rt,target,victim)) return false;
    char tag[32]{};
    kja_companion_native::tag(target,tag);
    const auto& registry=kja_e08b_native::cfg;
    for (unsigned i=0;i<registry.nboss;++i)
        if (kja_e08b::equal(registry.bosses[i].module,rt.module) &&
            kja_e08b::equal(registry.bosses[i].tag,tag)) return false;
    __try {
        if (nat::field<uint32_t>(victim,0xfc) || nat::field<uint32_t>(victim,0x22c)) return false;
        const auto source=nat::creature(actor);
        if (!source) return false;
        const auto a=nat::field<kja_vec3>(source,0x94), b=nat::field<kja_vec3>(victim,0x94);
        if (!(std::hypot(std::hypot(a.x-b.x,a.y-b.y),a.z-b.z)<=40.5f)) return false;
    } __except(EXCEPTION_EXECUTE_HANDLER) {return false;}
    hk160vm::Vm vm{};
    if (!hk160VmReady(vm)) return false;
    int saved=-1;bool applied=false;
    const bool settled=hk160StunEffect(vm,actor,target,15,saved,applied,3.f);
    log("JETGEAR361 whipcord target=%08x generation=%u save=%d applied=%d",target,generation,saved,int(applied));
    return settled && applied;
}


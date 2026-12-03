// Included in kja_calo_host on the verified K2 ABI of each hosted product.
bool hunterFittedLeft(unsigned,const CombatFit*,uint32_t);
bool hunterWristAck(unsigned,const CombatFit*,const kja_calo::Status&);
struct BetaBinding {
    char tag[32]{};
    unsigned appearance = 0;
};
// Only ordinary enrolled beta wrists use the campaign finite aliases. The
// older Foundry and fitted named controllers keep their existing owners.
struct BetaDevice {
    uint32_t id=0, slot=0, spell=0;
    uint16_t uses=0;
    bool same(const BetaDevice& other) const {
        return id && id==other.id && slot==other.slot && spell==other.spell;
    }
};

BetaDevice betaFinite(kja_enemy::Runtime& rt,uint32_t actor,uint32_t ability,bool leftHook) {
    using namespace kja_bhkitbeta;
    using kja_item_native::field;
    __try {
        const unsigned slot = ability==flame || (ability==hook && leftHook) ? 0x80u : 0x100u;
        const unsigned spell = ability==hook ? 331u : ability==flame ? 332u : ability==bolt ? 333u : 334u;
        const auto c = nat::creature(actor);
        const auto item = c ? rt.hk47_slot(c,slot) : 0;
        const auto prop = item ? rt.ek04_item_property(item,0) : 0;
        if (!prop || field<uint16_t>(prop,0)!=10 || field<uint16_t>(prop,2)!=spell ||
            field<uint16_t>(prop,6)!=6 || field<uint8_t>(prop,17)!=255 ||
            !field<uint8_t>(prop,12) || rt.ek04_item_property(item,1)) return {};
        const auto row = kja_item_native::row(spell);
        if (!row || !kja_item_native::script_is(row,"kja_bhselect")) return {};
        const auto id = field<uint32_t>(item,0x14);
        uint16_t uses=0;
        if (!rt.hk_flame_uses({id,0,spell,true},uses) || uses>3 ||
            (uses && !reinterpret_cast<bool(__thiscall*)(uintptr_t,uintptr_t,int,int)>(0x5d2f80)(c,item,0,0))) return {};
        return {id,slot,spell,uses};
    } __except(EXCEPTION_EXECUTE_HANDLER) { nat::fail("HUNTERITEMS144 finite wrist"); return {}; }
}

bool betaPay(kja_enemy::Runtime& rt,uint32_t actor,const BetaDevice& device,uint16_t& left) {
    __try {
        kja_item_native::consume({actor,rt.area,device.id,0,device.spell,0,kja_items::Self});
        return rt.hk_flame_uses({device.id,0,device.spell,true},left) &&
            kja_hk47kit01::paid(device.uses,left);
    } __except(EXCEPTION_EXECUTE_HANDLER) { nat::fail("HUNTERITEMS144 finite debit"); return false; }
}

namespace mountedWrist {
extern bool enabled, trace;
bool enroll(kja_enemy::Runtime&,unsigned,bool);
bool offered(unsigned,uint32_t,bool);
void monitor(kja_enemy::Runtime&,unsigned);
void paid(unsigned);
bool begin(unsigned,const kja_calo::Status&,const BetaDevice&,bool);
bool release(unsigned,const BetaDevice&,uint64_t,uint64_t);
bool preparedRocket(unsigned,const BetaDevice&,const kja_calo::HitWindow&,uint64_t,uint64_t);
}

struct BetaLease {
    kja_calo::Key key{};
    kja_bhkitbeta::HitPermit ticket{};
    kja_bhfxpull::BurstPermit burst{};
    kja_forcefix06::RocketPermit rocketPermit{};
    uint32_t redirectCue=0,redirectLast=0,reservedLaunch=0;
    uint64_t redirectUntil=0;
    BetaDevice device{};
    uint64_t tellAt=0, nextOffer=0;
    bool paid=false, debitAttempted=false, mountedCue=false;
    uint32_t reportedTell = 0, reportedOwner = 0, reportedGate = 0, reportedRelease = 0, reportedPrepared = 0;
    uint32_t mask = 0, impact = 0, pullAck = 0, pullCue = 0;
};
BetaBinding betaBindings[sizeof(kja_bhkitbeta::campaign) / sizeof(kja_bhkitbeta::campaign[0])];
BetaLease betaLeases[kja_calo::Slots];
bool betaEnabled = false, betaFoundry = false;
bool betaCaloWrist = false, betaBendakWrist = false;
uint32_t betaHost = 0, betaArea = 0;


void configureCombatFits(const wchar_t*);
extern bool compbh50Enabled;
extern unsigned compbh51MinMs, compbh51MaxMs, compbh51HoverMs;
void configureBeta(const wchar_t* ini) {
    configureCombatFits(ini);
    compbh50Enabled=GetPrivateProfileIntW(L"kja",L"companion_gear",1,ini)!=0;
    compbh51MinMs=std::clamp(GetPrivateProfileIntW(L"kja",L"companion_gear_min_ms",6500,ini),6000u,12000u);
    compbh51MaxMs=std::clamp(GetPrivateProfileIntW(L"kja",L"companion_gear_max_ms",9500,ini),compbh51MinMs,12000u);
    compbh51HoverMs=std::clamp(GetPrivateProfileIntW(L"kja",L"companion_gear_hover_ms",1800,ini),600u,2200u);
    betaEnabled = GetPrivateProfileIntW(L"bhkitbeta", L"enabled", 0, ini) == 1;
    betaFoundry = GetPrivateProfileIntW(L"bhkitbeta", L"foundry", 0, ini) == 1;
    betaCaloWrist = GetPrivateProfileIntW(L"bhkitbeta", L"fitted_calo_wrist", 0, ini) == 1;
    betaBendakWrist = GetPrivateProfileIntW(L"bhkitbeta", L"fitted_bendak_wrist", 0, ini) == 1;
    for (unsigned i = 0; i < sizeof(betaBindings) / sizeof(betaBindings[0]); ++i) {
        auto& binding = betaBindings[i];
        binding = {};
        const auto& row = kja_bhkitbeta::campaign[i];
        wchar_t key[48]{}, value[64]{};
        swprintf_s(key, L"%hs.%ls", row.module, row.utc);
        const DWORD size = GetPrivateProfileStringW(L"bhkitbeta_campaign", key, L"", value,
                                                   unsigned(sizeof(value) / sizeof(value[0])), ini);
        if (!size || size >= unsigned(sizeof(value) / sizeof(value[0]) - 1)) continue;
        const wchar_t* separator = wcschr(value, L',');
        if (!separator || separator == value || separator - value >= sizeof(binding.tag)) continue;
        bool valid = true;
        for (const auto* c = value; c < separator; ++c) {
            if (!((*c >= L'a' && *c <= L'z') || (*c >= L'A' && *c <= L'Z') ||
                  (*c >= L'0' && *c <= L'9') || *c == L'_')) valid = false;
        }
        unsigned appearance = 0;
        if (!valid || !separator[1]) continue;
        for (const auto* c = separator + 1; *c && valid; ++c) {
            valid = *c >= L'0' && *c <= L'9' && appearance < 6554;
            if (valid) appearance = appearance * 10u + unsigned(*c - L'0');
        }
        if (!valid || appearance >= 65535) continue;
        for (auto* c = value; c < separator; ++c) binding.tag[c - value] = char(*c);
        binding.appearance = appearance;
    }
}

// Read only the existing roster/bindings. The generic melee planner cannot claim these actors.
bool martial294Reserved(const char* module,const char* tag,unsigned appearance,const char* carrier) {
    if (!_stricmp(carrier,"calo_hunter01") || !_stricmp(carrier,"br02_bendak") ||
        !_stricmp(tag,"bendakstar021") || !_strnicmp(tag,"calo",4) ||
        !_strnicmp(tag,"br02_",5) || !_strnicmp(tag,"br03_",5)) return true;
    for (unsigned i=0; i<sizeof(betaBindings)/sizeof(betaBindings[0]); ++i) {
        const auto& binding=betaBindings[i];
        if (!_stricmp(module,kja_bhkitbeta::campaign[i].module) && binding.tag[0] &&
            !_stricmp(tag,binding.tag) && appearance==binding.appearance) return true;
    }
    return false;
}

bool betaActorSafe(kja_enemy::Runtime& rt, uint32_t id, uintptr_t creature) {
    nat::Facts facts{};
    if (!creature || !nat::facts(id, facts, false) || facts.area != rt.area || facts.hp <= 0 ||
        facts.commandable != 1 || facts.dialog_owner != kja_npc_core::DIALOG_NONE ||
        facts.scripted_queue || !rt.scene_actor_allowed02(id, facts)) return false;
    const bool scripted355 = kja_enemy::Runtime::hangar355(id);
    __try { return scripted355 || nat::field<int>(creature, 0x22c) == 0; }
    __except(EXCEPTION_EXECUTE_HANDLER) { nat::fail("BHKITBETA01 Min1HP"); return false; }
}

uint32_t betaMask(kja_enemy::Runtime& rt, unsigned slot) {
    using namespace kja_bhkitbeta;
    if (!betaEnabled || !bhgear02_host::enabled || bhgear02_host::fault ||
        !rt.live() || !rt.in.pose || !rt.nm_cfg.enabled || nat::faulted) return 0;
    const auto& party=rt.slot[slot]; const auto& lease=party.grant;
    const auto role=companionkit181::identify(lease.object_id);
    if (role!=companionkit181::Role::None) {
        if (!companionkit181::ai_owns(lease.object_id) || !companionkit181::ai(role,lease.object_id,rt.player,
            kja_companion::ally(lease) && kja_companion_native::member(lease.object_id),
            rt.peer_fresh && party.active_echo && !party.transform_only &&
            rt.owner.slot[slot].state==KJA_NPC_OWNED && lease.generation && lease.owner_epoch && lease.hp>0) ||
            !betaActorSafe(rt,lease.object_id,nat::creature(lease.object_id))) return 0;
        bhgear02_host::Worn worn{};
        if (!bhgear02_host::sample(lease.object_id,rt.area,worn,true)) return 0;
        return (worn.left==bhwire::Flame ? flame : 0u)|(worn.right==bhwire::Rocket ? rocket : 0u);
    }
    const auto& s = rt.slot[slot];
    const auto& g = s.grant;
    if (!s.active_echo || s.transform_only || !g.generation || !g.owner_epoch || g.hp <= 0 ||
        g.object_id == rt.player || kja_companion::ally(g) ||
        kja_companion_native::member(g.object_id) || !nat::is_enemy(rt.player, g.object_id) ||
        rt.suppression_slot02(g.object_id) != int(slot)) return 0;
    const auto c = nat::creature(g.object_id);
    if (!betaActorSafe(rt, g.object_id, c)) return 0;

    if (kja_tame_native::member(g.object_id) || rt.owner.slot[slot].state!=KJA_NPC_OWNED ||
        !rt.peer_fresh || !nat::is_enemy(g.object_id,rt.player)) return 0;
    // The authored duel owner has the exact ring and story-state predicate.
    // Only its admitted fit path may publish gear here.
    if (!_stricmp(rt.module,"tar_m02ae")) {
        char tag[32]{};
        kja_companion_native::tag(g.object_id,tag);
        if (!_stricmp(tag,"bendakstar021")) return 0;
    }
    bhgear02_host::Worn gear{};
    if (!bhgear02_host::sample(g.object_id, rt.area, gear)) return 0;
    uint32_t worn = 0;
    if (gear.left == bhwire::Flame) worn |= flame;
    if (gear.right == bhwire::Rocket) worn |= rocket;
    if (gear.right == bhwire::Bolt) worn |= bolt;
    // director Nov 29: no grapnels
    const auto equipped = worn;
    return equipped | ((equipped & hook) && gear.left == 2 ? leftHook : 0u);
}


const char* betaTargetSceneIssue(kja_enemy::Runtime& rt, uint32_t actor, uint32_t target,
                                 uint32_t generation, const kja_bhkitbeta::MoveRule* rule, bool stunBeam=false, bool companionHpFloor=false) {
    const auto creature = nat::creature(target);
    nat::Facts facts{};
    if (!creature) return "target_scene_no_creature";
    if (!nat::facts(target, facts, false) || !facts.valid) return "target_scene_native_facts";
    if (facts.area != rt.area) return "target_scene_area";
    if (facts.hp <= 0) return "target_scene_dead";
    if (facts.commandable != 1) return "target_scene_uncommandable";
    if (facts.dialog_owner != kja_npc_core::DIALOG_NONE) return "target_scene_dialogue";
    if (facts.scripted_queue) return "target_scene_scripted_queue";
    __try {
        const bool hpFloor=nat::field<uint32_t>(creature,0x22c)!=0;
        if (hpFloor && (!companionHpFloor || facts.hp<=1)) return "target_scene_min_one_hp";
        if (nat::queued(creature, 0x18)) return "target_scene_special_queue";
        if (nat::faulted) return "target_scene_native_fault";
        if (nat::field<uint32_t>(creature, 0xfc)) {
            // Only an explicit console lease with prior Plot=false can allow
            // a hostile rocket or flame tell against the active player.
            // KOTOR still owns the Plot flag, hit and damage verdict.
            if ((!stunBeam && (!rule || (rule->ability != kja_bhkitbeta::rocket && rule->ability != kja_bhkitbeta::flame))) || target != rt.player ||
                generation || !console01_wrist_plot_lease(target, facts.area, creature) ||
                !nat::is_enemy(actor, target)) return "target_scene_plot";
            return rt.scene_admit && rt.scene_admit(rt.module, nullptr) ? nullptr : "target_scene_policy";
        }
        if (hpFloor) {
            // The battle proxy has a live native health floor. Keep the
            // native floor and module/tag scene policy during settlement.
            char tag[32]{};
            kja_companion_native::tag(target,tag);
            return !nat::faulted && tag[0] && rt.scene_admit && rt.scene_admit(rt.module,tag) ?
                nullptr : "target_scene_policy";
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("BHKITBETA01 target safety");
        return "target_scene_native_fault";
    }
    return rt.scene_actor_allowed02(target, facts) ? nullptr : "target_scene_policy";
}

const char* beam294SceneIssue(kja_enemy::Runtime& rt,uint32_t actor,uint32_t target,uint32_t gen) {
    return betaTargetSceneIssue(rt,actor,target,gen,nullptr,true);
}

const char* betaTargetIssue(kja_enemy::Runtime& rt, uint32_t actor, uint32_t target, uint32_t gen,
                            const kja_bhkitbeta::MoveRule* rule) {
    kja_e08::Context context{};
    const auto role=companionkit181::identify(actor);
    if (role!=companionkit181::Role::None && (!companionkit181::ai_owns(actor) ||
        !companionkit181::enemy_target(actor,rt.player,target,
            kja_companion_native::member(target),nat::is_enemy(actor,target)))) return "companion_target";
    if (!kja_bhkitbeta::targetMatches(rt.player, target, gen, rt.generation(target))) return "target_generation";
    if (const char* issue=betaTargetSceneIssue(rt,actor,target,gen,rule)) return issue;
    if (!rt.device_context08(actor, target, nullptr, context)) return "native_context";
    if (!rule) return nullptr;
    if (!kja_bhkitbeta::inRange(*rule,context.range)) return "native_range";
    if (rule->ability!=kja_bhkitbeta::rocket) return nullptr;
    nat::Facts victim{};
    return nat::facts(target,victim,false) && rt.nm_friends(actor,target,victim.feet) ? nullptr : "ally_sweep";
}

bool betaTarget(kja_enemy::Runtime& rt, uint32_t actor, uint32_t target, uint32_t gen,
                const kja_bhkitbeta::MoveRule* rule) {
    return !betaTargetIssue(rt,actor,target,gen,rule);
}

void betaTellWait(const kja_calo::Status& peer, uint32_t& reported, const char* stage, const char* reason,
                  uint64_t authority) {
    if (!mountedWrist::trace || reported==peer.kitTell) return;
    reported=peer.kitTell;
    log("HUNTERFLIGHT186 wait host=%u actor=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u stage=%s reason=%s offer_qpc=%llu authority_qpc=%llu",
        peer.key.host,peer.key.id,peer.key.generation,peer.key.epoch,peer.kitTell,peer.action,
        peer.caloJetThrust,stage,reason,static_cast<unsigned long long>(peer.qpc),
        static_cast<unsigned long long>(authority));
}

#include "../../../native/trackrocket243_host_v001.h"
#include "host_redirect.inl"

bool betaReleasedFall(kja_enemy::Runtime& rt,unsigned i,BetaLease& lease,
                      kja_calo::Key key,kja_calo::Host& host,uint64_t stamp,uint64_t frequency) {
    using namespace kja_bhkitbeta;
    auto& ticket=lease.ticket;
    const auto& slot=rt.slot[i];
    const auto now=rt.ms();
    if (!channel.data || !lease.paid || !lease.mountedCue || !lease.reservedLaunch ||
        !ticket.cue || now>ticket.until || ticket.attack!=kja_calo::Rocket ||
        !lease.key.same(key) || !slot.active_echo || slot.grant.hp<=0 ||
        rt.owner.slot[i].state!=KJA_NPC_OWNED || rt.owner.slot[i].owner_epoch!=key.epoch ||
        !rt.peer_fresh || (slot.status.flags&KJA_NPC_S_HELD)) return false;
    kja_calo::Status peer{};
    constexpr auto required=jetstate241::attackLock|releasedDuringFall;
    if (!kja_calo::read(channel.data->ja[i],peer)||!peer.key.same(key) ||
        !kja_calo::fresh(peer.qpc,stamp,frequency) || (peer.busy&required)!=required ||
        peer.cue!=ticket.cue || peer.action!=lease.reservedLaunch) return false;
    host.key=key;
    host.ready=ready(0);
    host.kitCueAck=ticket.cue;
    host.kitImpactAck=lease.impact;
    const auto& hit=peer.kitHit;
    if (!hit.stamp || hit.stamp==lease.impact) return true;
    if (hit.attack!=kja_calo::Rocket || hit.targets[4].id!=ticket.cue ||
        hit.targets[4].generation!=lease.reservedLaunch) return true;
    host.kitImpactAck=lease.impact=hit.stamp;
    lease.rocketPermit.retire();
    lease.redirectCue=0;
    const bool valid=lease.device.same(betaFinite(rt,key.id,rocket,false)) &&
        ticket.consume(lease.mask,now,peer.cue,hit.attack,hit.count,
                       hit.targets[0].id,hit.targets[0].generation) &&
        betaTarget(rt,key.id,ticket.target,ticket.targetGen,nullptr);
    const bool native=valid && calokit01_native::nativeImpact(key.id,ticket.target,rt.area,
        calokit01_native::Rocket,ticket.target==rt.player,nullptr,ticket.cue);
    log("JETSTATE241 wrist_fall_terminal host=%u actor=%08x gen=%u epoch=%u cue=%u reserve=%u hit=%u native=%d",
        key.host,key.id,key.generation,key.epoch,ticket.cue,lease.reservedLaunch,hit.stamp,int(native));
    ticket.attack=0;
    return true;
}

namespace beam294 { BetaDevice wornDevice(kja_enemy::Runtime&,uint32_t);
    bool holdsWrist(unsigned,const kja_calo::Key&,uint32_t); }

void betaFrame(kja_enemy::Runtime& rt, unsigned i, bool controls, uint64_t stamp,
               uint64_t frequency, kja_calo::Host& host,uint32_t fitted,const CombatFit* fit) {
    using namespace kja_bhkitbeta;
    if (betaHost != rt.out.host_epoch || betaArea != rt.area) {
        betaHost = rt.out.host_epoch;
        betaArea = rt.area;
        for (auto& old : betaLeases) old = {};
    }
    auto& lease = betaLeases[i];
    auto& ticket = lease.ticket;
    const auto& s = rt.slot[i];
    const auto& g = s.grant;
    const kja_calo::Key key{rt.out.host_epoch, g.object_id, g.generation, g.owner_epoch};
    if (!lease.key.same(key)) lease = {};
    if (trackrocket243::hostEnabled && trackrocket243::channel().open(true) &&
        lease.paid && ticket.attack==kja_calo::Rocket && ticket.cue && rt.ms()<=ticket.until &&
        i+1<trackrocket243::blastSlots) {
        trackrocket243::Blast blast{};
        if (trackrocket243::channel().read(i+1,blast) &&
            blast.matches(key.host,rt.area,key.epoch,ticket.cue,{key.id,key.generation},
                          lease.reservedLaunch,GetTickCount())) {
            const bool returned=blast.deflection==trackrocket243::Deflection::Catch;
            const bool pushed=blast.deflection==trackrocket243::Deflection::Push;
            const auto& proof=wristPushProof[blast.cast%4];
            const bool valid=returned ? blast.source.id==rt.player && !blast.source.generation &&
                kja_forcefix05::catcher_present(rt.nm_catch_player(rt.nm_rocket_catch_enabled)) :
                pushed ? (blast.source.id==rt.player ?
                    blast.cast && proof.cast==blast.cast &&
                    wrist_rocket_push::valid(proof,key.host,rt.area,rt.player,stamp,frequency,2150) :
                    !blast.cast && trackrocket243::currentIdentity(rt,blast.source) &&
                    (nat::is_enemy(blast.source.id,key.id)||nat::is_enemy(key.id,blast.source.id))) :
                blast.deflection==trackrocket243::Deflection::None && blast.source==blast.shooter;
            // Consume the original paid ticket before any save, native effect, or callback.
            lease.paid=false;
            lease.rocketPermit.retire();
            lease.redirectCue=0;
            ticket.attack=0;
            if (valid) trackrocket243::applyBlast(rt,blast);
            else log("TRACKROCKET243 refuse cue=%u serial=%u deflect=%u cast=%u",
                blast.cue,blast.serial,unsigned(blast.deflection),blast.cast);
        }
    }
    // The rocket is already live when a Push interrupts the original shooter.
    // Resolve its recorded terminal before the ordinary new-action guards.
    if (controls && (betaRedirect(rt,i,lease,key,host,stamp,frequency) ||
                     betaReleasedFall(rt,i,lease,key,host,stamp,frequency))) return;
    const auto mask = controls ? (betaMask(rt, i) | fitted) : 0u;
    const bool bendak=!_stricmp(g.npc_type,"br02_bendak");
    const bool finite = (mask & abilities)!=0;
    const bool stunMount=controls && fit && (fitted&kja_bhkitbeta::flight) &&
        control.combat_mode==KJA_COMBAT_ACTION && !finite && beam294::wornDevice(rt,g.object_id).uses;
    const bool mounted=mountedWrist::enroll(rt,i,finite || stunMount);
    mountedWrist::monitor(rt,i);
    if (!mask) {
        if (mountedWrist::trace && ticket.attack)
            log("HUNTERFLIGHT186 withdraw host=%u actor=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u controls=%d peer_fresh=%d peer_ready=%d active_echo=%d paid=%d",
                key.host,key.id,key.generation,key.epoch,ticket.cue,ticket.target,ticket.targetGen,int(controls),
                int(rt.peer_fresh),int((rt.peer.flags&kja_npclease141::Ready)!=0),int(s.active_echo),int(lease.paid));
        if (lease.mask) log("HUNTERITEMS144 wrist withdraw id=%08x gen=%u epoch=%u mask=%u",
            g.object_id,g.generation,g.owner_epoch,lease.mask);
        lease.mask=0; ticket.attack=0; lease.pullAck=lease.pullCue=0;
        lease.rocketPermit.retire(); lease.burst={};
        return;
    }
    if (!channel.data && !channel.open(true)) return;
    host.key = key;
    const bool changedKey = !lease.key.same(host.key);
    if (changedKey || lease.mask != mask) {
        if (changedKey) lease = {};
        lease.key = host.key;
        lease.mask = mask;
        log("BHKITBETA01 grant module=%s id=%08x gen=%u epoch=%u mask=%u",
            rt.module, g.object_id, g.generation, g.owner_epoch, mask);
    }

    if (kja_stun::held(s.effects.mask) || (s.status.flags & (KJA_NPC_S_KNOCKDOWN | KJA_NPC_S_HELD))) {
        // Retain consumed serials. A delayed packet cannot resurrect this tell.
        ticket.attack=0; lease.pullAck=lease.pullCue=0; lease.rocketPermit.retire(); lease.burst={};
        return;
    }
    // Publish only usable equipment for a new decision. The settlement below
    // still inspects the keyed physical item after its final charge is spent.
    auto offered=mask;
    for (const auto& move:rules) {
        if (!(mask&move.ability)) continue;
        const auto item=betaFinite(rt,g.object_id,move.ability,(mask&leftHook)!=0);
        const bool finishing=lease.paid && lease.device.same(item) && rt.ms()<=ticket.until &&
            (ticket.attack==move.attack || (ticket.cue && lease.device.spell==item.spell));
        if (!item.uses && !finishing) offered&=~move.ability;
    }
    if (mounted) for (const auto& move:rules)
        if (!mountedWrist::offered(i,move.attack,(s.status.flags&KJA_NPC_S_GROUND)==0)) offered&=~move.ability;
    host.ready=ready(offered);
    if (mounted && (mask&rocket)) host.ready|=mountedRocketReserve;
    if (companionkit181::identify(g.object_id)!=companionkit181::Role::None)
        host.ready|=companionkit181::PeerPermit;
    if (mounted) host.ready|=wristair163::readyBit|kja_calo::fittedLeftWrist;
    else if (hunterFittedLeft(i,fit,g.object_id)) host.ready|=kja_calo::fittedLeftWrist;
    host.kitImpactAck = lease.impact;
    host.pullAck=lease.pullAck; host.pullCue=lease.pullCue;
    host.pad=rt.nm_catch_player(rt.nm_rocket_catch_enabled);
    const auto now = rt.ms();
    if (now > ticket.until) ticket.attack = 0;
    kja_calo::Status peer{};
    if (!kja_calo::read(channel.data->ja[i], peer) || !kja_calo::fresh(peer.qpc, stamp, frequency) ||
        !peer.key.same(host.key)) return;

    const bool jet_locked=(peer.busy&jetstate241::attackLock)!=0;
    const auto authorityQpc=s.status.qpc;
    // Ready acknowledges quarantine. Normal combat owns a live NPC seat.
    kja_npc_grant currentSeat{};
    rt.owner.publish(i,currentSeat);
    const bool currentOwner=rt.peer_fresh && !rt.owner.disabled && s.active_echo &&
        kja_enemy_ownership::peer_live(rt.peer,rt.seat_session02,key.host,stamp,frequency) &&
        kja_enemy_ownership::seat_live(currentSeat,s.status,key.id,key.generation,stamp,frequency) &&
        currentSeat.owner_epoch==key.epoch;
    // The projectile lives after the peer clears its casting tell.
    if (currentOwner && lease.paid && ticket.attack==kja_calo::Rocket &&
        ticket.cue && now<=ticket.until && peer.cue==ticket.cue)
        host.kitCueAck=ticket.cue;

    // The peer clears kitAttack immediately after the first bolt. Continue
    // the same paid burst through both follow-up pulses across fresh frames.
    if ((offered&bolt) && (!lease.mountedCue || mounted) && lease.burst.actor==g.object_id &&
        continuingBolt(lease.paid,lease.burst.last<3,now,ticket.until,
            lease.burst.cue,peer.cue,lease.burst.target,peer.action,lease.burst.generation,peer.caloJetThrust) &&
        lease.device.same(betaFinite(rt,g.object_id,bolt,false)) &&
        betaTarget(rt,g.object_id,peer.action,peer.caloJetThrust,find(kja_calo::Bolt)))
        host.kitCueAck=lease.burst.cue;
    if (peer.kitHit.stamp && peer.kitHit.stamp != lease.impact) {
        const auto& hit = peer.kitHit;
        if (hit.attack==mountedRocketPrepared && !jet_locked && ticket.cue &&
            ticket.attack==kja_calo::Rocket && peer.kitAttack==ticket.attack &&
            peer.kitTell==ticket.cue && peer.cue==ticket.cue && !lease.debitAttempted &&
            hit.count==mountedRocketPreparedFields && now<=ticket.until &&
            (!currentTell(currentOwner,peer.qpc,authorityQpc) || now<lease.tellAt+rules[1].tellMs)) {
            const uint64_t sampled=hit.targets[2].generation|(uint64_t(hit.targets[3].id)<<32);
            if (mountedFresh(sampled,kja::now(),frequency)) return;
        }
        host.kitImpactAck = lease.impact = hit.stamp;
        if (hit.attack==mountedRocketCancelled) {
            if (jet_locked && hit.count==2 && hit.targets[0].id==g.object_id &&
                hit.targets[0].generation==g.generation && hit.targets[1].id==ticket.cue &&
                peer.cue==ticket.cue && hit.targets[1].generation && ticket.attack==kja_calo::Rocket &&
                (!lease.reservedLaunch || hit.targets[1].generation==lease.reservedLaunch)) {
                log("JETSTATE241 wrist_retired host=%u actor=%08x gen=%u epoch=%u cue=%u reserve=%u paid=%d",
                    key.host,key.id,key.generation,key.epoch,ticket.cue,hit.targets[1].generation,int(lease.paid));
                lease.rocketPermit.retire();
                lease.paid=false;
                lease.redirectCue=lease.reservedLaunch=host.kitCueAck=0;
                ticket.attack=0;
            }
            return;
        }
        if (hit.attack==mountedRocketPrepared) {
            const auto* move=find(kja_calo::Rocket,bendak);
            if (jet_locked || !currentTell(currentOwner,peer.qpc,authorityQpc) || !finite || !mounted ||
                !lease.mountedCue || !(mask&rocket) || !move || !ticket.cue ||
                peer.kitTell!=ticket.cue || peer.cue!=ticket.cue ||
                ticket.attack!=kja_calo::Rocket || peer.kitAttack!=ticket.attack ||
                peer.action!=ticket.target || peer.caloJetThrust!=ticket.targetGen ||
                lease.debitAttempted || now<lease.tellAt+move->tellMs || now>ticket.until ||
                rt.nm_slot>=0 || rt.devices08.pending.active) return;
            if (const char* issue=betaTargetIssue(rt,g.object_id,ticket.target,ticket.targetGen,move)) {
                betaTellWait(peer,lease.reportedPrepared,"prepared_debit",issue,authorityQpc);
                return;
            }
            const auto device=betaFinite(rt,g.object_id,rocket,false);
            if (!device.uses || !lease.device.same(device) ||
                !mountedWrist::preparedRocket(i,device,hit,kja::now(),frequency)) return;
            lease.debitAttempted=true;
            lease.reservedLaunch=hit.targets[3].generation;
            auto left=device.uses;
            lease.paid=betaPay(rt,g.object_id,device,left);
            log("WRISTNATIVE237 debit host=%u id=%08x gen=%u epoch=%u cue=%u sample=%u reserve=%u before=%u after=%u paid=%d",
                key.host,key.id,key.generation,key.epoch,ticket.cue,hit.targets[2].id,
                hit.targets[3].generation,unsigned(device.uses),unsigned(left),int(lease.paid));
            if (!lease.paid) return;
            mountedWrist::paid(i);
            if (trackrocket243::hostEnabled) ticket.until=std::max(ticket.until,now+2500);
            host.kitCueAck=ticket.cue;
            if (ticket.target==rt.player && !ticket.targetGen && lease.redirectLast!=ticket.cue) {
                lease.redirectLast=lease.redirectCue=ticket.cue;
                lease.redirectUntil=ticket.until;
            }
            return;
        }
        if (peer.cue==lease.redirectCue && (hit.attack==kja_calo::Rocket ||
            hit.attack==kja_forcefix06::rocketReturned || hit.attack==kja_forcefix06::rocketRetired))
            lease.redirectCue=0;
        host.pullAck=host.pullCue=lease.pullAck=lease.pullCue=0;
        if (finite) {
            const auto* paidRule = find(ticket.attack);
            // Bolt pulses share a paid cue. Rocket Catch settles the same item and cue.
            const uint32_t ability = paidRule ? paidRule->ability :
                hit.attack==kja_calo::Bolt ? bolt :
                (hit.attack==kja_forcefix06::rocketReturned || hit.attack==kja_forcefix06::rocketRetired) ? rocket : 0u;
            if (!ability || !lease.paid || !(mask & ability) ||
                !lease.device.same(betaFinite(rt,g.object_id,ability,(mask & leftHook)!=0))) return;
        }
        if (hit.attack==kja_forcefix06::rocketReturned || hit.attack==kja_forcefix06::rocketRetired) {
            const auto shooter=hit.targets[0];
            const auto catcher=hit.targets[1];
            if ((mask&rocket) && hit.count==2 && shooter.id==g.object_id &&
                shooter.generation==g.generation && rt.generation(shooter.id)==shooter.generation &&
                catcher.id==rt.player && catcher.generation==ticket.cue && now<=ticket.until &&
                lease.rocketPermit.consume(catcher.generation)) {
                ticket.attack=0;
                const bool applied=hit.attack==kja_forcefix06::rocketReturned &&
                    kja_forcefix05::catcher_present(host.pad) &&
                    betaActorSafe(rt,shooter.id,nat::creature(shooter.id)) &&
                    calokit01_native::nativeImpact(catcher.id,shooter.id,rt.area,
                        calokit01_native::Rocket,true,nullptr,catcher.generation);
                log("BHFXPULL03 catch mode=jka actor=%08x gen=%u epoch=%u cue=%u target=%08x returned=%d native=%d",
                    shooter.id,shooter.generation,g.owner_epoch,catcher.generation,catcher.id,
                    int(hit.attack==kja_forcefix06::rocketReturned),int(applied));
            }
            return;
        }
        if (hit.attack==kja_calo::Bolt) {
            const auto target=hit.targets[0];
            const auto cue=hit.targets[1].id, pulse=hit.targets[1].generation;
            if ((mask&bolt) && hit.count==1 && now<=ticket.until &&
                betaTarget(rt,g.object_id,target.id,target.generation,find(kja_calo::Bolt)) &&
                lease.burst.settle(g.object_id,cue,target.id,target.generation,pulse)) {
                const bool applied=calokit01_native::nativeImpact(g.object_id,target.id,rt.area,
                    calokit01_native::Bolt,target.id==rt.player,nullptr,cue,false,pulse);
                log("BHCOMBAT174 bolt host=%u id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u pulse=%u applied=%d",
                    rt.out.host_epoch,g.object_id,g.generation,g.owner_epoch,cue,target.id,
                    target.generation,pulse,int(applied));
            }
            return;
        }
        if (hit.attack==kja_calo::Rocket) lease.rocketPermit.retire();
        const bool permitted = ticket.consume(mask, now, peer.cue, hit.attack, hit.count,
                                               hit.targets[0].id, hit.targets[0].generation);
        if (permitted && hit.attack == kja_calo::Flame && ticket.target == rt.player &&
            !ticket.targetGen && console01_wrist_plot_lease(ticket.target,rt.area,nat::creature(ticket.target))) {
            if (betaTarget(rt,g.object_id,ticket.target,ticket.targetGen,find(kja_calo::Flame)))
                log("BHKITBETA01 flame_plot actor=%08x target=%08x cue=%u damage=0",g.object_id,ticket.target,ticket.cue);
            return; // The paid contact has already been consumed.
        }
        const bool grapple=hit.attack==kja_calo::Grapnel;
        if (permitted && (!grapple || hit.targets[1].id==ticket.cue) &&
            betaTarget(rt,g.object_id,ticket.target,ticket.targetGen,
                       grapple ? find(kja_calo::Grapnel) : nullptr)) {
            bool passed=false;
            const bool applied = calokit01_native::nativeImpact(g.object_id, ticket.target, rt.area,
                static_cast<calokit01_native::Attack>(hit.attack), ticket.target == rt.player,&passed,ticket.cue);
            if (passed) {
                host.pullAck=lease.pullAck=hit.stamp;
                host.pullCue=lease.pullCue=ticket.cue;
            }
            log("BHKITBETA01 impact id=%08x gen=%u epoch=%u cue=%u attack=%u target=%08x target_gen=%u applied=%d",
                g.object_id, g.generation, g.owner_epoch, ticket.cue, hit.attack, ticket.target,
                ticket.targetGen, int(applied));
        }
        return;
    }

    if (jet_locked || beam294::holdsWrist(i,key,rt.area)) return; // Released impacts above retain their owner.
    const auto* rule = find(peer.kitAttack,bendak);
    if (peer.kitTell && rule && !currentTell(currentOwner,peer.qpc,authorityQpc)) {
        betaTellWait(peer,lease.reportedOwner,"authority",currentOwner?"await_current_peer_publication":"need_live_combat_seat",authorityQpc);
        return;
    }
    if (peer.kitTell && peer.kitTell != ticket.cue && rule) {
        const char* issue=!(mask&rule->ability) ? "worn_ability" :
            rt.nm_slot>=0 || rt.devices08.pending.active ? "item_reservation" :
            now<lease.nextOffer ? "offer_cooldown" :
            betaTargetIssue(rt,g.object_id,peer.action,peer.caloJetThrust,rule);
        if (issue) {
            betaTellWait(peer,lease.reportedGate,"admission",issue,authorityQpc);
            return;
        }
        const auto device = finite ? betaFinite(rt,g.object_id,rule->ability,(mask & leftHook)!=0) : BetaDevice{};
        if (finite && (!device.id || !device.uses)) {
            betaTellWait(peer,lease.reportedGate,"admission","finite_item",authorityQpc);
            return;
        }
        const bool red = false;
        const bool airborne=(s.status.flags&KJA_NPC_S_GROUND)==0;
        const bool prepared=mounted ? mountedWrist::begin(i,peer,device,airborne) : hunterWristAck(i,fit,peer);
        const bool sounded=prepared && sound(rule->ability==rocket?"k18_click":"mgs_turbdwn02",s.feet);
        if (!prepared || (!mounted && !sounded)) {
            if (lease.reportedTell != peer.kitTell) {
                lease.reportedTell = peer.kitTell;
                log("HUNTERTARGET166 wrist wait id=%08x gen=%u epoch=%u cue=%u attack=%u target=%08x stage=%s",
                    g.object_id, g.generation, g.owner_epoch, peer.kitTell, peer.kitAttack, peer.action,
                    prepared ? "audio" : "animation");
            }
            return;
        }
        if (mounted && !sounded)
            log("BHCOMBAT174 wrist optional_audio_missing id=%08x cue=%u",g.object_id,peer.kitTell);
        ticket = {peer.kitTell, peer.kitAttack, peer.action, peer.caloJetThrust, now + settleExpiryMs};
        lease.device=device;
        lease.mountedCue=mounted;
        lease.tellAt=now;
        lease.paid=false;
        lease.reservedLaunch=0;
        lease.debitAttempted=false;
        lease.rocketPermit.authorize(peer.kitAttack==kja_calo::Rocket &&
            peer.action==rt.player && !peer.caloJetThrust &&
            kja_forcefix05::catcher_present(host.pad) ? peer.kitTell : 0);
        lease.burst=peer.kitAttack==kja_calo::Bolt ?
            kja_bhfxpull::BurstPermit{g.object_id,ticket.cue,ticket.target,ticket.targetGen,0} :
            kja_bhfxpull::BurstPermit{};
        lease.nextOffer = now + reserveMs;
        log("BHKITBETA01 tell_ack id=%08x gen=%u epoch=%u cue=%u attack=%u target=%08x target_gen=%u red=%d hostile=%d",
            g.object_id, g.generation, g.owner_epoch, ticket.cue, ticket.attack, ticket.target,
            ticket.targetGen, int(red), int(nat::is_enemy(g.object_id,ticket.target)));
    }
    if (rule && ticket.attack == peer.kitAttack && ticket.cue == peer.kitTell &&
        rt.nm_slot < 0 && !rt.devices08.pending.active &&
        (mask & rule->ability) && peer.action == ticket.target &&
        peer.caloJetThrust == ticket.targetGen &&
        betaTarget(rt, g.object_id, ticket.target, ticket.targetGen, rule)) {
        if (finite) {
            const auto device = betaFinite(rt,g.object_id,rule->ability,(mask & leftHook)!=0);
            if (!lease.device.same(device) || now < lease.tellAt+rule->tellMs) return;
            if (lease.mountedCue!=mounted) return;
            // A fitted NPC rocket pays only for a peer-reserved stock missile.
            if (mounted && rule->ability==rocket && !lease.paid) return;
            if (mounted && !lease.debitAttempted) {
                const char* issue=!(peer.busy&mountedCorridor) ? "peer_corridor" :
                    !mountedFresh(peer.qpc,kja::now(),frequency) ? "corridor_age" :
                    !mountedWrist::release(i,device,kja::now(),frequency) ? "rendered_muzzle" : nullptr;
                if (issue) {
                    betaTellWait(peer,lease.reportedRelease,"release",issue,authorityQpc);
                    return;
                }
            }
            if (!lease.debitAttempted) {
                if (!device.uses) return;
                uint16_t left=device.uses;
                lease.debitAttempted=true;
                lease.paid=betaPay(rt,g.object_id,device,left);
                if (lease.paid && rule->ability==rocket && trackrocket243::hostEnabled)
                    ticket.until=std::max(ticket.until,now+2500);
                if (mounted && lease.paid) mountedWrist::paid(i);
                log("HUNTERITEMS144 wrist use mode=jka host=%u id=%08x gen=%u epoch=%u cue=%u target=%08x target_gen=%u item=%08x slot=%x spell=%u before=%u after=%u paid=%d",
                    rt.out.host_epoch,g.object_id,g.generation,g.owner_epoch,ticket.cue,ticket.target,ticket.targetGen,
                    device.id,device.slot,device.spell,unsigned(device.uses),unsigned(left),int(lease.paid));
            }
            if (!lease.paid) return;
        }
        if (lease.paid && ticket.attack==kja_calo::Rocket && ticket.target==rt.player &&
            !ticket.targetGen && lease.redirectLast!=ticket.cue) {
            lease.redirectLast=lease.redirectCue=ticket.cue;
            lease.redirectUntil=ticket.until;
        }
        host.kitCueAck = ticket.cue;
    }
}

// Included by JR01 after the exact-image adapters and the BHKITBETA01 roster.
#include "handback_native_B2HANDZ_v002.h"
#include "bhclassic181_policy_v001.h"

namespace kja_bhabil_classic {
namespace policy = kja_bhabil02;
namespace nat = kja_enemy_native;
using kja_item_native::field;

struct Actor {
    policy::Cast cast{};
    uintptr_t source = 0, victim = 0, action = 0;
    uint64_t next = 0;
    kja_droid_native::Clip wrist{};
    bool wristTried=false;
};
Actor actors[32]{};
bool enabled = false, live = false, fault = false, dispatching = false;
uint32_t area = policy::invalid, player = policy::invalid, areaCursor = 0;
uint64_t scan = 0;
char module[17]{};
bool trace=false, worldGone=true, playerDead=false;
uint32_t visit=0;
bhclassic181::Clock classicClock{};
uint64_t classicNow() { return classicClock.elapsed; }

bool nativeClassicSelected() {
    // GUI03's persisted selection is distinct from read, which can show a
    // fallback while the user still selected Live Combat.
    return gui03_enabled && !gui03_preference.live;
}

struct Classic355 { Classic355() { kja::galaxy_travel204::classic355=nativeClassicSelected; } } classic355_bind;
// The Classic wrist rocket flies BH57B_ROCKET (Mira's W_rokplasma); its impact script reports
// the ARRIVAL through the GetGlobalNumber hook and the damage waits for it (patch_wristclassic57b_v001 docstring).
struct Hit57b { uint32_t caster=0, target=0; uint64_t at=0; };
Hit57b hits57b[8]{}; unsigned hits57bNext=0;
void hit57b(uint32_t caster,uint32_t target) { hits57b[hits57bNext++%8u]={caster,target,GetTickCount64()}; }
struct Rocket57bBind { Rocket57bBind() { kja::galaxy_travel204::rocket57b=hit57b; } } rocket57b_bind;
struct Rocket57b { uintptr_t source=0, action=0; uint32_t actor=0, target=0, area=0, epoch=0, item=0, cast=0; uint64_t queued=0, launched=0; };
Rocket57b rocket57b{}; bool rocket57bOn=true, rocket57bTold=false;

bhclassic181::Owner nativeClassicOwner() {
    const auto script=kja_script::read();
    const auto reason=kja_script::reason(script,host.player_valid);
    const bool paused=host.paused || reason==KJA_SCRIPT_PAUSE;
    const bool ready=!worldGone && !playerDead && module[0] && host.foreground && !host.gui &&
        !script.no_world && !script.gui && !module_rt.held() && native_enabled &&
        (reason==KJA_SCRIPT_NONE || reason==KJA_SCRIPT_PAUSE) &&
        scene_safe_guard.world_cause(GetTickCount64(),kja_scene_safe::entry_ms)==kja_scene_safe::Cause::none;
    return bhclassic181::owner(nativeClassicSelected(),
        output.player_owner==KJA_OWNER_K2 && !control.requested && !control.active &&
        !handoff.off_pending && !handoff.tx.pending,ready,paused);
}

bool nativeClassicPaused() { return nativeClassicOwner()==bhclassic181::Owner::paused; }
bool nativeClassicRunning() { return live && nativeClassicOwner()==bhclassic181::Owner::native; }
void abort_owned(uintptr_t source,const policy::Cast&);


bool safe(uint32_t id, nat::Facts& f) {
    if (!nat::facts(id, f, false) ||
        !kja_enemy::Runtime::scene_actor_native02(id, f, area, player)) return false;
    char tag[32]{};
    kja_companion_native::tag(id, tag);
    return (id==player || tag[0]) && !scene_safe_protected(module,tag);
}

bool visible(uint32_t source, uint32_t target) {
    kja_stealth_native::Cache cache{};
    if (!kja_stealth_native::snapshot(source, area, cache)) return false;
    const auto pair = kja_stealth_native::pair(cache, 0, 0, target, 0);
    return pair.sample == kja_stealth::Cached &&
           (pair.native_bits & (kja_stealth::Seen | kja_stealth::Invisible)) == kja_stealth::Seen;
}

bool phase(uintptr_t source, uint32_t id, const char* tag) {
    if (_stricmp(module, "tar_m02ae") || _stricmp(tag, "Bendakstar021")) return true;
    return kja_calo_host::tarisFight(id,player,source);
}

// A generic bounty hunter (boba57_hunter) uses the NPC devices it wears, as the roster rows do.
uint32_t boba57_classic(uintptr_t source, uint32_t id, const char* tag) {
    using namespace policy;
    auto& rt = kja_enemy::runtime;
    char label[128]{}; kja_droid_native::appearance_label(source, label);
    if (!rt.boba57_hunter(tag, label)) return 0;
    uint32_t m = 0;
    if (const auto l = rt.hk47_slot(source, 0x80u)) { const auto* t = field<const char*>(l, 0x28); if (t && !_stricmp(t, "kja_bhflame")) m |= bit(flame); }
    if (const auto r = rt.hk47_slot(source, 0x100u)) {
        const auto* t = field<const char*>(r, 0x28);
        if (t && !_stricmp(t, "kja_bhrocket")) m |= bit(rocket); else if (t && !_stricmp(t, "kja_bhbolt")) m |= bit(bolt);
    }
    static uint32_t said[32]{}; static unsigned nsaid = 0;
    bool seen = false; for (const auto s : said) if (s == id) seen = true;
    if (!seen) { said[nsaid++ % 32] = id; log("BOBA57 classic id=%08x tag=%s mask=%x", id, tag ? tag : "", m); }
    return m;
}
uint32_t assigned(uintptr_t source, uint32_t id) {
    using namespace policy;
    auto& rt = kja_enemy::runtime;
    if (kja_companion_native::member(id)) {
        if (companionkit181::identify(id)!=companionkit181::Role::None)
            return companionkit181::ai_owns(id) ? bit(rocket)|bit(flame) : 0;
        // HK-47 wearing his built-in utility uses it in Classic too (hk47_guard_enabled needs live).
        if (rt.hkgear57_on && rt.hk47_party(source,id) && rt.hkgear57_worn(id)) return bit(hkRocket)|bit(hkFlame)|bit(hkStun)|bit(bolt);
        return rt.hk47_guard_enabled() && rt.hk47_party(source,id) ? bit(hkRocket)|bit(hkFlame) : 0;
    }
    if (kja_tame_native::member(id) || !nat::is_enemy(id, player)) return 0;
    if (rt.hkgear57_on && rt.hkgear57_worn(id)) return bit(hkRocket)|bit(hkFlame)|bit(hkStun)|bit(bolt); // WRISTCLASSIC57 + HKBOLT57: any hostile HK with the utility

    char tag[32]{};
    kja_companion_native::tag(id, tag);
    const unsigned appearance = kja_dm01_k2::appearance_row(source);
    if (const uint32_t m57 = boba57_classic(source, id, tag)) return m57; // Generic hunters, before the exact rosters
    const auto& bindings = kja_calo_host::betaBindings;
    const auto& rows = kja_bhkitbeta::campaign;
    uint32_t granted = 0;
    unsigned matches = 0;
    for (unsigned i = 0; i < sizeof(rows)/sizeof(*rows); ++i) {
        if (!bindings[i].tag[0] || rows[i].profile != bhgear02_host::profile ||
            _stricmp(rows[i].module, module) || _stricmp(bindings[i].tag, tag) ||
            bindings[i].appearance != appearance) continue;
        ++matches;
        const uint32_t allowed = rows[i].allowed;
        
        if (allowed & kja_bhkitbeta::flame) granted |= bit(flame);
        if (allowed & kja_bhkitbeta::bolt) granted |= bit(bolt);
        if (allowed & kja_bhkitbeta::rocket) granted |= bit(rocket);
    }
    if (matches) return matches == 1 ? granted : 0;
    if (!phase(source, id, tag)) return 0;
    if (bhgear02_host::profile == 3) {
        if ((!_stricmp(module, "tat_m18ac") && !_stricmp(tag, "bp_calo_ambush_2") && appearance == 13) ||
            (!_stricmp(module, "tar_m02ae") && !_stricmp(tag, "Bendakstar021") && appearance == 352))
            return bit(flame) | bit(bolt) | bit(rocket);
    }
    if (bhgear02_host::profile == 2) {
        const bool foundry = kja_calo_host::betaFoundry && !_stricmp(module,"kja_foundry");
        const bool telos = !_stricmp(module,"261tel");
        if ((appearance==538 || appearance==hkcombat187::appearance) && rt.ek04_on && rt.ek04_hk_on &&
            ((telos && (!_stricmp(tag,"HK501") || !_stricmp(tag,"HK502") || !_stricmp(tag,"HK503"))) ||
             (foundry && (hkcombat187::encounter(module,tag) || !_stricmp(tag,"tm01_hk50") || !_stricmp(tag,"tm01_hksquad") || !_stricmp(tag,"br03_hk"))))) {
            char model[33]{};
            if (kja_dm01_k2::model_of(source,model) &&
                ((appearance==538 && !_stricmp(model,"p_hk47")) ||
                 hkcombat187::selected(appearance,model,module,tag)))
                return bit(hkRocket)|bit(hkFlame);
        }
        if (foundry) {
            if ((!_stricmp(tag,"tm02_calo") && appearance==13) ||
                (!_stricmp(tag,"br02_bendak") && appearance==352))
                return bit(flame)|bit(bolt)|bit(rocket);
            for (const auto& row:kja_bhkitbeta::foundry) {
                if (_stricmp(tag,row.tag)) continue;
                
                if (row.allowed&kja_bhkitbeta::flame) granted|=bit(flame);
                if (row.allowed&kja_bhkitbeta::bolt) granted|=bit(bolt);
                if (row.allowed&kja_bhkitbeta::rocket) granted|=bit(rocket);
                return granted;
            }
        }
    }
    return 0;
}

// The HK utility kja_hkwrist57 in Classic. Each HK ability is its own property (120 flame.
// 190 rocket, 116 stun; cost 6 on 50 shared charges), cast as the retail spell at that index.
bool classic57_utility(uintptr_t source, uintptr_t item, unsigned ability, kja_e08::Item& out, uint16_t& uses) {
    auto& rt = kja_enemy::runtime;
    const auto* tag = field<const char*>(item, 0x28);
    if (!rt.hkgear57_on || !tag || _stricmp(tag, "kja_hkwrist57") || field<uint32_t>(item, 0x0c) != 76) return false;
    const uint16_t want = ability==policy::hkRocket ? 190 : ability==policy::hkFlame ? 120 : ability==policy::hkStun ? 116 :
        ability==policy::bolt ? 333 : 0; // The NPC wrist-blaster row
    if (!want) return false;
    for (unsigned p = 0; p < 8; ++p) {
        const auto prop = rt.ek04_item_property(item, p);
        if (!prop) break;
        if (field<uint16_t>(prop,0) != 10 || field<uint16_t>(prop,2) != want) continue;
        const auto row = kja_item_native::row(want);
        if (!field<uint8_t>(prop,12) || field<uint16_t>(prop,6) != 6 || !row ||
            !kja_item_native::script_is(row, ability==policy::bolt ? "kja_bhselect" : ability==policy::hkRocket ? "k_sup_grenade" : "k_sup_droid") ||
            !reinterpret_cast<bool(__thiscall*)(uintptr_t,uintptr_t,int,int)>(0x5d2f80)(source,item,0,0)) return false;
        out = {field<uint32_t>(item,0x14),p,want,true};
        return rt.hk_flame_uses(out, uses) && uses >= 1 && uses <= 50;
    }
    return false;
}
// A hostile HK (appearance 538 / hkcombat187) without the utility gets it at its first Classic combat offer, once per area.
uint32_t classic57_tried[32]{}, classic57_area = policy::invalid;
unsigned classic57_ntried = 0;
void classic57_fit(uintptr_t source, uint32_t id) {
    auto& rt = kja_enemy::runtime;
    if (!rt.hkgear57_on || !rt.ek04_on || !rt.ek04_hk_on || kja_companion_native::member(id) || !nat::is_enemy(id, player)) return;
    const unsigned appearance = kja_dm01_k2::appearance_row(source);
    if ((appearance != 538 && appearance != hkcombat187::appearance) || rt.hkgear57_worn(id)) return;
    if (classic57_area != area) { classic57_area = area; classic57_ntried = 0; }
    for (unsigned t = 0; t < classic57_ntried; ++t) if (classic57_tried[t] == id) return;
    if (classic57_ntried >= 32) return;
    kja_testkit_native::Vm vm{};
    if (kja_testkit_native::open(vm) != kja_testkit_native::Open::ok) return; // VM busy: next offer
    classic57_tried[classic57_ntried++] = id;
    const bool fitted = rt.hkgear57_fit(vm, id, false, "classic");
    log("WRISTCLASSIC57 fit actor=%08x appearance=%u fitted=%d", id, appearance, int(fitted));
}

bool equipped(uintptr_t source, unsigned ability, kja_e08::Item& out, uint16_t& uses) {
    auto& rt = kja_enemy::runtime;
    for (unsigned slot : {0x80u, 0x100u}) {
        const auto item = rt.hk47_slot(source, slot);
        if (!item) continue;
        if ((policy::native_hk(ability) || ability == policy::bolt) && classic57_utility(source,item,ability,out,uses)) return true; // WRISTCLASSIC57 + HKBOLT57
        if (ability == policy::hkStun) continue; // the stun comes only from the utility
        if (policy::native_hk(ability)) {
            kja_hk47kit01::Ability tool{};
            if (!rt.hk47_device(item, 0, tool) || tool != (ability==policy::hkRocket?kja_hk47kit01::Ability::rocket:kja_hk47kit01::Ability::flame) ||
                !rt.hk47_equipped(source, item, 0, tool)) continue;
        } else {
            const auto stats = field<uintptr_t>(source, 0x1198);
            const auto& device = bhgear02_host::devices[ability - 1];
            const auto tag = field<const char*>(item, 0x28);
            if (!stats || !(device.slots & slot) || field<uint32_t>(item, 0x0c) != device.base ||
                !bhgear02_host::tag_matches(ability-1,tag) ||
                !bhgear02_host::learned(stats,ability-1,
                    companionkit181::identify(field<uint32_t>(source,4))!=companionkit181::Role::None)) continue;
        }
        const auto prop = rt.ek04_item_property(item, 0);
        if (!prop || field<uint16_t>(prop,0) != 10 ||
            field<uint16_t>(prop,6) != 6 || field<uint8_t>(prop,17) != 255 ||
            !field<uint8_t>(prop,12)) continue;
        const auto secondary = rt.ek04_item_property(item, 1);
        bool stockFlame = false;
        if (secondary && ability == policy::hkFlame && field<uint16_t>(secondary,0) == 57 &&
            !rt.ek04_item_property(item, 2)) {
            const auto* tag = field<const char*>(item, 0x28);
            const auto subtype = field<uint16_t>(secondary, 2);
            stockFlame = tag && ((subtype == 78 && !_stricmp(tag, "d_device_03")) ||
                                (subtype == 79 && !_stricmp(tag, "g_i_drdutldev006")));
        }
        if (secondary && !stockFlame) continue;
        const auto spell = field<uint16_t>(prop,2);
        const auto row = kja_item_native::row(spell);
        if (!row || !kja_item_native::script_is(row, ability == policy::hkRocket ?
                "k_sup_grenade" : ability==policy::hkFlame?"k_sup_droid":"kja_bhselect")) continue;
        if (!reinterpret_cast<bool(__thiscall*)(uintptr_t,uintptr_t,int,int)>(0x5d2f80)(source,item,0,0))
            continue;
        out = {field<uint32_t>(item,0x14),0,spell,true};
        if (rt.hk_flame_uses(out, uses) && uses >= 1 && uses <= (stockFlame ? 10u : ability == policy::hkFlame ? 8u : 3u)) return true;
    }
    return false;
}

bool target_ok(uint32_t id, uint32_t target, uintptr_t victim, const nat::Facts& from,
               unsigned ability) {
    nat::Facts to{};
    if (!victim || !target || target == id || !safe(target, to) ||
        !nat::is_enemy(target, id) || !visible(id, target)) return false;
    const auto fx = kja_enemy::runtime.read_effects(victim);
    if (ability == policy::hook && (fx & (kja_stun::hold_bits | KJA_NPC_E_KNOCKDOWN))) return false;
    const float dx = to.feet.x-from.feet.x, dy = to.feet.y-from.feet.y, dz = to.feet.z-from.feet.z;
    // The player's flame and rocket are stock spells (droid flame thrower, Mira's rocket) with their own reach.
    const float reach = std::sqrt(policy::distance2(dx,dy,dz));
    if (id == player && (ability == policy::flame || ability == policy::rocket)) {
        if (reach > (ability == policy::flame ? 8.f : 28.f)) return false;
    } else if (!policy::in_range(ability, reach)) return false;
    const bool hunter=companionkit181::identify(id)!=companionkit181::Role::None;
    if (hunter && !companionkit181::enemy_target(id,player,target,
            kja_companion_native::member(target),nat::is_enemy(id,target))) return false;
    if (!policy::native_hk(ability) && !hunter) return true;
    if (!kja_companion_native::member(id)) return true;
    if (target == player || kja_companion_native::member(target)) return false;
    for (int i = -1; i < 3; ++i) {
        const auto ally = i < 0 ? player : kja_companion_native::member_raw(i);
        if (!ally || ally == policy::invalid || ally == id) continue;
        nat::Facts friendly{};
        if (!nat::facts(ally, friendly, false)) return false;
        if (friendly.area != area || friendly.hp <= 0) continue;
        const float x=friendly.feet.x-from.feet.x, y=friendly.feet.y-from.feet.y, z=friendly.feet.z-from.feet.z;
        const bool clear = (ability==policy::hkRocket || ability==policy::rocket) ? policy::clear_party_rocket(dx,dy,dz,x,y,z) :
            kja_hk47kit01::flame_corridor(dx,dy,dz,x,y,z);
        if (!clear) return false;
    }
    return true;
}

#include "bhfxpull03_classic_v001.inl"

#include "bhfxpull03_burst_v001.inl"
#include "bhfxpull03_cable_v001.inl"
#include "playerjet148_classic.inl"

void abort_owned(uintptr_t source, const policy::Cast& record) {
    // Match current owned 0x2e (the caller checks its identity). Same cleanup
    // used by the native failed-cast branch. RunActions removes just this node.
    if (!record.committed && field<int>(source,0x1074)) {
        field<int>(source,0x1074) = 0;
        using Clean = void(__thiscall*)(uintptr_t);
        reinterpret_cast<Clean>(0x589bf0)(source);
        reinterpret_cast<Clean>(0x589c30)(source);
    }
}

#include "bobaflight139_classic_v001.inl"

// The HK stun -> disengage -> rocket / bolt burst in Classic (patch_hkcycle57c_v001 docstring).
namespace hkcycle57c {
namespace w = kja_testkit_native;
bool on = true;
constexpr uint64_t confirmMs = 2500; // hktactic181::escapeRetryMs (JA HKCYCLE57 stunWaitMs)
constexpr uint64_t turnMs = 6000; // a seen stun waits this long for the HK's next free turn
constexpr uint64_t burstMs = 6000; // the run away + rocket cast (spells.2da 190: conj 170 + cast 1330 ms) + bolt
constexpr float awayM = 8.f; // hk147 rocket_range minimum (JA HKCYCLE57 burstBand)
struct Hk {
    uint32_t id = 0, target = 0;
    uint64_t castAt = 0, seenAt = 0, burstAt = 0;
    unsigned used = 0;
    static unsigned key(unsigned a) { return a == policy::hkRocket ? 1u : a == policy::rocket ? 2u : a == policy::bolt ? 4u : 0u; }
    bool allowed(unsigned a) const { const auto k = key(a); return k && !(used & k) && !((k & 3u) && (used & 3u)); }
};
Hk hks[16]{};
Hk* find(uint32_t id, bool make) {
    Hk* free = nullptr;
    for (auto& h : hks) { if (h.id == id) return &h; if (!free && !h.id) free = &h; }
    if (!make || !free) return nullptr;
    *free = {}; free->id = id; return free;
}
void end(Hk& h, const char* why, uint64_t now) {
    log("HKCYCLE57C state=RANGED actor=%08x target=%08x reason=%s ms=%u used=%u", h.id, h.target, why,
        unsigned(now - h.castAt), h.used);
    h = {};
}
void cast(uint32_t id, uint32_t target, uint64_t now) {
    if (!on) return;
    auto* h = find(id, true);
    if (!h || h->burstAt) return; // one cycle at a time
    h->target = target; h->castAt = now; h->seenAt = 0;
    log("HKCYCLE57C stun_cast actor=%08x target=%08x wait_ms=%u", id, target, unsigned(confirmMs));
}
void poll(uint64_t now) {
    for (auto& h : hks) {
        if (!h.id || !h.castAt || h.burstAt) continue;
        if (!on || !nat::creature(h.id)) { end(h, "gone", now); continue; }
        if (!h.seenAt) {
            const auto victim = nat::creature(h.target);
            if (victim && (kja_enemy::runtime.read_effects(victim) & kja_stun::hold_bits)) {
                h.seenAt = now;
                log("HKCYCLE57C stun_seen actor=%08x target=%08x ms=%u", h.id, h.target, unsigned(now - h.castAt));
            } else if (now - h.castAt >= confirmMs) end(h, "timeout", now);
        } else if (now - h.seenAt >= turnMs) end(h, "no_turn", now);
    }
}
// ActionMoveAwayFromObject(target, TRUE, awayM) on the HK (hk47tactic181_host hk47tactic_retreat, own distance).
bool retreat(uintptr_t source, uint32_t actor, uint32_t target) {
    w::Vm vm{};
    if (w::open(vm) != w::Open::ok) return false;
    constexpr int moveAway = 23;
    uint32_t mode = 0, self = 0;
    bool staged = false, attempted = false;
    __try {
        __try {
            const auto handler = reinterpret_cast<const uintptr_t*>(vm.table)[moveAway];
            if (w::depth(vm) != 0 || handler < 0x401000 || handler >= 0x900000 ||
                memcmp(reinterpret_cast<const void*>(0x6fda00), "\x55\x8b\xec\x51\x89\x4d\xfc\x51", 8)) return false;
            mode = w::at<uint32_t>(vm.cmds, 4);
            self = w::at<uint32_t>(vm.cmds, 8);
            staged = true;
            w::at<uint32_t>(vm.cmds, 4) = 1;
            w::at<uint32_t>(vm.cmds, 8) = actor;
            using PushFloat = int(__thiscall*)(uintptr_t, float);
            attempted = reinterpret_cast<PushFloat>(0x6fda00)(vm.vm, awayM) &&
                w::push_int(vm, 1) && w::push_object(vm, target) && w::run(vm, moveAway, 3) >= 0;
        } __finally {
            if (staged) {
                w::at<uint32_t>(vm.cmds, 4) = mode;
                w::at<uint32_t>(vm.cmds, 8) = self;
                w::restore(vm, 0);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return attempted && nat::queue_head(source) != kja_npc_core::HEAD_EMPTY;
}
// offer: true = stop (the HK was just sent away). Burst = the HK's burst record while RANGED_BURST runs.
bool step(uintptr_t source, uint32_t id, uint32_t target, uint64_t now, Hk*& burst) {
    burst = nullptr;
    auto* h = on ? find(id, false) : nullptr;
    if (!h || !h->castAt) return false;
    if (h->seenAt && !h->burstAt) {
        if (target != h->target) { end(*h, "target", now); return false; }
        const bool moved = retreat(source, id, target);
        h->burstAt = now;
        log("HKCYCLE57C state=DISENGAGE actor=%08x target=%08x reason=stun ms=%u run=1 away_m=%.1f moved=%d", id, target,
            unsigned(now - h->seenAt), double(awayM), int(moved));
        return moved;
    }
    if (!h->burstAt) return false;
    if (now - h->burstAt >= burstMs || target != h->target || (h->used & 4u)) {
        end(*h, now - h->burstAt >= burstMs ? "burst_done" : target != h->target ? "target" : "burst_done", now);
        return false;
    }
    burst = h;
    return false;
}
}

int dispatch(uintptr_t source, uintptr_t action) {
    if (!enabled || !source || !action || GetCurrentThreadId() != game_thread) return -1;
    __try {
        if (field<uint32_t>(action,0) != 0x2e || field<uint16_t>(action,0x6e) < 7) return -1;
        const auto id = field<uint32_t>(source,4);
        const auto target = field<uint32_t>(action,0x44);
        const auto item = field<uint32_t>(action,0x38);
        const auto property = field<uint32_t>(action,0x3c);
        const int flightResult=dispatchFlight(source,action,id,item,property);
        if (flightResult>=0) return flightResult;
        if (companionkit181::identify(id)!=companionkit181::Role::None && !companionkit181::ai_owns(id)) {
            for (auto& record : actors) {
                auto& cast=record.cast;
                if (source!=record.source || !cast.same(id,target,item,property) ||
                    (record.action && record.action!=action)) continue;
                if (!cast.committed) abort_owned(source,cast);
                cast.ability=0;
                return 3;
            }
        }
        const int playerResult=playerJetClassic(source,action,id,item,property);
        if (playerResult>=0) return playerResult;
        for (auto& record : actors) {
            auto& cast = record.cast;
            if (source != record.source || !cast.same(id,target,item,property) ||
                (record.action && record.action != action)) continue;
            if (dispatching) return 1;
            record.action = action;
            if (nativeClassicPaused()) return 1;
            if (!cast.committed) {
                nat::Facts from{};
                kja_e08::Item device{};
                uint16_t charges = 0;
                const auto scene = kja_script::read();
                const auto c = nat::creature(id), t = nat::creature(target);
                const bool valid = nativeClassicRunning() && !fault && classicNow() <= cast.deadline &&
                    (companionkit181::identify(id)==companionkit181::Role::None ||
                     (id!=player && companionkit181::ai_owns(id))) &&
                    kja_script::reason(scene,true) == KJA_SCRIPT_NONE &&
                    c == source && t == record.victim && safe(id,from) &&
                    !(kja_enemy::runtime.read_effects(source) & (kja_stun::hold_bits | KJA_NPC_E_KNOCKDOWN)) &&
                    (assigned(source,id) & policy::bit(cast.ability)) && target_ok(id,target,t,from,cast.ability) &&
                    equipped(source,cast.ability,device,charges) && device.item == item &&
                    device.property == property && device.spell == cast.spell;
                if (!valid) {
                    abort_owned(source, cast);
                    log("BHABILCLASS02 classic terminal actor=%08x target=%08x item=%08x ability=%u cancelled=1",
                        id,target,item,cast.ability);
                    cast.ability = 0;
                    return 3;
                }
                uintptr_t round = 0, afterRound = 0;
                const auto before = kja_enemy::runtime.hk47_cast_count(source,round);
                dispatching = true;
                int result = 3;
                __try { result = kja_item_runtime::original(source,action); }
                __finally { dispatching = false; }
                if (!record.wristTried && result==1 &&
                    (cast.ability==policy::flame || cast.ability==policy::hook)) {
                    record.wristTried=true;
                    ch::sound(cast.ability==policy::flame?"mgs_turbdwn02":"k18_click",from.feet);
                }
                if (!record.wristTried && result==1 &&
                    (cast.ability==policy::bolt || cast.ability==policy::rocket) &&
                    nat::creature(id)==source) {
                    record.wristTried=true;
                    ch::sound("k18_click",from.feet);
                    const auto cc=nat::client_creature(source);
                    const auto gob=cc?nat::gob_of(cc):0;
                    const auto* clip=kja_bhfx_wrist::name(module,id,
                        cast.ability==policy::rocket?6u:8u,gob);
                    if (clip) {
                        const bool played=kja_droid_native::play(gob,clip,0,GetTickCount64(),record.wrist);
                        log("BHFXPULL03 clip mode=classic actor=%08x target=%08x item=%08x expected_cast=%u name=%s played=%d",
                            id,target,item,before+1u,clip,int(played));
                    }
                }
                if (nat::creature(id) == source) {
                    const auto after = kja_enemy::runtime.hk47_cast_count(source,afterRound);
                    uint16_t left = charges;
                    if (round && round == afterRound && after == before + 1u &&
                        kja_enemy::runtime.hk_flame_uses(device,left) && cast.debit(before,after,charges,left)) {
                        bool effect = false;
                        if (!policy::native_hk(cast.ability) && nat::creature(target) == t &&
                            target_ok(id,target,t,from,cast.ability)) {
                            const auto move = cast.ability == policy::hook ? calokit01_native::Grapnel :
                                cast.ability == policy::bolt ? calokit01_native::Bolt :
                                cast.ability == policy::flame ? calokit01_native::Flame : calokit01_native::Rocket;
                            bool pullPassed = false;
                            effect = calokit01_native::nativeImpact(id,target,area,move,target == player,
                                &pullPassed,after,true,move==calokit01_native::Bolt?1u:0u);
                            if (effect && move==calokit01_native::Bolt) {
                                classic_burst(cast,source,t,after,from.hp);
                                log("BHFXPULL03 pulse mode=classic actor=%08x target=%08x item=%08x cue=%u pulse=1 resolved=1",
                                    id,target,item,after);
                            }
                            if (pullPassed) classic_pull(cast,source,t,after);
                        }
                        log("BHABILCLASS02 classic cast actor=%08x target=%08x item=%08x spell=%u ability=%u before=%u after=%u impact_resolved=%d native_script=%d cue=%u",
                            id,target,item,cast.spell,cast.ability,unsigned(charges),unsigned(left),int(effect),
                            int(policy::native_hk(cast.ability)),after);
                        if (cast.ability == policy::hkStun) hkcycle57c::cast(id,target,classicNow());
                    } else if (round && round == afterRound && after == before + 1u) {
                        cast.committed = true;
                        log("BHABILCLASS02 classic unverified_debit actor=%08x target=%08x item=%08x",id,target,item);
                    }
                }
                if (result != 1 && result != 4) cast.ability = 0;
                return result;
            }
            const int result = kja_item_runtime::original(source,action);
            if (result != 1 && result != 4) {
                log("BHABILCLASS02 classic recovered actor=%08x target=%08x item=%08x result=%d",id,target,item,result);
                cast.ability = 0;
            }
            return result;
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
        return 3;
    }
    return -1;
}

void offer(uint32_t id, uint64_t now) {
    if (!id || id == player || flightReserves(id)) return;
    const auto source = nat::creature(id);
    nat::Facts f{};
    if (!source || !safe(id,f) || f.head != kja_npc_core::HEAD_EMPTY || !f.combat_state ||
        (kja_enemy::runtime.read_effects(source) & (kja_stun::hold_bits | KJA_NPC_E_KNOCKDOWN))) return;
    const auto round = field<uintptr_t>(source,0x10dc);
    if (!round || field<int>(round,0xa84) || field<int>(source,0x1074)) return;
    classic57_fit(source,id); // Hostile HKs get the built-in utility in Classic too
    kja_enemy::runtime.boba57_offer(id, module); // Generic bounty hunters get their wrist devices in Classic too
    kja_enemy::runtime.heavy57_offer(id, module); // The heavy repeater roll in Classic too
    kja_enemy::runtime.power57_offer(id); // Retail Power Blast / Sniper Shot feats, used by the retail AI
    kja_enemy::runtime.gren57_offer(id, module); // SUPPLY57 in Classic + the retail grenade talents
    const auto mask = assigned(source,id);
    if (!mask) return;
    auto target = field<uint32_t>(source,0x548); // Native GetAttackTarget.
    if (!object_id(target) || target==id) target=field<uint32_t>(source,0x550); // Attempted target.
    if ((!object_id(target) || target==id) && companionkit181::identify(id)!=companionkit181::Role::None) {
        const auto leader=nat::creature(player);
        target=leader ? field<uint32_t>(leader,0x548) : policy::invalid;
    }
    if (!target || target == policy::invalid) return;
    const auto victim = nat::creature(target);
    if (!victim) return;
    hkcycle57c::Hk* burst57 = nullptr;
    if (hkcycle57c::step(source,id,target,now,burst57)) return;

    Actor* record = nullptr;
    for (auto& entry : actors) {
        if (entry.source == source && entry.cast.actor == id) {
            if (entry.cast.ability || (now < entry.next && !burst57)) return;
            record = &entry;
            break;
        }
        if (!record && !entry.cast.ability && now >= entry.next) record = &entry;
    }
    if (!record) return;
    const unsigned order[] = {policy::hkStun,policy::hkFlame,policy::hkRocket,policy::flame,policy::rocket,policy::hook,policy::bolt};
    for (auto ability : order) {
        kja_e08::Item tool{};
        uint16_t charges = 0;
        if (!(mask & policy::bit(ability)) || !target_ok(id,target,victim,f,ability) ||
            !equipped(source,ability,tool,charges) || (burst57 && !burst57->allowed(ability))) continue;
        *record = {{id,target,tool.item,tool.property,tool.spell,now+5000,ability},source,victim,0,now+12000};
        const auto queued = reinterpret_cast<kja_droidwheel_exec::Queue>(0x5648d0)(
            source,tool.item,tool.property,0,0.f,0.f,0.f,target,0,0,0,0);
        if (!queued) record->cast.ability = 0;
        if (burst57 && queued) {
            if (!burst57->used) log("HKCYCLE57C state=RANGED_BURST actor=%08x target=%08x ms=%u", id, target, unsigned(now - burst57->burstAt));
            burst57->used |= hkcycle57c::Hk::key(ability);
            log("HKCYCLE57C burst actor=%08x target=%08x ability=%u used=%u", id, target, ability, burst57->used);
        }
        log("BHABILCLASS02 classic offer module=%s actor=%08x target=%08x item=%08x ability=%u charges=%u queued=%d",
            module,id,target,tool.item,ability,unsigned(charges),int(queued != 0));
        return;
    }
}


// The AC-PT walker joins the 233tel merc group once per save, in both modes (patch_walker57_v001 docstring).
namespace walkseq57 { bool release_pending(const kja_testkit_native::Vm&); }
namespace walker57 {
namespace w = kja_testkit_native;
bool on=true; char module_name[17]="233tel", resref[17]="kja_acpt_walker", global[33]="KJA_ACPT_WALKER", watch[33]="233_mercc";
kja_vec3 point{511.743805f,248.448517f,108.841576f}; float yaw_deg=156.486773f; unsigned delay_ms=3000;
uint32_t seen_visit=~0u, seen_area=0, walker=0; uint64_t due=0, poll=0; bool done=false;
// K2 autobalance scaled the walker's base HP at spawn
// 400 -> 2400 = x6); put a walker whose base HP is exactly template_hp * k back to template_hp, current HP keeping its fraction.
int template_hp=400; // [walker57] template_hp (0 = off)
uintptr_t walkhp58_creature(uint32_t id){
    __try{const uintptr_t app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);void* server=app?*reinterpret_cast<void**>(app+8):nullptr;
        return server?reinterpret_cast<uintptr_t(__thiscall*)(void*,uint32_t)>(0x51c100)(server,id):0;}
    __except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
// to-hit / armour / damage / saves).
// (418).
// first hostile frame; current HP keeps its fraction (never healed); at most 8 writes per visit.

int target_hp=900; // [walker57] target_hp (0 = off)
uint32_t hp_pending=0; unsigned hp_tries=0,hp_writes=0,hp_miss=0; uint64_t hp_poll=0; bool hp_ok_logged=false,hp_force=false; const char* hp_why="load";
bool hp_enforce(uint32_t id){ // false = stop polling
    if(target_hp<=0||!id)return false;
    if(!kja_scaleall::qualify()){log("WALKHP58 refused: SCALEALL01 natives do not match this exe");return false;}
    const uintptr_t c=walkhp58_creature(id);kja_scaleall::Raw r{};
    if(!c||!kja_scaleall::read_raw(c,id,r)){++hp_miss;
        if(hp_miss==1||hp_miss%60==0)log("WALKHP58 v002 walker=%08x unreadable try=%u miss=%u why=%s",id,hp_tries,hp_miss,hp_why);
        return hp_miss<120;}
    hp_miss=0;
    const int k=kja_scaleall::k_of(r.set,r.pcl);
    if(r.cur<=0){log("WALKHP58 v002 done walker=%08x dead set=%d max=%d writes=%u",id,r.set,r.max,hp_writes);return false;}
    if(r.max==target_hp){if(!hp_ok_logged){hp_ok_logged=true;hp_force=false;
        log("WALKHP58 v002 keep walker=%08x set=%d pcl=%d k=%d base=%d max=%d cur=%d why=%s writes=%u",id,r.set,r.pcl,k,r.e4,r.max,r.cur,hp_why,hp_writes);}
        return true;}
    if((r.pcl<=0&&!hp_force)||r.max<=0||r.max>32767){if(hp_tries%60==1)log("WALKHP58 v002 wait walker=%08x set=%d pcl=%d base=%d max=%d cur=%d try=%u why=%s",
        id,r.set,r.pcl,r.e4,r.max,r.cur,hp_tries,hp_why);return true;}
    if(hp_writes>=8){log("WALKHP58 v002 gave up walker=%08x max=%d target=%d writes=%u",id,r.max,target_hp,hp_writes);return false;}
    kja_scaleall::Plan p{};const int con=r.max-r.e4;p.max=target_hp;p.e4=target_hp-con;
    if(p.e4<1||p.max<1){log("WALKHP58 v002 refused walker=%08x con=%d target=%d",id,con,target_hp);return false;}
    const long long q=(long long)r.cur*p.max+r.max-1;p.cur=int(q/r.max);if(p.cur>p.max)p.cur=p.max;if(r.cur>0&&p.cur<1)p.cur=1;p.change=true;
    const int wr=kja_scaleall::write_raw(c,r,p);++hp_writes;
    log("WALKHP58 v002 set walker=%08x set=%d pcl=%d k=%d base=%d->%d max=%d->%d cur=%d->%d why=%s try=%u write=%u result=%s",
        id,r.set,r.pcl,k,r.e4,p.e4,r.max,p.max,r.cur,p.cur,hp_why,hp_tries,hp_writes,wr==0?"rescaled":wr==1?"readback_restored":"exception");
    hp_why="late_scale";hp_ok_logged=true;hp_force=false; // a later write means K2 changed it again
    return true;
}
void hp_start(uint32_t id,const char* why){hp_pending=id;hp_tries=hp_writes=hp_miss=0;hp_ok_logged=false;hp_force=false;hp_poll=0;hp_why=why;}
// GetObjectByTag(tag, nth) 200. The walker's tag is its resref.
bool tagged(const w::Vm& v,const char* tag,int nth,uint32_t& id){
    const int d=w::depth(v);bool ok=false;char b[33]{};w::ExoStr s{};w::copy_name(b,tag,s);id=w::invalid_object;
    __try{ok=w::push_int(v,nth)&&w::push_string(v,&s)&&w::run(v,200,2)>=0&&w::pop_object(v,&id);}__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    w::restore(v,d);return ok&&w::depth(v)==d&&id&&id!=w::invalid_object;
}
// One object in, one int out: GetStandardFaction 713, GetIsDead 140 (StackPopInteger 0x6fd9a0, as console01_native::plot).
bool ask(const w::Vm& v,int routine,uint32_t id,int& out){
    const int d=w::depth(v);bool ok=false;out=-1;
    __try{ok=w::push_object(v,id)&&w::run(v,routine,1)>=0&&reinterpret_cast<int(__thiscall*)(uintptr_t,int*)>(0x6fd9a0)(v.vm,&out)!=0;}
    __except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    w::restore(v,d);return ok&&w::depth(v)==d;
}
// ChangeToStandardFaction(id, STANDARD_FACTION_HOSTILE_1) 412.
bool hostile(const w::Vm& v,uint32_t id){
    const int d=w::depth(v);bool ok=false;
    __try{ok=w::push_int(v,1)&&w::push_object(v,id)&&w::run(v,412,2)>=0;}__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    w::restore(v,d);return ok&&w::depth(v)==d;
}
// The retail AI fires the walker's 185 rockets only in NPC_AISTYLE_GRENADE_THROWER (4) (k_inc_generic
// GN_GetGrenadeTalent; 185 has no talent category). GetNPCAIStyle 705 / SetNPCAIStyle 707 (object, style).
void grenade_style(const w::Vm& v,uint32_t id){
    int before=-1;ask(v,705,id,before);
    if(before==4)return;
    const int d=w::depth(v);bool ok=false;
    __try{ok=w::push_int(v,4)&&w::push_object(v,id)&&w::run(v,707,2)>=0;}__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    w::restore(v,d);int after=-1;ask(v,705,id,after);
    log("WALKER57 ai_style walker=%08x %d->%d set=%d",id,before,after,int(ok));
}
void follow(const w::Vm& v,uint64_t now){
    if(!walker||now<poll)return; poll=now+1000;
    if(walkseq57::release_pending(v))return; // dialogue close owns combat release
    int mine=-1,dead=0;
    if(!ask(v,713,walker,mine)||mine<0||(ask(v,140,walker,dead)&&dead==1)||mine!=5){walker=0;return;} // gone, dead or already turned
    uint32_t lead=0;int theirs=-1,lead_dead=0;const bool found=tagged(v,watch,0,lead);
    if(found){ask(v,713,lead,theirs);ask(v,140,lead,lead_dead);}
    if(found&&theirs==5&&lead_dead!=1)return; // the mercs are still neutral
    const bool ok=hostile(v,walker);int after=-1;ask(v,713,walker,after);
    log("WALKER57 hostile walker=%08x leader=%s %08x leader_faction=%d leader_dead=%d changed=%d faction=%d",
        walker,found?watch:"none",found?lead:0u,theirs,lead_dead,int(ok),after);
    if(target_hp>0){ // Re-assert on the first hostile frame (any pcl)
        if(hp_pending!=walker)hp_start(walker,"hostile");
        else{hp_why="hostile";hp_ok_logged=false;hp_poll=0;}
        hp_force=true;}
    walker=0;
}
void step(uint32_t area_now,uint32_t visit_now,const char* mod,bool gone,bool dead_player){
    if(!on||gone||dead_player||!mod||_stricmp(mod,module_name))return;
    const uint64_t now=GetTickCount64();
    if(seen_visit!=visit_now||seen_area!=area_now){seen_visit=visit_now;seen_area=area_now;due=now+delay_ms;poll=0;done=false;walker=0;hp_pending=0;return;}
    if(hp_pending&&now>=hp_poll){hp_poll=now+1000;++hp_tries;if(!hp_enforce(hp_pending))hp_pending=0;}
    if(now<due||(done&&!walker))return;
    if(!console01_native::qualified()){if(!done)log("WALKER57 refused: console01 pins do not match this exe");done=true;walker=0;return;}
    w::Vm v{};if(w::open(v)!=w::Open::ok||!kja_sabergui_native::globals_handlers(v)){due=now+250;return;} // VM busy: retry
    if(done){follow(v,now);return;}
    done=true;int before=-1;
    if(!kja_sabergui_native::vm_get_number(v,global,before)){log("WALKER57 refused: %s unreadable",global);return;}
    if(before!=0){uint32_t id=0;if(tagged(v,resref,0,id)){walker=id;grenade_style(v,id);hp_start(id,"load");}  
        log("WALKER57 skip %s=%d (spawned before in this save) walker=%08x",global,before,walker);follow(v,now);return;}
    int flag=-1;
    if(!kja_sabergui_native::vm_set_number(v,global,1)||!kja_sabergui_native::vm_get_number(v,global,flag)||flag!=1){
        log("WALKER57 refused: %s reads %d after writing 1 (globalcat.2da without the WALKER57 row?); no spawn",global,flag);return;}
    uint32_t id=0;const bool made=console01_native::spawn(v,resref,point,yaw_deg*float(kja_pose::pi)/180.f,id);
    int after=-1;if(!made)kja_sabergui_native::vm_set_number(v,global,0);kja_sabergui_native::vm_get_number(v,global,after);
    log("WALKER57 spawn module=%s resref=%s point=(%.2f,%.2f,%.2f) yaw=%.1f id=%08x made=%d %s=%d->%d wrote=%d",
        mod,resref,point.x,point.y,point.z,yaw_deg,made?id:0u,int(made),global,before,after,int(made&&after==1));
    if(made){walker=id;grenade_style(v,id);hp_start(id,"spawn");follow(v,now);}  
}
void configure(const wchar_t* ini){
    on=GetPrivateProfileIntW(L"walker57",L"enabled",0,ini)!=0; // (v0.2.25): code default off
    log("WALKOFF57 walker57 enabled=%d (v0.2.25 code default 0: the walker waits until it is tuned; [walker57] enabled=1 turns it on)",int(on));
    delay_ms=GetPrivateProfileIntW(L"walker57",L"delay_ms",3000,ini);
    template_hp=int(GetPrivateProfileIntW(L"walker57",L"template_hp",400,ini)); // (0 = off)
    target_hp=int(GetPrivateProfileIntW(L"walker57",L"target_hp",900,ini)); // (0 = off)
    log("WALKHP58 v002 config target_hp=%d",target_hp);
    wchar_t b[32]{};
    GetPrivateProfileStringW(L"walker57",L"x",L"511.743805",b,32,ini);point.x=float(_wtof(b));
    GetPrivateProfileStringW(L"walker57",L"y",L"248.448517",b,32,ini);point.y=float(_wtof(b));
    GetPrivateProfileStringW(L"walker57",L"z",L"108.841576",b,32,ini);point.z=float(_wtof(b));
    GetPrivateProfileStringW(L"walker57",L"yaw_deg",L"156.486773",b,32,ini);yaw_deg=float(_wtof(b));
    seen_visit=~0u;walker=0;done=false;hp_pending=0;
}
}

// The 233tel Mercenary Commander keeps the plot flag RIDER57 test builds set on mount
// (saves made then carry Plot=1; RIDER57 is gone and the walker is off, so nothing clears it): clear it once per visit.
namespace mercplot63 {
namespace w = kja_testkit_native;
bool on=true; const char module_name[]="233tel", tag[]="233_mercc";
uint32_t seen_visit=~0u, seen_area=0; uint64_t due=0; bool done=false, held=false;
void step(uint32_t area_now,uint32_t visit_now,const char* mod,bool gone,bool dead_player){
    if(!on||gone||dead_player||!mod||_stricmp(mod,module_name))return;
    const uint64_t now=GetTickCount64();
    if(seen_visit!=visit_now||seen_area!=area_now){seen_visit=visit_now;seen_area=area_now;due=now+2000;done=false;held=false;return;}
    if(kja_enemy::rider57_hold){if(!held)log("MERCPLOT63 wait: seated in the walker (Plot stays while he rides; re-check at the seat release)");held=true;return;}
    if(held){held=false;done=false;due=now+500;log("MERCPLOT63 seat released (dismount / handback): re-check the plot flag in 0.5 s");return;}
    if(done||now<due)return;
    // The seated wait is above (re-checks after the seat release instead of giving up for the visit)
    if(!console01_native::qualified()){done=true;log("MERCPLOT63 refused: console01 pins do not match this exe");return;}
    w::Vm v{};if(w::open(v)!=w::Open::ok||!kja_sabergui_native::globals_handlers(v)){due=now+250;return;} // VM busy: retry
    done=true;uint32_t id=0;
    if(!walker57::tagged(v,tag,0,id)){log("MERCPLOT63 none: %s not in this area",tag);return;}
    int dead=0,before=-1,after=-1;walker57::ask(v,140,id,dead);walker57::ask(v,455,id,before);
    if(dead==1||before!=1){log("MERCPLOT63 keep id=%08x dead=%d plot=%d",id,dead,before);return;}
    const int d=w::depth(v);bool ok=false;
    __try{ok=w::push_int(v,0)&&w::push_object(v,id)&&w::run(v,456,2)>=0;}__except(EXCEPTION_EXECUTE_HANDLER){ok=false;} // SetPlotFlag(o,0)
    w::restore(v,d);walker57::ask(v,455,id,after);
    log("MERCPLOT63 clear id=%08x tag=%s plot=%d->%d set=%d module=%s",id,tag,before,after,int(ok),mod);
}
void configure(const wchar_t* ini){
    on=GetPrivateProfileIntW(L"mercplot63",L"enabled",1,ini)!=0;seen_visit=~0u;done=false;held=false;
    log("MERCPLOT63 config v003 enabled=%d module=%s tag=%s",int(on),module_name,tag);
}
}

// The AC-PT walker intro before Bao-Dur's mercenary line in 233tel (patch_walkseq57_v001 docstring).
#include "approved_scene_v002.h"
namespace walkseq57 {
namespace w = kja_testkit_native;
bool on=true,test=false; char module_name[17]="233tel", global[33]="KJA_WALKSEQ57", trig[33]="233_mercc_talk", walker_tag[33]="kja_acpt_walker"; // The talk trigger
unsigned wait_ms=4000,start_ms=3500,cap_ms=25000;
// Global phases are owned by WALKSEQ57 and its dialogue callbacks.
enum Phase { Armed=1, Done=3, Pre=6, WalkPending=7, TalkPending=8, FirstLine=9,
             Wide=10, AttackSelected=11, Walking=12, Arrived=13, Interrupted=14,
             TalkAfterSkip=15, ReleaseAttack=16, ReleasePeaceful=17 };
uint32_t seen_visit=~0u,seen_area=0;
uint64_t poll=0, scene_clock=1, last_tick=0, requested_at=0, wait_until=0, trace_at=0;
int state=-1;
bool seen_conversation=false, left_after_failure=false;
uint32_t scene_walker=0;
// Movement admission is deliberately closed.
// No approved per-chain pose/sole provider is available in this candidate.
struct StandAnchor {
    bool valid=false;
    uint32_t actor=0,area=0,visit=0;
    uintptr_t creature=0;
    uint64_t sequence=0;
    kja_vec3 start{};
    float yaw=0.f;
} stand;
bool stand_live(){
    return stand.valid&&stand.area==seen_area&&stand.visit==seen_visit&&
        stand.actor==scene_walker&&nat::creature(stand.actor)==stand.creature&&
        approved57::owned&&approved57::owns(stand.actor);
}
// This is not a tuning switch: opening requires the contact/pose adapter and its
// exact source/asset, support, chain, readback and event gates. No INI bypass.
constexpr bool contact_path_qualified=false;
struct WalkProgress {
    bool at_start=false, moved=false;
    uint64_t last_motion=0, settled=0;
    kja_vec3 last{};
    bool sample(kja_vec3 p,kja_vec3 start,kja_vec3 post,uint64_t now,unsigned hold) {
        const float from_start=std::hypot(p.x-start.x,p.y-start.y);
        if(!at_start){
            if(from_start<=.8f){at_start=true;last=p;last_motion=now;}
            return false;
        }
        moved=moved||from_start>1.f;
        if(std::hypot(p.x-last.x,p.y-last.y)>.12f){last=p;last_motion=now;}
        if(!moved||std::hypot(p.x-post.x,p.y-post.y)>1.2f){settled=0;return false;}
        if(!settled)settled=now;
        return now-settled>=hold;
    }
} progress;
// Walk-up S -> post, scene clock for the host camera.
const kja_vec3 wk_s{511.743805f,248.448517f,108.841576f},wk_q{505.525238f,250.039169f,108.889999f}; // His route end
unsigned arrive_hold_ms=1500,stuck_ms=3000; bool scene_cam=true;
// 233_mercc_talk polygon, world x/y (233tel.git, READ FROM DATA; survey_walkseq57_v001).
const float talk_poly[4][2]={{494.52f,261.93f},{510.95f,261.60f},{511.00f,273.49f},{497.36f,271.20f}};
bool in_talk(float x,float y){bool in=false;for(int i=0,j=3;i<4;j=i++){const float* a=talk_poly[i];const float* b=talk_poly[j];
    if(((a[1]>y)!=(b[1]>y))&&(x<(b[0]-a[0])*(y-a[1])/(b[1]-a[1])+a[0]))in=!in;}return in;}
// StackPopInteger 0x6fd9a0 (as walker57::ask).
bool pop_int(const w::Vm& v,int& out){return reinterpret_cast<int(__thiscall*)(uintptr_t,int*)>(0x6fd9a0)(v.vm,&out)!=0;}
// No arguments, one int out: GetIsConversationActive 701, GetPartyMemberCount 126.
bool release_pending(const w::Vm& v){
    if(!on)return false;
    int g=-1;
    return !kja_sabergui_native::vm_get_number(v,global,g)||g==2||g==4||g==5||
        (g>=Pre&&g<=ReleasePeaceful);
}
bool int_call(const w::Vm& v,int routine,int& out){
    const int d=w::depth(v);bool ok=false;out=-1;
    __try{ok=w::run(v,routine,0)>=0&&pop_int(v,out);}__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    w::restore(v,d);return ok&&w::depth(v)==d;
}
// GetLocalBoolean(object, 30) 679.
bool local30(const w::Vm& v,uint32_t t,int& out){
    const int d=w::depth(v);bool ok=false;out=-1;
    __try{ok=w::push_int(v,30)&&w::push_object(v,t)&&w::run(v,679,2)>=0&&pop_int(v,out);}__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    if(ok)out=out!=0?1:0; // K2 returns the raw bit
    w::restore(v,d);return ok&&w::depth(v)==d;
}
// SetLocalBoolean(object, 30, value) 680.
bool set_local30(const w::Vm& v,uint32_t t,int value){
    const int d=w::depth(v);bool ok=false;
    __try{ok=w::push_int(v,value)&&w::push_int(v,30)&&w::push_object(v,t)&&w::run(v,680,3)>=0;}__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    w::restore(v,d);return ok&&w::depth(v)==d;
}
// ExecuteScript(script, target, -1) 8.
bool exec(const w::Vm& v,const char* script,uint32_t target){
    const int d=w::depth(v);bool ok=false;char b[33]{};w::ExoStr s{};w::copy_name(b,script,s);
    __try{ok=w::push_int(v,-1)&&w::push_object(v,target)&&w::push_string(v,&s)&&w::run(v,8,3)>=0;}__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    w::restore(v,d);return ok;
}
// SetCommandable(TRUE, id) 162.
bool commandable(const w::Vm& v,uint32_t id){
    const int d=w::depth(v);bool ok=false;
    __try{ok=w::push_object(v,id)&&w::push_int(v,1)&&w::run(v,162,2)>=0;}__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    w::restore(v,d);return ok&&w::depth(v)==d;
}
// GetIsInCombat(id, FALSE) 320.
bool in_combat(const w::Vm& v,uint32_t id,int& out){
    const int d=w::depth(v);bool ok=false;out=0;
    __try{ok=w::push_int(v,0)&&w::push_object(v,id)&&w::run(v,320,2)>=0&&pop_int(v,out);}__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    w::restore(v,d);return ok&&w::depth(v)==d;
}
// GetPartyMemberByIndex(i) 577.
bool member(const w::Vm& v,int i,uint32_t& id){
    const int d=w::depth(v);bool ok=false;id=w::invalid_object;
    __try{ok=w::push_int(v,i)&&w::run(v,577,1)>=0&&w::pop_object(v,&id);}__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    w::restore(v,d);return ok&&w::depth(v)==d&&id&&id!=w::invalid_object;
}
bool fighting(const w::Vm& v,uint32_t pc,uint32_t& who){
    int c=0;who=0;
    if(in_combat(v,pc,c)&&c==1){who=pc;return true;}
    int n=0;if(!int_call(v,126,n))return false;
    for(int i=0;i<n&&i<3;++i){uint32_t id=0;if(member(v,i,id)&&in_combat(v,id,c)&&c==1){who=id;return true;}}
    return false;
}
// Server creature feet +0x94, facing vector +0xa0 (enemy_native_ENEMY01 :79).
bool where(uint32_t id,kja_vec3& p,float& yaw){
    __try{const auto c=nat::creature(id);if(!c)return false;p=field<kja_vec3>(c,0x94);const kja_vec3 o=field<kja_vec3>(c,0xa0);
        yaw=std::atan2(o.y,o.x)*180.f/float(kja_pose::pi);if(yaw<0.f)yaw+=360.f;}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
    return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&std::isfinite(yaw);
}
bool number(const w::Vm& v,int value){int back=-1;return kja_sabergui_native::vm_set_number(v,global,value)&&kja_sabergui_native::vm_get_number(v,global,back)&&back==value;}
void phase(int g){
    if(state==g)return;
    log("WALKSEQ57 v004 phase=%d->%d",state,g);
    if(state==Walking&&g!=Walking&&g!=Arrived&&approved57::owned)
        approved57::stop("native_skip_or_interruption");
    state=g;requested_at=0;seen_conversation=false;
    if(g==Walking){progress={};trace_at=0;}
    if(g==Done&&stand.valid)log("WALKSEQ57 v005 release visit=%u area=%08x actor=%08x seq=%llu same_actor=%d",
        stand.visit,stand.area,stand.actor,static_cast<unsigned long long>(stand.sequence),int(stand_live()));
}
bool transition(const w::Vm& v,int g){
    if(!number(v,g))return false;
    phase(g);return true;
}
void arm(const w::Vm& v,int g){
    uint32_t t=0;int local=-1;
    if(!walker57::tagged(v,trig,0,t)||!local30(v,t,local)){
        log("WALKSEQ57 v004 refused: trigger or local 30 unavailable");phase(99);return;}
    if(g==Done||(g==0&&local==1)){
        if(g==Done||number(v,Done))phase(Done);
        return;
    }
    if(g==0&&!number(v,Armed)){phase(99);return;}
    if(local!=1&&(!set_local30(v,t,1)||!local30(v,t,local)||local!=1)){
        if(g==0)number(v,0);
        phase(99);return;
    }
    if(g==2||g==4||g==5){transition(v,Pre);return;}
    phase(g==0?Armed:g);
}
bool walker_ready(const w::Vm& v,uint32_t& wk){
    if(!walker57::tagged(v,walker_tag,0,wk))return false;
    int fac=-1,dead=-1;
    return walker57::ask(v,713,wk,fac)&&walker57::ask(v,140,wk,dead)&&fac==5&&dead==0;
}
bool latch_stand(const w::Vm& v){
    if(stand.valid)return stand_live(); // Never substitute another tagged actor.
    uint32_t wk=0;kja_vec3 p{};float yaw=0.f;
    if(!walker_ready(v,wk)||!approved57::owns(wk)||!where(wk,p,yaw))return false;
    const uintptr_t c=nat::creature(wk);if(!c)return false;
    const kja_vec3 facing=field<kja_vec3>(c,0xa0);
    const float length=std::hypot(facing.x,facing.y);
    if(!std::isfinite(length)||std::fabs(length-1.f)>.02f)return false;
    stand={true,wk,seen_area,seen_visit,c,scene_clock,p,yaw};scene_walker=wk;
    log("WALKSEQ57 v005 prestart visit=%u area=%08x actor=%08x seq=%llu pos=(%.5f,%.5f,%.5f) yaw=%.5f",
        seen_visit,seen_area,wk,static_cast<unsigned long long>(stand.sequence),p.x,p.y,p.z,yaw);
    return true;
}
void request(const w::Vm& v,const char* script,uint32_t pc){
    if(requested_at)return;
    requested_at=scene_clock;
    log("WALKSEQ57 v004 request phase=%d script=%s dispatched=%d",state,script,int(exec(v,script,pc)));
}
void run_phase(const w::Vm& v,uint32_t pc,bool active){
    const uint64_t elapsed=requested_at?scene_clock-requested_at:0;
    uint32_t who=0;
    switch(state){
    case Armed:{
        if(active||host.gui||fighting(v,pc,who))return;
        kja_vec3 p{};float yaw=0.f;
        if(!where(pc,p,yaw))return;
        if(!in_talk(p.x,p.y)){left_after_failure=false;return;}
        if(!left_after_failure)transition(v,Pre); // No approved57 admission
        return;}
    case Pre:
        if(active)return;
        if(!requested_at){
            if(!host.gui&&!fighting(v,pc,who))request(v,"kja_ws57_pre",pc);
        }else if(elapsed>start_ms+1000){
            // No companion end callback. Let a fresh crossing retry without cutting its lines.
            // Stop the acquired scene before retrying the trigger. Never
            // leave a movement/audio lease alive after a pre-dialogue timeout.
            if(!approved57::owned||approved57::release(false)){
                if(transition(v,Armed))left_after_failure=true;
            }
        }
        return;
    case WalkPending:{
        if(active||host.gui||fighting(v,pc,who))return;
        uint32_t wk=0;
        if(walker_ready(v,wk)){scene_walker=0;if(transition(v,Walking))request(v,"kja_ws57_go",pc);return;}
        if(!wait_until){wait_until=scene_clock+wait_ms;if(!walker57::done)walker57::due=GetTickCount64();}
        if(scene_clock>=wait_until){log("WALKSEQ57 v004 fallback reason=walker_unavailable");transition(v,TalkAfterSkip);}
        return;}
    case Walking:{ // Arrival by WalkProgress at his route end (wk_q, yaw 81.1), stall / cap fallbacks
        if(!requested_at){
            if(!active&&fighting(v,pc,who))return;
            if(!active){request(v,"kja_ws57_go",pc);return;}
            requested_at=scene_clock; // an engine-restored scene already owns its queue
        }
        seen_conversation=seen_conversation||active;
        if(!active){
            if(seen_conversation||elapsed>start_ms+1000)transition(v,TalkAfterSkip);
            return;
        }
        uint32_t wk=0;kja_vec3 p{};float yaw=0.f;
        if(walker_ready(v,wk)&&where(wk,p,yaw)){
            if(!scene_walker)scene_walker=wk;
            if(scene_walker==wk){
                const bool arrived=progress.sample(p,wk_s,wk_q,scene_clock,arrive_hold_ms);
                const float d=std::hypot(p.x-wk_q.x,p.y-wk_q.y);
                if(scene_clock>=trace_at){
                    trace_at=scene_clock+1000;
                    log("WALKSEQ57 v004 walk t_ms=%llu pos=(%.2f,%.2f,%.2f) post_dist=%.2f at_start=%d moved=%d",
                        static_cast<unsigned long long>(elapsed),p.x,p.y,p.z,d,int(progress.at_start),int(progress.moved));
                }
                if(arrived&&std::abs(std::remainder(yaw-81.1f,360.f))<=10.f){
                    log("WALKSEQ57 v004 end reason=arrived dist=%.2f yaw=%.1f",d,yaw);transition(v,Arrived);return;}
                if(progress.at_start&&!progress.settled&&d>1.2f&&scene_clock-progress.last_motion>stuck_ms){
                    log("WALKSEQ57 v004 fallback reason=stalled dist=%.2f",d);transition(v,Interrupted);return;}
            }
        }
        if(elapsed>cap_ms){log("WALKSEQ57 v004 fallback reason=walk_cap");transition(v,Interrupted);}
        return;}
    case Arrived:
    case Interrupted:
        if(!active)transition(v,state==Arrived?TalkPending:TalkAfterSkip);
        return;
    case TalkPending:
    case TalkAfterSkip:
        if(active||host.gui||fighting(v,pc,who))return;
        if(!requested_at)request(v,"kja_ws57_post",pc);
        else if(elapsed>start_ms+1000)transition(v,ReleasePeaceful);
        return;
    case FirstLine:
    case Wide:
    case AttackSelected:
        // Never relatch an interrupted saved scene by tag. No approved camera
        // without current live identities and full formation readback.
        if(approved57::owned)approved57::cut(state==FirstLine?0:1);
        if(!active)transition(v,state==AttackSelected?ReleaseAttack:ReleasePeaceful);
        return;
    case ReleaseAttack:
    case ReleasePeaceful:
        if(!active){
            // No tag relatch on saved/lost identity and no false Done on
            // failed cleanup. Provider.release restores native authority only.
            // kja_ws57_done remains the ONLY native attack dispatcher.
            request(v,"kja_ws57_done",pc); // kja_ws57_done dispatches combat
        }
        return;
    }
}
bool scene_owns_walker(){return state==Pre||state==WalkPending||state==Walking||state==Arrived||state==Interrupted||
    state==TalkPending||state==TalkAfterSkip||state==FirstLine||state==Wide||
    state==AttackSelected||state==ReleaseAttack||state==ReleasePeaceful;}
bool wide_shot(){return state==Wide||state==AttackSelected;}
bool camera_dialogue_owned=false;
uint32_t camera_readback_frame=0;
bool camera_dialogue_phase(int g) {
    return g==FirstLine||g==Wide||g==AttackSelected;
}
bool camera_dialogue_owner(bool owned,int previous,int current,bool active) {
    return active && camera_dialogue_phase(current) &&
        (owned || (current==FirstLine && (previous==TalkPending || previous==TalkAfterSkip)));
}
int approved_camera_cut(){
    { // (log only): the E4/E5 gate inputs, logged when they change during a dialogue phase
        static unsigned last63=~0u,n63=0;unsigned m=~0u;
        if(on&&scene_cam&&camera_dialogue_phase(state)&&!_stricmp(module,"233tel")){m=0;
            if(!camera_dialogue_owned)m|=1u;if(camera_readback_frame!=::frame)m|=2u;if(!host.foreground)m|=4u;if(host.paused)m|=8u;
            if(worldGone)m|=0x10u;if(playerDead)m|=0x20u;if(seen_visit!=visit)m|=0x40u;if(seen_area!=area)m|=0x80u;}
        if(m!=last63){if(m!=~0u&&n63<40){++n63;log("WALKCAM63 v002 gate state=%d mask=%02x readback=%u frame=%u",int(state),m,unsigned(camera_readback_frame),unsigned(::frame));}last63=m;}
    }
    if(!on||!scene_cam||!camera_dialogue_owned||camera_readback_frame!=::frame||
        !host.foreground||host.paused||worldGone||playerDead||
        seen_visit!=visit||seen_area!=area||_stricmp(module,"233tel"))return -1;
    if(!camera_dialogue_phase(state))return -1;
    const int cut=state==FirstLine?0:1;
    return cut; // His E4/E5 shots follow the dialogue phase (no approved57 camera provider)
}
void step(uint32_t area_now,uint32_t visit_now,const char* mod,bool gone,bool dead_player,uint32_t pc){
    if(!on||gone||dead_player||!mod||_stricmp(mod,module_name)){
        if(approved57::owned)approved57::release(false);
        seen_visit=~0u;state=-1;last_tick=0;stand={};scene_walker=0;camera_dialogue_owned=false;return;}
    { static bool reported=false;if(!reported){reported=true;log("WALKBACK63 v002 walker scene on the K2 route (WALKSEQ57 v004 scripts, RIDER57 seated, E4/E5 dialogue cameras); approved57 providers not used");} }
    const uint64_t tick=GetTickCount64();
    if(seen_visit!=visit_now||seen_area!=area_now){
        if(approved57::owned&&!approved57::release(false))return;
        seen_visit=visit_now;seen_area=area_now;state=-1;poll=0;wait_until=0;
        left_after_failure=false;last_tick=0;stand={};scene_walker=0;camera_dialogue_owned=false;}
    const bool running=host.foreground&&!host.paused;
    if(approved57::owned)approved57::pause(!running);
    if(last_tick&&running)scene_clock+=std::min<uint64_t>(tick-last_tick,100);
    last_tick=tick;
    if(!running||state==Done||state==99||scene_clock<poll)return;
    // Poll each frame during mercenary dialogue to present the node's shot on the next camera update.
    poll=scene_clock+(state==Armed?100:1);
    if(!console01_native::qualified()){phase(99);return;}
    w::Vm v{};if(w::open(v)!=w::Open::ok||!kja_sabergui_native::globals_handlers(v))return;
    int g=-1,active=0;
    if(!kja_sabergui_native::vm_get_number(v,global,g)||!int_call(v,701,active))return;
    if(state==-1){arm(v,g);return;}
    camera_dialogue_owned=camera_dialogue_owner(camera_dialogue_owned,state,g,active==1);
    camera_readback_frame=::frame;
    phase(g);
    run_phase(v,pc,active==1);
}
void configure(const wchar_t* ini){
    on=GetPrivateProfileIntW(L"walkseq57",L"enabled",0,ini)!=0; // (v0.2.25): code default off
    log("WALKOFF57 walkseq57 enabled=%d (v0.2.25 code default 0; [walkseq57] enabled=1 turns it on)",int(on));
    test=GetPrivateProfileIntW(L"walkseq57",L"test",0,ini)!=0;
    wait_ms=GetPrivateProfileIntW(L"walkseq57",L"wait_ms",4000,ini);start_ms=GetPrivateProfileIntW(L"walkseq57",L"start_ms",3500,ini);
    cap_ms=GetPrivateProfileIntW(L"walkseq57",L"cap_ms",25000,ini);
    seen_visit=~0u;state=-1;last_tick=0;stand={};scene_walker=0;camera_dialogue_owned=false;
    scene_cam=GetPrivateProfileIntW(L"walkseq57",L"scene_cam",1,ini)!=0;
    arrive_hold_ms=GetPrivateProfileIntW(L"walkseq57",L"arrive_hold_ms",1500,ini);
    stuck_ms=GetPrivateProfileIntW(L"walkseq57",L"stuck_ms",3000,ini);
    log("WALKSEQ57 config v004 enabled=%d test=%d trigger=%s start=(%.2f,%.2f) post=(%.2f,%.2f) scene_cam=%d start_ms=%u cap_ms=%u arrive_hold_ms=%u stuck_ms=%u",
        int(on),int(test),trig,wk_s.x,wk_s.y,wk_q.x,wk_q.y,int(scene_cam),start_ms,cap_ms,arrive_hold_ms,stuck_ms);
}
}

// The Mercenary Commander rides the 233tel AC-PT walker (patch_rider57_v001 docstring).
namespace rider57 {
namespace w = kja_testkit_native;
bool on=true,trace=true; char module_name[17]="233tel",rider_tag[33]="233_mercc",walker_tag[33]="kja_acpt_walker",node_name[33]="Head_g";
char sit_script[17]="kja_rd57_sitb",off_script[17]="kja_rd57_off",post_script[17]="kja_rd57_post";
char die_script[17]="kja_r57_die";unsigned die_tries=0;uint64_t die_at=0; // He dies with the walker, never dismounts
bool pose_hold=true,post_on=true;kja_vec3 post{501.45f,253.93f,108.89f}; /* His whereami */unsigned posts=0;int post_seq=-9;uint64_t post_at=0;bool post_done=false;
// His server body parked off the walker while it walks; probe line; jump fallback when it cannot path.
char jump_script[17]="kja_rd57_jump";bool park_on=true,parked=false;kja_vec3 park{498.36f,256.47f,108.89f};uint64_t probe_at=0;kja_vec3 try_from{};
unsigned jumps=0,extends=0;int seq_now=-9;uint32_t player_id=0;float jump_min_m=25.f;
// Host camera (walk-up scene + his face in 233mrcc).
bool talk_cam=true,cam_mine=false,talk_latched=false,face_logged=false;unsigned k2_logs=0;float k2_last[6]{NAN,NAN,NAN,0.f,0.f,0.f};int shot=-1;
kja_vec3 cam_at{};uint32_t party[3]{};float tc_d=4.8f,tc_side=1.2f,tc_drop=.9f,tc_fov=22.f,head_dz=1.35f;
// B: K2 retail S_Male02 (chitin 05eae06b) sitdown last frame on PMBGM nodes (rider57_v003/pose57_k2retail_v001.py); q = WXYZ (PartTRS order), p = rest + key.
struct PoseRow{const char* n;bool hq;float q[4];bool hp;float p[3];};
const PoseRow pose_rows[]={
{"cutscenedummy",true,{1.000000f,0.000000f,0.000000f,0.000000f},false,{0.f,0.f,0.f}},
{"rootdummy",true,{-1.000000f,-0.000002f,-0.000000f,-0.000000f},true,{0.022275f,-0.460584f,0.702453f}},
{"pelvis_g",true,{0.999331f,-0.000481f,-0.011181f,0.034813f},false,{0.f,0.f,0.f}},
{"lthigh_g",true,{0.701526f,0.712173f,0.020725f,0.015552f},false,{0.f,0.f,0.f}},
{"lshin_g",true,{0.762434f,-0.646934f,-0.006833f,0.011165f},false,{0.f,0.f,0.f}},
{"lfoot_g",true,{0.995923f,-0.087612f,0.021044f,0.004255f},false,{0.f,0.f,0.f}},
{"lfootT_g",true,{0.998539f,0.036387f,-0.039000f,-0.008617f},false,{0.f,0.f,0.f}},
{"rthigh_g",true,{0.707632f,0.702059f,-0.073047f,-0.032155f},false,{0.f,0.f,0.f}},
{"rshin_g",true,{0.763678f,-0.645465f,0.012559f,0.003540f},false,{0.f,0.f,0.f}},
{"rfoot_g",true,{0.996261f,-0.081890f,0.017204f,-0.021498f},false,{0.f,0.f,0.f}},
{"rfootT_g",true,{0.999774f,0.011791f,0.017575f,0.002101f},false,{0.f,0.f,0.f}},
{"torso_g",true,{0.997569f,0.066177f,-0.006121f,-0.020938f},false,{0.f,0.f,0.f}},
{"torsoUpr_g",true,{0.990638f,-0.135731f,0.007075f,0.012815f},false,{0.f,0.f,0.f}},
{"rcollar_dum",true,{0.999995f,-0.002780f,0.000088f,0.001446f},false,{0.f,0.f,0.f}},
{"rcollar_g",true,{0.015221f,0.866307f,-0.006817f,0.499233f},false,{0.f,0.f,0.f}},
{"rbicep_g",true,{-0.294573f,0.866133f,-0.002774f,0.403772f},false,{0.f,0.f,0.f}},
{"rbicepL_g",true,{0.999717f,-0.000959f,-0.002127f,0.023675f},false,{0.f,0.f,0.f}},
{"rforearm_g",true,{0.909514f,0.378058f,0.060223f,0.161955f},false,{0.f,0.f,0.f}},
{"rhand_g",true,{0.844423f,0.089496f,-0.169032f,0.500369f},false,{0.f,0.f,0.f}},
{"RdFngrB_g",true,{0.041310f,0.980918f,-0.026271f,-0.188159f},false,{0.f,0.f,0.f}},
{"RdFngrT_g",true,{0.909977f,-0.000073f,-0.414658f,0.000040f},false,{0.f,0.f,0.f}},
{"RcFngrB_g",true,{-0.016953f,0.975197f,0.002728f,-0.220671f},false,{0.f,0.f,0.f}},
{"RcFngrT_g",true,{0.861634f,-0.000006f,-0.507529f,0.000007f},false,{0.f,0.f,0.f}},
{"RaFngrB_g",true,{0.094047f,-0.978804f,-0.023911f,0.180348f},false,{0.f,0.f,0.f}},
{"RaFngrT_g",true,{0.880893f,0.000010f,-0.473315f,0.000028f},false,{0.f,0.f,0.f}},
{"rhand",true,{0.792091f,-0.597391f,0.046769f,-0.116316f},false,{0.f,0.f,0.f}},
{"RThumbB_g",true,{-0.277483f,-0.116103f,0.887653f,0.348704f},false,{0.f,0.f,0.f}},
{"RThumbT_g",true,{0.978146f,0.207921f,-0.000082f,0.000064f},false,{0.f,0.f,0.f}},
{"RbFngrB_g",true,{0.046799f,-0.977013f,-0.010004f,0.207738f},false,{0.f,0.f,0.f}},
{"RbFngrT_g",true,{0.868216f,-0.000026f,-0.496186f,0.000105f},false,{0.f,0.f,0.f}},
{"lcollar_dum",true,{1.000000f,0.000000f,-0.000002f,0.000000f},false,{0.f,0.f,0.f}},
{"lcollar_g",true,{0.866027f,-0.000246f,0.499997f,-0.000109f},false,{0.f,0.f,0.f}},
{"lbicep_g",true,{0.861711f,0.358881f,-0.336757f,-0.123509f},false,{0.f,0.f,0.f}},
{"lbicepL_g",true,{0.999976f,-0.006756f,-0.000647f,0.001286f},false,{0.f,0.f,0.f}},
{"lforearm_g",true,{0.946650f,0.317908f,0.006314f,0.052426f},false,{0.f,0.f,0.f}},
{"lhand_g",true,{0.906549f,-0.010401f,0.116033f,-0.405706f},false,{0.f,0.f,0.f}},
{"LaFngrB_g",true,{0.988787f,0.065347f,-0.130456f,-0.031798f},false,{0.f,0.f,0.f}},
{"LaFngrT_g",true,{0.703504f,0.009397f,-0.710629f,0.000593f},false,{0.f,0.f,0.f}},
{"LbFngrB_g",true,{0.994899f,0.006329f,-0.098996f,-0.018344f},false,{0.f,0.f,0.f}},
{"LbFngrT_g",true,{0.667668f,0.008569f,-0.744410f,0.000414f},false,{0.f,0.f,0.f}},
{"LcFngrB_g",true,{0.997132f,0.040655f,0.062990f,-0.010353f},false,{0.f,0.f,0.f}},
{"LcFngrT_g",true,{0.806023f,0.007074f,-0.591839f,0.001861f},false,{0.f,0.f,0.f}},
{"LdFngrB_g",true,{0.991360f,0.031076f,0.108534f,0.066779f},false,{0.f,0.f,0.f}},
{"LdFngrT_g",true,{0.874855f,0.005899f,-0.484349f,-0.000158f},false,{0.f,0.f,0.f}},
{"LThumbB_g",true,{0.093096f,-0.109828f,-0.352629f,0.924621f},false,{0.f,0.f,0.f}},
{"LThumbT_g",true,{0.998623f,0.052466f,0.000149f,0.000072f},false,{0.f,0.f,0.f}},
{"Impact",true,{1.000000f,0.000000f,0.000000f,0.000000f},false,{0.f,0.f,0.f}},
{"neck_g",true,{0.999849f,0.017400f,0.000035f,-0.000068f},false,{0.f,0.f,0.f}}
};
constexpr unsigned pose_n=sizeof(pose_rows)/sizeof(pose_rows[0]);uintptr_t pose_part[pose_n]{};uintptr_t pose_gob=0;unsigned pose_found=0;
void pose_write(uintptr_t gob){ // part+8 = PartTRS {p[3], q[4] WXYZ, scale}; Gob +0x13 = dirty (pose_runtime_v004)
    if(!pose_hold||!gob)return;
    if(gob!=pose_gob){pose_gob=gob;pose_found=0;const uintptr_t root=field<uintptr_t>(gob,0x98);
        for(unsigned i=0;i<pose_n;++i){pose_part[i]=root?find_part(root,pose_rows[i].n,0):0;if(pose_part[i])++pose_found;}
        log("RIDER57 pose gob=%08x nodes=%u/%u (S_Male02 sitdown last frame)",unsigned(gob),pose_found,pose_n);}
    for(unsigned i=0;i<pose_n;++i){const uintptr_t pt=pose_part[i];if(!pt)continue;
        if(pose_rows[i].hq)memcpy(reinterpret_cast<void*>(pt+8+12),pose_rows[i].q,16);
        if(pose_rows[i].hp)memcpy(reinterpret_cast<void*>(pt+8),pose_rows[i].p,12);}
    *reinterpret_cast<volatile uint8_t*>(gob+0x13)=1;
}
kja_vec3 rel{-0.0404f,-0.2115f,0.4823f}; // body root in the Head_g frame
kja_vec3 node_rest{0.f,-0.26f,3.97f}; // Head_g in the walker's model frame at rest (fallback)
float off_side=3.f;
uint32_t seen_visit=~0u,seen_area=0,walker=0,rider=0; int state=0,faction=-1; // 0 find, 1 seated, 2 talking, 3 off, 99 refused
uint64_t poll=0,trace_at=0,started=0,server_at=0; unsigned frames=0,renders=0,live_nodes=0,rest_nodes=0,pulls=0;
bool have=false,node_logged=false,locked=false; kja_vec3 target{}; float target_yaw=0.f,gq[4]{1.f,0.f,0.f,0.f};
float pull_gob=0.f,pull_client=0.f,last_gob_z=NAN,last_client_z=NAN,last_server_z=NAN;
bool call2(const w::Vm& v,int routine,uint32_t id,int value,bool object_first){ // SetPlotFlag(o,i) 456 / SetCommandable(i,o) 162
    const int d=w::depth(v);bool ok=false;
    __try{ok=(object_first?(w::push_int(v,value)&&w::push_object(v,id)):(w::push_object(v,id)&&w::push_int(v,value)))&&w::run(v,routine,2)>=0;}
    __except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    w::restore(v,d);return ok&&w::depth(v)==d;
}
bool plot(const w::Vm& v,int value){return call2(v,456,rider,value,true);}
bool commandable(const w::Vm& v,int value){return call2(v,162,rider,value,false);}
uint16_t anim_row(uintptr_t cc){__try{return cc?kja_droidsnd2_native::at<uint16_t>(cc,kja_droidsnd2_native::off_anim):0xffff;}__except(EXCEPTION_EXECUTE_HANDLER){return 0xffff;}}
// Walker Gob x Head_g x rel -> the commander's feet + full orientation (Gob quaternion WXYZ). Game thread.
bool solve(kja_vec3& feet,float& yaw,float q[4],bool& live,kja_vec3& node_at){
    live=false;const uintptr_t wc=nat::creature(walker);if(!wc)return false;
    const kja_vec3 wf=field<kja_vec3>(wc,0x94),wo=field<kja_vec3>(wc,0xa0);yaw=std::atan2(wo.y,wo.x);
    kja_pose::T m=kja_pose::quaternion(0.,0.,std::sin((yaw-1.5707963)*.5),std::cos((yaw-1.5707963)*.5));m.p.x=wf.x;m.p.y=wf.y;m.p.z=wf.z;
    kja_pose::T node;node.p.x=node_rest.x;node.p.y=node_rest.y;node.p.z=node_rest.z;
    const uintptr_t wcc=nat::client_creature(wc),wg=wcc?nat::gob_of(wcc):0;
    if(wg){float g4[4];memcpy(g4,reinterpret_cast<void*>(wg+0xb0),16);const kja_vec3 gp=field<kja_vec3>(wg,0xa4);
        if(std::isfinite(gp.x)&&std::isfinite(g4[0])){m=kja_pose::quaternion(g4[1],g4[2],g4[3],g4[0]);m.p.x=gp.x;m.p.y=gp.y;m.p.z=gp.z;}
        const uintptr_t root=field<uintptr_t>(wg,0x98),part=root?find_part(root,node_name,0):0;
        if(part){node=part_model(part);live=true;}}
    node_at={float(node.p.x),float(node.p.y),float(node.p.z)};
    const bool world=std::fabs(node.p.x)>50.||std::fabs(node.p.y)>50.; // a root part carrying the world transform
    kja_pose::T r;r.p.x=rel.x;r.p.y=rel.y;r.p.z=rel.z;
    const kja_pose::T t=world?kja_pose::mul(node,r):kja_pose::mul(kja_pose::mul(m,node),r);
    feet={float(t.p.x),float(t.p.y),float(t.p.z)};float x4[4];kja_pose::to_quat(t,x4);q[0]=x4[3];q[1]=x4[0];q[2]=x4[1];q[3]=x4[2];
    if(live&&!node_logged){node_logged=true;log("RIDER57 node %s model=(%.3f,%.3f,%.3f) world_space=%d walker_gob=(%.2f,%.2f,%.2f) server=(%.2f,%.2f,%.2f)",
        node_name,node.p.x,node.p.y,node.p.z,int(world),m.p.x,m.p.y,m.p.z,wf.x,wf.y,wf.z);}
    return std::isfinite(feet.x)&&std::isfinite(feet.y)&&std::isfinite(feet.z);
}
// The picture: client creature + body Gob (SPEEDER50C pattern). Reads first what K2 left since the last write (MEASURE).
void hold(bool at_render){
    if(approved57::owned)return; // no seated client/Gob writer in this scene
    if(!have)return;
    __try{
        const uintptr_t c=nat::creature(rider);if(!c){have=false;return;}
        const uintptr_t cc=nat::client_creature(c);if(!cc)return;const uintptr_t gob=nat::gob_of(cc);
        const kja_vec3 cz=field<kja_vec3>(cc,0x24);last_client_z=cz.z;
        if(std::isfinite(cz.z)){const float p=std::fabs(cz.z-target.z);if(p>pull_client)pull_client=p;if(p>.05f)++pulls;}
        nat::write_client(cc,target,target_yaw);
        if(gob){const kja_vec3 gz=field<kja_vec3>(gob,0xa4);last_gob_z=gz.z;
            if(std::isfinite(gz.z)){const float p=std::fabs(gz.z-target.z);if(p>pull_gob)pull_gob=p;}
            nat::write_gob(gob,target,gq);pose_write(gob);::update_dependents(gob);
            uintptr_t g[24]{};const int n=::collect_attachments(gob,g,0,24,0);
            *reinterpret_cast<volatile uint8_t*>(gob+0x12)=1;for(int i=0;i<n;++i)*reinterpret_cast<volatile uint8_t*>(g[i]+0x12)=1;}
        if(at_render)++renders;else ++frames;
    }__except(EXCEPTION_EXECUTE_HANDLER){have=false;log("RIDER57 hold fault rider=%08x render=%d",rider,int(at_render));}
}
// Host camera for the walk-up scene and his face in 233mrcc (patch_rider57_v007 docstring).
struct CamEye{float x,y,z;};
constexpr CamEye EYE_A{499.8f,263.7f,111.33f},EYE_B{509.0f,247.5f,108.24f},EYE_C{505.5f,259.0f,109.66f}; // survey_stepC_v001 (ground + 1.5 / 0.45 / 0.9 m)
void cam_put(int s,const kja_vec3& eye,const kja_vec3& want,float fov){
    if(s!=shot){shot=s;cam_at=want;if(trace)log("RIDER57 cam shot=%d eye=(%.2f,%.2f,%.2f) at=(%.2f,%.2f,%.2f) fov=%.0f",s,eye.x,eye.y,eye.z,want.x,want.y,want.z,double(fov));}
    else{cam_at.x+=(want.x-cam_at.x)*.15f;cam_at.y+=(want.y-cam_at.y)*.15f;cam_at.z+=(want.z-cam_at.z)*.15f;}
    float* c=kja_speeder40_state::cine;c[0]=eye.x;c[1]=eye.y;c[2]=eye.z;c[3]=cam_at.x;c[4]=cam_at.y;c[5]=cam_at.z;c[6]=fov;
    kja_speeder40_state::cine_on=true;cam_mine=true;
}
void cam_off(const char* why){if(cam_mine){cam_mine=false;kja_speeder40_state::cine_on=false;shot=-1;log("RIDER57 cam off why=%s",why);}}
bool face_of(kja_vec3& f){ // his head: the headhook of his (posed) Gob in world space, else feet + head_dz
    f={target.x,target.y,target.z+head_dz};bool node=false;
    __try{const uintptr_t c=nat::creature(rider),cc=c?nat::client_creature(c):0,gob=cc?nat::gob_of(cc):0;
        const uintptr_t root=gob?field<uintptr_t>(gob,0x98):0,part=root?find_part(root,"headhook",0):0;
        if(part){const kja_pose::T n=part_model(part);const bool world=std::fabs(n.p.x)>50.||std::fabs(n.p.y)>50.;
            kja_pose::T m=kja_pose::quaternion(gq[1],gq[2],gq[3],gq[0]);m.p.x=target.x;m.p.y=target.y;m.p.z=target.z;
            const kja_pose::T t=world?n:kja_pose::mul(m,n);
            if(std::isfinite(t.p.x)&&std::isfinite(t.p.z)){f={float(t.p.x),float(t.p.y),float(t.p.z)+.12f};node=true;}}}
    __except(EXCEPTION_EXECUTE_HANDLER){node=false;}
    if(!face_logged){face_logged=true;log("RIDER57 face node=%s at=(%.2f,%.2f,%.2f) feet=(%.2f,%.2f,%.2f)",node?"headhook":"fallback",f.x,f.y,f.z,target.x,target.y,target.z);}
    return node;
}
bool k2_cam(kja_vec3& e,kja_vec3& fw){ // K2's camera this frame, before our write (camera +0xa8 eye, +0xb4 WXYZ; columns -left, up, -forward)
    __try{const uintptr_t mod=cam_module(),camera=mod?*reinterpret_cast<uintptr_t*>(mod+0x40):0;
        if(!camera||*reinterpret_cast<uintptr_t*>(camera)!=0x98c45c)return false;
        e=field<kja_vec3>(camera,0xa8);const float* q=reinterpret_cast<const float*>(camera+0xb4);const float w=q[0],x=q[1],y=q[2],z=q[3];
        fw={-2.f*(x*z+w*y),-2.f*(y*z-w*x),-(1.f-2.f*(x*x+y*y))};}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
    return std::isfinite(e.x)&&std::isfinite(fw.x)&&std::fabs(fw.x*fw.x+fw.y*fw.y+fw.z*fw.z-1.f)<.05f;
}
void talk_watch(){
    kja_vec3 e{},fw{};if(!k2_cam(e,fw))return;
    const float mv=std::sqrt((e.x-k2_last[0])*(e.x-k2_last[0])+(e.y-k2_last[1])*(e.y-k2_last[1])+(e.z-k2_last[2])*(e.z-k2_last[2]));
    if(mv<.25f&&fw.x*k2_last[3]+fw.y*k2_last[4]+fw.z*k2_last[5]>.9994f)return; // same K2 shot (NaN at talk start = new)
    k2_last[0]=e.x;k2_last[1]=e.y;k2_last[2]=e.z;k2_last[3]=fw.x;k2_last[4]=fw.y;k2_last[5]=fw.z;
    auto miss=[&](const kja_vec3& p,float& dz){const float vx=p.x-e.x,vy=p.y-e.y,vz=p.z-e.z,t=vx*fw.x+vy*fw.y+vz*fw.z;
        if(t<=.5f){dz=0.f;return 999.f;}dz=e.z+fw.z*t-p.z;return std::sqrt(std::max(0.f,vx*vx+vy*vy+vz*vz-t*t));};
    kja_vec3 f{};face_of(f);float dzf=0.f,dzb=0.f;const float mf=miss(f,dzf);float mb=999.f,mp=999.f;
    if(const uintptr_t c=nat::creature(rider)){const kja_vec3 s=field<kja_vec3>(c,0x94);mb=miss({s.x,s.y,s.z+1.7f},dzb);}
    for(const uint32_t id:party)if(id&&id!=rider)if(const uintptr_t pc=nat::creature(id)){const kja_vec3 s=field<kja_vec3>(pc,0x94);float d=0.f;mp=std::min(mp,miss({s.x,s.y,s.z+1.6f},d));}
    const float mh=std::min(mf,mb);const bool his=mh<3.f&&mh<mp;
    if(k2_logs<24){++k2_logs;log("RIDER57 talkcam k2 n=%u eye=(%.2f,%.2f,%.2f) fwd=(%.3f,%.3f,%.3f) face=(%.2f,%.2f,%.2f) miss_face=%.2f dz_face=%+.2f miss_body=%.2f dz_body=%+.2f miss_party=%.2f -> his=%d",
        k2_logs,e.x,e.y,e.z,fw.x,fw.y,fw.z,f.x,f.y,f.z,mf,dzf,mb,dzb,mp,int(his));}
    if(his){talk_latched=true;log("RIDER57 talkcam ours from k2 shot %u (his face held to the end of the talk)",k2_logs);}
}
void face_shot(){
    kja_vec3 f{};face_of(f);float dx=std::cos(target_yaw),dy=std::sin(target_yaw);
    if(const uintptr_t pc=player_id?nat::creature(player_id):0){const kja_vec3 p=field<kja_vec3>(pc,0x94);const float l=std::hypot(p.x-f.x,p.y-f.y);if(l>1.f){dx=(p.x-f.x)/l;dy=(p.y-f.y)/l;}}
    cam_put(10,{f.x+dx*tc_d-dy*tc_side,f.y+dy*tc_d+dx*tc_side,f.z-tc_drop},{f.x,f.y,f.z-.10f},tc_fov);
}
void scene_shot(){
    const uintptr_t wc=nat::creature(walker);if(!wc)return;
    kja_vec3 wp=field<kja_vec3>(wc,0x94);
    __try{if(const uintptr_t wcc=nat::client_creature(wc))if(const uintptr_t wg=nat::gob_of(wcc)){const kja_vec3 gp=field<kja_vec3>(wg,0xa4);
        if(std::isfinite(gp.x)&&std::hypot(gp.x-wp.x,gp.y-wp.y)<3.f)wp=gp;}}__except(EXCEPTION_EXECUTE_HANDLER){}
    const kja_vec3 S=walkseq57::wk_s,Q=walkseq57::wk_q;const float L=std::max(1.f,std::hypot(S.x-Q.x,S.y-Q.y));
    const float u=std::clamp(1.f-std::hypot(wp.x-Q.x,wp.y-Q.y)/L,0.f,1.f);const bool walking=walkseq57::state==walkseq57::Walking;
    if(walking&&u<.38f){const kja_vec3 e{EYE_A.x,EYE_A.y,EYE_A.z};const float d=std::max(4.f,std::hypot(wp.x-e.x,wp.y-e.y));
        cam_put(1,e,{wp.x,wp.y,wp.z+2.8f},std::clamp(2.f*std::atan(5.f/(2.f*d*.55f))*57.29578f,14.f,50.f));}
    else if(walking&&u<.72f)cam_put(2,{EYE_B.x,EYE_B.y,EYE_B.z},{wp.x,wp.y,wp.z+2.2f},58.f);
    else{kja_vec3 f{};face_of(f);const float k=std::clamp((u-.72f)/.28f,0.f,1.f)*(walkseq57::progress.settled||!walking?1.f:.7f);
        const kja_vec3 h{wp.x,wp.y,wp.z+3.2f};
        cam_put(3,{EYE_C.x,EYE_C.y,EYE_C.z},{h.x+(f.x-h.x)*k,h.y+(f.y-h.y)*k,h.z+(f.z-h.z)*k},44.f-16.f*k);}
}
void cam_frame(){
    if(walkseq57::on&&!_stricmp(kja_bhabil_classic::module,walkseq57::module_name)){
        // The walk-in shot again while the walker walks in; E4/E5 (walker_camera_v004) own the dialogue.
        if(walkseq57::scene_cam&&have&&(walkseq57::state==walkseq57::Walking||walkseq57::state==walkseq57::Arrived)){scene_shot();return;}
        cam_off("approved_dialogue_camera");return;
    }
    if(state==2&&talk_cam&&have){
        if(talk_latched){face_shot();return;}
        if(cam_mine){cam_off("talk");return;}
        talk_watch();return;
    }
    if(state!=2)talk_latched=false;
    cam_off(state==2?"talk_cam_off":"idle");
}

uintptr_t spin_gob=0,spin_part=0;float spin_a=0.f,spin_w=0.f;uint64_t spin_ms=0;
void spin57(){
    const auto& wk=kja_speeder40::walker57j::wk;const uint64_t now=GetTickCount64();
    const float dt=spin_ms?std::min(.1f,float(now-spin_ms)*.001f):0.f;spin_ms=now;
    if(!wk.id||wk.frozen){spin_w=0.f;return;}
    spin_w=wk.left>0?std::min(18.85f,spin_w+dt*40.f):std::max(0.f,spin_w-dt*12.f); // rad/s: 3 rev/s
    if(spin_w<=0.f)return;
    const uintptr_t wcr=nat::creature(wk.id),cc=wcr?nat::client_creature(wcr):0,gob=cc?nat::gob_of(cc):0;if(!gob)return;
    if(gob!=spin_gob){spin_gob=gob;spin_part=0;__try{const uintptr_t root=field<uintptr_t>(gob,0x98);spin_part=root?find_part(root,"kja_spin57",0):0;}
        __except(EXCEPTION_EXECUTE_HANDLER){spin_part=0;}
        log("WALKER57J spin gob=%08x part=%d (c_kjaacpt v008 kja_spin57)",unsigned(gob),int(spin_part!=0));}
    if(!spin_part)return;
    spin_a=std::fmod(spin_a+spin_w*dt,6.2831853f);
    const float q[4]={std::cos(spin_a*.5f),0.f,std::sin(spin_a*.5f),0.f}; // WXYZ, about the node's +Y (the barrel axis)
    __try{memcpy(reinterpret_cast<void*>(spin_part+8+12),q,16);*reinterpret_cast<volatile uint8_t*>(gob+0x13)=1;}
    __except(EXCEPTION_EXECUTE_HANDLER){spin_part=0;}
}
void render(){spin57();if(on&&(state==1||state==2))hold(true);if(on)cam_frame();} // + spin57 // KjaBeforeRenderBody, after SPEEDER50C's render_now; Camera
void summary(const char* why){
    log("RIDER57 summary why=%s state=%d frames=%u renders=%u live_node=%u rest_node=%u pull_gob_max=%.3f pull_client_max=%.3f pulls_over_5cm=%u last_server_z=%.2f target_z=%.2f",
        why,state,frames,renders,live_nodes,rest_nodes,pull_gob,pull_client,pulls,last_server_z,target.z);
}
void sit(const w::Vm& v,int fac,const char* why){
    const bool c1=commandable(v,1);const bool ex=walkseq57::exec(v,sit_script,rider);
    locked=fac!=5&&commandable(v,0);faction=fac;
    log("RIDER57 sit why=%s rider=%08x script=%s ran=%d commandable_set=%d faction=%d lock=%d",why,rider,sit_script,int(ex),int(c1),fac,int(locked));
}
void dismount(const w::Vm& v,const char* why){
    const bool c1=commandable(v,1),p0=plot(v,0);locked=false;
    kja_vec3 hint=target,placed{};float yaw=target_yaw;
    if(const uintptr_t wc=nat::creature(walker)){const kja_vec3 wf=field<kja_vec3>(wc,0x94);
        if(std::isfinite(wf.x))hint={wf.x-std::sin(yaw)*off_side,wf.y+std::cos(yaw)*off_side,wf.z};}
    const bool put=nat::place(rider,hint,yaw,true,placed);
    have=false;state=3;kja_enemy::rider57_hold=false;const bool ex=walkseq57::exec(v,off_script,rider);
    log("RIDER57 dismount why=%s rider=%08x commandable=%d plot_off=%d placed=%d at=(%.2f,%.2f,%.2f) script=%s ran=%d",
        why,rider,int(c1),int(p0),int(put),placed.x,placed.y,placed.z,off_script,int(ex));
    summary(why);
}
// The walker died / is gone, so the
// commander dies with it: Plot 0, not commandable, body put down beside the walker, kja_r57_die (instant EffectDeath) on him.
void die(const w::Vm& v,const char* why){
    const bool p0=plot(v,0);locked=false;
    kja_vec3 hint=target,placed{};float yaw=target_yaw;
    if(const uintptr_t wc=nat::creature(walker)){const kja_vec3 wf=field<kja_vec3>(wc,0x94);
        if(std::isfinite(wf.x))hint={wf.x-std::sin(yaw)*off_side,wf.y+std::cos(yaw)*off_side,wf.z};}
    const bool put=nat::place(rider,hint,yaw,true,placed);
    have=false;state=4;kja_enemy::rider57_hold=true;die_tries=1;die_at=GetTickCount64()+1500;
    const bool ex=walkseq57::exec(v,die_script,rider);
    log("WALKDIE63a v001 die why=%s rider=%08x plot_off=%d placed=%d at=(%.2f,%.2f,%.2f) script=%s ran=%d try=%u",
        why,rider,int(p0),int(put),placed.x,placed.y,placed.z,die_script,int(ex),die_tries);
    summary(why);
}
void manage(const w::Vm& v,uint64_t now){
    if(approved57::owned)return; // blocks sit, dismount, post retry and jump
    if(!walker&&!walker57::tagged(v,walker_tag,0,walker)){walker=0;return;} // WALKER57 spawns it a few seconds in
    if(!rider&&!walker57::tagged(v,rider_tag,0,rider)){rider=0;return;}
    int wd=0,rd=0;walker57::ask(v,140,walker,wd);walker57::ask(v,140,rider,rd);
    if(state==4){ // Dying after the walker
        if(rd==1){state=3;kja_enemy::rider57_hold=false;log("WALKDIE63a v001 dead rider=%08x tries=%u",rider,die_tries);return;}
        if(now<die_at)return;
        if(die_tries<3){++die_tries;die_at=now+1500;plot(v,0);const bool ex=walkseq57::exec(v,die_script,rider);
            log("WALKDIE63a v001 retry rider=%08x script=%s ran=%d try=%u",rider,die_script,int(ex),die_tries);return;}
        state=3;kja_enemy::rider57_hold=false;
        log("WALKDIE63a v001 gave_up rider=%08x tries=%u: still alive (plot 0, killable where he lies)",rider,die_tries);return;}
    if(rd==1){if(state==1||state==2)summary("rider_dead");state=3;kja_enemy::rider57_hold=false;have=false;
        log("RIDER57 rider dead rider=%08x - nothing to dismount",rider);return;}
    if(wd==1||!nat::creature(walker)){if(state==0){state=3;kja_enemy::rider57_hold=false;log("RIDER57 walker already down - he stays on foot");return;}
        die(v,wd==1?"walker_dead":"walker_gone");return;} // No dismount
    int fac=-1,talk=0;walker57::ask(v,713,rider,fac);walker57::ask(v,445,rider,talk);
    if(state==0){const bool p1=plot(v,1);int pf=-1;walker57::ask(v,455,rider,pf);state=1;started=now;
        log("RIDER57 mount walker=%08x rider=%08x faction=%d plot_set=%d plot=%d",walker,rider,fac,int(p1),pf);sit(v,fac,"mount");return;}
    if(state==1&&talk==1){state=2;log("RIDER57 talk start rider=%08x faction=%d",rider,fac);
        talk_latched=false;k2_logs=0;k2_last[0]=k2_last[1]=k2_last[2]=NAN; // Party for the K2-shot test
        for(int i=0;i<3;++i){party[i]=0;walkseq57::member(v,i,party[i]);}return;}
    if(state==2&&talk!=1){state=1;log("RIDER57 talk end rider=%08x faction=%d",rider,fac);sit(v,fac,"talk_end");return;}
    if(state==1&&fac!=faction){sit(v,fac,"faction");return;}
    {int g=-1;kja_sabergui_native::vm_get_number(v,"KJA_WALKSEQ57",g);seq_now=g; // Read every poll (park + re-arm)
     if(post_on&&state==1&&fac==5&&g!=post_seq){if(post_seq!=-9&&post_done)log("RIDER57 post re-armed seq=%d->%d",post_seq,g);
         post_seq=g;posts=0;post_at=0;probe_at=0;jumps=0;extends=0;post_done=false;}}
    if(post_on&&state==1&&fac==5&&!post_done){const int g=seq_now;
        const uintptr_t wc=nat::creature(walker);
        if(wc&&probe_at&&now>=probe_at){probe_at=0;int act=-1;walker57::ask(v,522,walker,act);const kja_vec3 wf=field<kja_vec3>(wc,0x94);
            log("RIDER57 post probe try=%u action=%d moved=%.2f parked=%d",posts,act,std::hypot(wf.x-try_from.x,wf.y-try_from.y),int(parked));}
        if(!approved57::owned&&!walkseq57::scene_owns_walker()&&g!=2&&g!=4&&wc&&now>=post_at){const kja_vec3 wf=field<kja_vec3>(wc,0x94);const float d=std::hypot(wf.x-post.x,wf.y-post.y);
            const float moved=std::hypot(wf.x-try_from.x,wf.y-try_from.y);float pd=-1.f;
            if(const uintptr_t pc=player_id?nat::creature(player_id):0){const kja_vec3 pp=field<kja_vec3>(pc,0x94);pd=std::hypot(pp.x-wf.x,pp.y-wf.y);}
            if(d<=1.5f){post_done=true;log("RIDER57 post reached walker=(%.2f,%.2f,%.2f) dist=%.2f tries=%u jumps=%u",wf.x,wf.y,wf.z,d,posts,jumps);}
            else if(posts>0&&moved<.3f&&jumps<2&&pd>=jump_min_m){++jumps;post_at=now+3000;try_from=wf;const bool ex=walkseq57::exec(v,jump_script,walker);
                log("RIDER57 post jump why=no_progress moved=%.2f player_dist=%.1f script=%s ran=%d",moved,pd,jump_script,int(ex));}
            else if(posts<3){++posts;post_at=now+8000;probe_at=now+1000;try_from=wf;const bool ex=walkseq57::exec(v,post_script,walker);
                log("RIDER57 post try=%u walker=(%.2f,%.2f,%.2f) dist=%.1f seq=%d script=%s ran=%d parked=%d player_dist=%.1f",posts,wf.x,wf.y,wf.z,d,g,post_script,int(ex),int(parked),pd);}
            else if(moved>=.3f&&extends<6){++extends;post_at=now+8000;try_from=wf;} // still walking: more time
            else{post_done=true;log("RIDER57 post gave_up walker=(%.2f,%.2f,%.2f) dist=%.1f tries=%u jumps=%u moved=%.2f player_dist=%.1f",wf.x,wf.y,wf.z,d,posts,jumps,moved,pd);}}}
}
void step(uint32_t area_now,uint32_t visit_now,const char* mod,bool gone,bool dead_player){
    if(!on||gone||!mod||_stricmp(mod,module_name)){
        if(have&&(state==1||state==2))summary("left");kja_enemy::rider57_hold=false;have=false;return;}
    const uint64_t now=GetTickCount64();
    if(seen_visit!=visit_now||seen_area!=area_now){seen_visit=visit_now;seen_area=area_now;walker=rider=0;state=0;faction=-1;poll=now+1000;
        have=false;node_logged=false;locked=false;frames=renders=live_nodes=rest_nodes=pulls=0;pose_gob=0;posts=0;post_seq=-9;post_at=0;post_done=false;pull_gob=pull_client=0.f;trace_at=server_at=0;
        parked=false;probe_at=0;jumps=extends=0;seq_now=-9;talk_latched=face_logged=false;k2_logs=0;shot=-1;}
    // The grounded commander and authored Walker start apply before acquisition as well.
    // The commander rides SEATED through the walk-in and dialogue again; no yield to WALKSEQ57.
    kja_enemy::rider57_hold=state<3||state==4; // 233_mercc is never a JA grant while he rides (WALKDIE63a: or dies)
    if((state>=3&&state!=4)||dead_player)return;
    if(now>=poll){poll=now+250;
        if(!console01_native::qualified()){state=99;kja_enemy::rider57_hold=false;log("RIDER57 refused: console01 pins do not match this exe");return;}
        w::Vm v{};if(w::open(v)==w::Open::ok&&kja_sabergui_native::globals_handlers(v))manage(v,now);
        if(state>=3)return;}
    if(state!=1&&state!=2)return;
    bool live=false;kja_vec3 na{};
    have=solve(target,target_yaw,gq,live,na);if(!have)return;
    if(live)++live_nodes;else ++rest_nodes;
    __try{const uintptr_t c=nat::creature(rider),wc=nat::creature(walker);
        if(c&&wc){const kja_vec3 s=field<kja_vec3>(c,0x94),wf=field<kja_vec3>(wc,0x94);last_server_z=s.z;
            const bool pk=park_on&&state==1&&faction==5&&((post_on&&!post_done)||walkseq57::state==walkseq57::Walking||walkseq57::state==walkseq57::Arrived); // Keep his body off the walk path
            if(pk!=parked){parked=pk;log("RIDER57 park %s server=(%.2f,%.2f) walker=(%.2f,%.2f) seq=%d",pk?"on":"off",s.x,s.y,wf.x,wf.y,seq_now);}
            const kja_vec3 to=pk?park:wf;
            if(now>=server_at&&std::hypot(s.x-to.x,s.y-to.y)>.5f){server_at=now+250;nat::write_server(c,to,target_yaw);}
            if(trace&&now>=trace_at){trace_at=now+1000;const uintptr_t cc=nat::client_creature(c);
                log("RIDER57 hold t_ms=%llu state=%d target=(%.2f,%.2f,%.2f) yaw=%.1f node=%s gob_z_read=%.2f client_z_read=%.2f server=(%.2f,%.2f,%.2f) walker=(%.2f,%.2f,%.2f) anim=%u lock=%d pull_gob_max=%.3f pull_client_max=%.3f renders=%u",
                    now-started,state,target.x,target.y,target.z,target_yaw*57.29578f,live?"live":"rest",last_gob_z,last_client_z,s.x,s.y,s.z,wf.x,wf.y,wf.z,
                    unsigned(anim_row(cc)),int(locked),pull_gob,pull_client,renders);}}}
    __except(EXCEPTION_EXECUTE_HANDLER){log("RIDER57 server fault rider=%08x",rider);}
    hold(false);
}
void configure(const wchar_t* ini){
    on=GetPrivateProfileIntW(L"rider57",L"enabled",1,ini)!=0;trace=GetPrivateProfileIntW(L"rider57",L"trace",1,ini)!=0;
    wchar_t b[33]{};
    GetPrivateProfileStringW(L"rider57",L"sit_script",L"kja_rd57_sitb",b,17,ini);WideCharToMultiByte(CP_ACP,0,b,-1,sit_script,17,nullptr,nullptr);
    auto f=[&](const wchar_t* k,float d){wchar_t s[32]{};GetPrivateProfileStringW(L"rider57",k,L"",s,32,ini);const float x=s[0]?float(_wtof(s)):d;return std::isfinite(x)?x:d;};
    rel.x=f(L"rel_x",-0.0404f);rel.y=f(L"rel_y",-0.2115f);rel.z=f(L"rel_z",0.4823f);off_side=f(L"off_side",3.f);
    pose_hold=GetPrivateProfileIntW(L"rider57",L"pose_hold",1,ini)!=0;post_on=GetPrivateProfileIntW(L"rider57",L"post",1,ini)!=0;pose_gob=0;
    park_on=GetPrivateProfileIntW(L"rider57",L"park",1,ini)!=0;jump_min_m=f(L"jump_min_m",25.f);
    talk_cam=GetPrivateProfileIntW(L"rider57",L"talk_cam",1,ini)!=0;tc_d=f(L"talk_cam_d",4.8f);tc_side=f(L"talk_cam_side",1.2f);
    tc_drop=f(L"talk_cam_drop",.9f);tc_fov=f(L"talk_cam_fov",22.f);head_dz=f(L"head_dz",1.35f);face_logged=false;
    log("RIDER57 config v007 talk_cam=%d d=%.1f side=%.1f drop=%.1f fov=%.0f head_dz=%.2f scene_shots=A(%.1f,%.1f) B(%.1f,%.1f) C(%.1f,%.1f)",int(talk_cam),
        double(tc_d),double(tc_side),double(tc_drop),double(tc_fov),double(head_dz),EYE_A.x,EYE_A.y,EYE_B.x,EYE_B.y,EYE_C.x,EYE_C.y);
    seen_visit=~0u;state=0;have=false;
    log("RIDER57 config v006 enabled=%d trace=%d module=%s rider=%s walker=%s node=%s rel=(%.4f,%.4f,%.4f) sit=%s off=%s off_side=%.1f pose_hold=%d pose_rows=%u post=%d at=(%.1f,%.1f) park=%d park_at=(%.1f,%.1f) jump=%s jump_min_m=%.0f",
        int(on),int(trace),module_name,rider_tag,walker_tag,node_name,rel.x,rel.y,rel.z,sit_script,off_script,off_side,int(pose_hold),pose_n,int(post_on),post.x,post.y,int(park_on),park.x,park.y,jump_script,double(jump_min_m));
}
}

void frame(uint32_t nextPlayer,uint32_t nextArea,const char* nextModule,bool gone,bool dead) {
    if (!enabled || GetCurrentThreadId()!=game_thread) return;
    const bool changed=gone || nextArea!=area || nextPlayer!=player ||
        visit!=module_rt.epoch || (nextModule && _stricmp(module,nextModule));
    worldGone=gone || !nextModule || !*nextModule;
    playerDead=dead;
    if (changed) {
        const bool oldWorld=!worldGone && nextArea==area && visit==module_rt.epoch;
        __try {
            for (auto& flight:classicFlights) {
                if (!flight.actor) continue;
                retireFlight(flight,oldWorld,"visit");
                if (oldWorld && flight.pending) flight.cancelled=true;
                else {flight.actor=0;flight.pending=false;flight.next=0;}
            }
        }
        __except(EXCEPTION_EXECUTE_HANDLER) { fault=true; }
        for (auto& entry:actors) {
            if (oldWorld && entry.cast.ability) entry.cast.deadline=0;
            else entry={};
        }
        if (oldWorld && playerJetCast.actor) playerJetCast.cancelled=true;
        else playerJetCast={};
        playerJetRecoverAt=0;
        for (auto& pull:pulls) release_pull(pull,"visit");
        for (auto& burst:bursts) burst={};
        player=nextPlayer;area=nextArea;visit=module_rt.epoch;
        areaCursor=0;scan=0;nextFlightSearch=0;
        strcpy_s(module,nextModule?nextModule:"");
    }
    walker57::step(area,visit,module,worldGone,playerDead); // The 233tel walker, both modes
    mercplot63::step(area,visit,module,worldGone,playerDead); // Clear the commander's stale plot flag
    walkseq57::step(area,visit,module,worldGone,playerDead,player); // The walker intro before Bao-Dur's line
    rider57::player_id=player;rider57::step(area,visit,module,worldGone,playerDead); /* Player id for the jump distance */ // The Mercenary Commander in the walker's cab
    rocket57bStep(); // The arrival rocket's damage
    const auto route=nativeClassicOwner();
    const bool configured=!fault && bhgear02_host::enabled && !bhgear02_host::fault &&
        kja_calo_host::betaEnabled && kja_item_runtime::original && !kja_item_runtime::faulted;
    const bool paused=configured && route==bhclassic181::Owner::paused;
    live=configured && route==bhclassic181::Owner::native;
    classicClock.step(GetTickCount64(),configured?route:bhclassic181::Owner::unavailable);
    const auto now=classicNow();
    static unsigned previous=~0u;
    const unsigned status=(nativeClassicSelected()?1u:0u)|(live?2u:0u)|(paused?4u:0u);
    if (trace && status!=previous) {
        previous=status;
        log("BHCLASSIC181 owner selected=%d native=%d paused=%d host=%u epoch=%u area=%08x player=%08x qpc=%llu",
            int(nativeClassicSelected()),int(live),int(paused),output.player_owner,visit,area,player,
            static_cast<unsigned long long>(kja::now()));
    }
    if (paused) return;
    if (!live) {
        for (auto& pull:pulls) release_pull(pull,"authority");
        for (auto& burst:bursts) burst={};
        for (auto& entry:actors)
            if (entry.cast.ability && !entry.cast.committed) entry.cast.deadline=0;
        if (playerJetCast.actor && !playerJetCast.paid) playerJetCast.cancelled=true;
    }
    __try {
        tickClassicFlights(now,!worldGone);
        tick_pulls(now);
        tick_bursts(now);
        hkcycle57c::poll(now);
        if (playerJetCast.actor && (nat::creature(playerJetCast.actor)!=playerJetCast.source ||
            !nat::queued(playerJetCast.source,0x2e))) playerJetCast={};
        for (auto& entry:actors)
            if (entry.cast.ability && (!live || now>entry.cast.deadline) &&
                (nat::creature(entry.cast.actor)!=entry.source ||
                 (!nat::queued(entry.source,0x2e) && !nat::queued(entry.source,0x3f))))
                entry.cast.ability=0;
        if (!live || now<scan) return;
        scan=now+120;
        const auto pc=nat::creature(player);
        const auto a=pc?reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(pc):0;
        if (!a) return;
        const int count=field<int>(a,0x198);
        const auto ids=field<uintptr_t>(a,0x194);
        if (!ids || count<=0 || count>65536) return;
        const unsigned limit=std::min(unsigned(count),16u);
        for (unsigned i=0;i<limit;++i) {
            areaCursor%=unsigned(count);
            const auto id=field<uint32_t>(ids,4u*areaCursor++);
            offerClassicFlight(id,now);
            offer(id,now);
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        fault=true;live=false;
        for (auto& pull:pulls) release_pull(pull,"native_fault");
        for (auto& burst:bursts) burst={};
    }
}

void configure(const wchar_t* ini) {
    trace=GetPrivateProfileIntW(L"bhclassic181",L"trace",0,ini)==1;
    kja_bhfx_wrist::enabled=GetPrivateProfileIntW(L"bhfxpull03",L"fitted_wrist",0,ini)&7u;
    enabled = GetPrivateProfileIntW(L"bhabilclass02",L"classic",0,ini)==1;
    hkcycle57c::on = GetPrivateProfileIntW(L"hkcycle57c",L"enabled",1,ini)!=0;
    rocket57bOn = GetPrivateProfileIntW(L"bhabilclass02",L"rocket57b",1,ini)!=0; rocket57b={}; rocket57bTold=false;
    walker57::configure(ini);
    mercplot63::configure(ini);
    walkseq57::configure(ini);
    rider57::configure(ini);
    if (enabled) kja_item_runtime::bhabil_classic_dispatch=dispatch;
}
}




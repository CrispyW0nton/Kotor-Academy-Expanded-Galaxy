#pragma once
// Applied native effects are the authorization. No cast receipt alone can produce a reaction.
#include "force_power_status_FORCEPWR13J_v001.h"
#include "mdforce13s1_config_v002.h"
#include <array>
#include "../../protocol/kjfp_wire.h"
#include "forcefix01_wire_v001.h"
#include "forcevisible139_wire_v001.h"
namespace kja_forcepwr13 {
using namespace kja_forcepwr13_wire;
inline Mapping mapping;
inline Host host;
inline uint32_t push_row = ~0u, wave_row = ~0u;
inline bool resolved = false;
inline void (*logger)(const char*, ...) = nullptr;
#include "forcefix01_host_v001.inl"
#include "pushdist_native_PUSHDIST13P_v001.inl"
struct Applied {
    uint64_t id = 0;
    uint32_t caster = 0x7f000000u, spell = ~0u;
    bool valid = false;
};
inline jetstate241::Hit jetAppliedKind(const Applied& impact) {
    if (impact.valid && impact.caster == host.player) {
        if (offence01::match(impact.spell, 1311) == ff01::Destruction) return jetstate241::Hit::Destruction;
        if (wave && (offence01::repulse(impact.spell) || (wave_row != ~0u && impact.spell == wave_row)))
            return jetstate241::Hit::Repulse;
        if (push && push_row != ~0u && impact.spell == push_row) return jetstate241::Hit::Push;
    }
    return jetstate241::Hit::Saber; // The caller only accepts force(hit).
}
// Same bounded effect-list layout as GRIP02. Type 60 comes from EffectForcePushed (retail 00677750).
inline bool applied(uintptr_t c, Applied& out, Applied& persistent, Applied* incomingDown = nullptr) {
    out = {};
    persistent = {};
    bool ambiguous = false, incomingAmbiguous = false;
    if (incomingDown) *incomingDown = {};
    __try {
        if (!c) return false;
        const int count = *reinterpret_cast<const int*>(c + 0x14c);
        const uintptr_t list = *reinterpret_cast<const uintptr_t*>(c + 0x148);
        if (count < 0 || count > 4096 || (!list && count)) return false;
        for (int i = 0; i < count; ++i) {
            const uintptr_t e = *reinterpret_cast<const uintptr_t*>(list + i * 4);
            if (!e) continue;
            const auto type = *reinterpret_cast<const uint16_t*>(e + 8);
            if (type != 60 && type != 0x14) continue;
            Applied a;
            a.id = *reinterpret_cast<const uint64_t*>(e);
            a.caster = *reinterpret_cast<const uint32_t*>(e + 0x18);
            a.spell = *reinterpret_cast<const uint32_t*>(e + 0x1c);
            a.valid = a.id != 0;
            if (type == 0x14) {
                if (incomingDown && a.valid && a.caster != host.player) {
                    if (incomingDown->valid && incomingDown->id != a.id) incomingAmbiguous = true;
                    *incomingDown = a;
                }
                // K2's actual stored knockdown. Native creator and spell must survive delayed scheduling. Unattributed
                // effects do not qualify.
                if (!jetstate241::force(jetAppliedKind(a))) continue;
                if (persistent.valid && persistent.id != a.id) ambiguous = true;
                persistent = a;
                continue;
            }
            if (out.valid && a.valid && (out.id != a.id || out.caster != a.caster || out.spell != a.spell)) {
                out = {};
                persistent = {};
                return false;
            }
            out = a;
        }
        if (ambiguous) persistent = {};
        if (incomingDown && incomingAmbiguous) *incomingDown = {};
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out = {};
        persistent = {};
        return false;
    }
}
inline bool applied(uintptr_t c, Applied& out) {
    Applied ignored;
    return applied(c, out, ignored);
}
// EffectForcePushed calls SetCreator; retail 005E5F10 stamps the native GetSpellId into effect+0x1c.
inline uint32_t kind(const Applied& a, uint32_t /*target*/, uint64_t /*now*/) {
    if (!a.valid || !a.id || !a.caster || a.caster == 0x7f000000u) return 0;
    return push && ((push_row != ~0u && a.spell == push_row) || (a.caster == host.player && offence01::pull(a.spell)))
               ? Push
           : wave && ((wave_row != ~0u && a.spell == wave_row) ||
                      (a.caster == host.player && offence01::repulse(a.spell)))
               ? Wave
               : 0u;
}
struct Seen {
    uint32_t id = 0, gen = 0, owner = 0, epoch = 0, area = 0;
    uint64_t effect = 0;
    bool seeded = false;
    uint64_t sampled = 0, persistent = 0;
};
inline Seen seen[8]{};
constexpr int fdCodeSize = 44170; // kjfd_cast 1311 on the caster (patch_destr57pins_v001)
constexpr char fdCodeSHA[] = "688d8d34748fe01186c9c2ff806858aeabf493f02a28e2460e72fe1a8de7f037";
#include "destructair294_host.inl"
inline bool knock(uint32_t target, uint32_t generation, bool down) {
    auto& l = kja_cr02_bridge::layer;
    if (!l.knock01 || l.paused || down || kja_cr02_bridge::faulted) return false;
    const uint32_t ledger_epoch = kja_cr02_bridge::enabled ? l.host_epoch : host.epoch;
    if (!ledger_epoch || (kja_cr02_bridge::enabled && l.area != host.area)) return false;
    if (target == host.player) generation = l.player_id == target ? l.player_gen : host.epoch;
    kja_knock01::Victim* v = nullptr;
    for (auto& z : l.knock_victims)
        if (z.host == ledger_epoch && z.area == host.area && z.id == target && z.gen == generation) {
            v = &z;
            break;
        }
    if (v && !v->recovery.allow(l.unpaused_ms, down)) return false;
    if (!v)
        for (auto& z : l.knock_victims)
            if (!z.id || z.recovery.allow(l.unpaused_ms, z.recovery.was_down)) {
                v = &z;
                break;
            }
    if (!v || !(pushdist && kja_cr02_bridge::knock02 ? kja_cr02_bridge::op_knock02(nullptr, target, 2500)
                                                     : kja_cr02_bridge::op_knock01(nullptr, target, 2500)))
        return false;
    *v = {ledger_epoch, host.area, target, generation, {}};
    v->recovery.start(l.unpaused_ms, 2500);
    return true;
}
inline void resolve() {
    if (resolved || !kja_force_tiers_native::prepare()) return;
    unsigned np = 0, nw = 0;
    for (const auto& r : kja_force_tiers_native::runtime.rows) {
        const auto label = kja_force_tiers::lower(r.label);
        if (label == "force_power_force_push") {
            push_row = r.id;
            ++np;
        }
        if (label == "force_power_force_wave") {
            wave_row = r.id;
            ++nw;
        }
    }
    if (np != 1) push_row = ~0u;
    if (nw != 1) wave_row = ~0u;
    resolved = true;
    if (logger) logger("FORCEPWR13J rows push=%u wave=%u native_push_type=60 whirlwind_status=10", push_row, wave_row);
}
// Existing Push DC/Reflex and KNOCK recovery path, without dispatching the Push spell.
inline bool corpse_impact(uint32_t caster, uint32_t target, uint32_t generation) {
    const auto& rt = kja_enemy::runtime;
    if (!push || !host.enabled || !rt.live() || host.player != caster || host.area != rt.area ||
        host.epoch != rt.out.host_epoch || push_row == ~0u)
        return false;
    const auto& cb = rt.combat_context;
    const kja_cb_entity* actor = nullptr;
    for (unsigned i = 0; i < cb.entity_count && i < KJA_CB_ENTITIES; ++i)
        if (cb.entities[i].object_id == target && cb.entities[i].generation == generation) {
            actor = &cb.entities[i];
            break;
        }
    if (!actor || !kja_cb::valid(*actor) || cb.host_epoch != host.epoch || cb.area_id != host.area) return false;
    const auto validTarget = [&]() {
        kja_cr02_native::Facts f{};
        const auto server = kja_cb_native::server();
        const auto native = server ? kja_cb_native::creature(server, target) : 0;
        return server && native && !rag01_visible::protected_actor(native, target) &&
               kja_cb_native::is_enemy(server, target, caster) && kja_cr02_bridge::op_facts(nullptr, target, f) &&
               f.valid && f.area == host.area && f.hp > 0 && !(f.status & KJA_CR_ST_FREEZE) &&
               rag01::length(rag01_visible::cv(actor->feet) - rag01::V{f.feet.x, f.feet.y, f.feet.z}) <= .5;
    };
    if (!validTarget()) return false;
    kja_enemy_native::Facts src{}, dst{};
    if (!kja_enemy_native::facts(caster, src, false) || !kja_enemy_native::facts(target, dst, false) || !src.valid ||
        !dst.valid || src.hp <= 0 || src.area != host.area || dst.area != host.area)
        return false;
    const int base = kja_grip_native::native_dc(caster, push_row);
    if (base < 1 || base > 100) return false;
    int dc = base + (src.form == 268 ? 2 : 0); // Sp_MySavingThrows: Force Mastery
    if (dst.form == 259 || dst.form == 265)
        dc -= 2; // Makashi or Force Focus
    else if (dst.form == 263)
        dc -= 1; // Niman
    else if (dst.form == 264 || dst.form == 268)
        dc += 4; // Juyo or Force Mastery
    int save = -1;
    const bool rolled = kja_mdforce13s1_native::push_reflex(caster, target, dc, save);
    const bool applied = rolled && save == 0 && validTarget() && knock(target, generation, false);
    if (logger)
        logger(
            "RAGDOLL03 push_reflex caster=%08x target=%08x generation=%u spell=%u dc=%d save=%d rolled=%d applied=%d",
            caster, target, generation, push_row, dc, save, int(rolled), int(applied));
    return applied;
}
inline void observe(unsigned i, uint32_t id, uint32_t gen, uint32_t owner, uintptr_t c, bool down,
                    bool native_down = false, bool ja_busy = false) {
    auto& z = seen[i];
    Applied a, persistent;
    const bool ok = applied(c, a, persistent);
    const bool same =
        z.seeded && z.id == id && z.gen == gen && z.owner == owner && z.epoch == host.epoch && z.area == host.area;
    if (!same) {
        z = {id, gen, owner, host.epoch, host.area, 0, true};
        host.records[i] = {};
    }
    const auto prior_sample = z.sampled;
    z.sampled = ok ? kja::now() : 0;
    if (i < 7) destructair::publish(kja_throwfix02_host::jetFallHits, i, ok, same, prior_sample, z.sampled);
    if (!ok) return; // A read fault cannot seed or authorize a later stale effect.
    const bool newNative = a.valid && z.effect != a.id;
    const bool newPersistent = persistent.valid && z.persistent != persistent.id;
    if (newNative) z.effect = a.id;
    if (newPersistent) z.persistent = persistent.id;
    if (!newNative && !newPersistent) return;
    const auto impact = newNative && jetstate241::force(jetAppliedKind(a)) ? a : newPersistent ? persistent : a;
    const auto airCause = jetAppliedKind(impact);
    const bool airborne = same && prior_sample && i < 7 && jetstate241::force(airCause) &&
                          kja_enemy_native::is_enemy(id, impact.caster) && !kja_companion_native::member(id) &&
                          kja_calo_host::jetPowered(i, kja_enemy::runtime.slot[i].grant);
    if (!airborne && !newNative) return;
    if (airborne) a = impact;
    const auto k = kind(a, id, GetTickCount64());
    if (!k || (airborne && airCause == jetstate241::Hit::Destruction)) return;
    kja_enemy_native::Facts src{}, dst{};
    if (!kja_enemy_native::facts(a.caster, src, false) || !kja_enemy_native::facts(id, dst, false) || !src.valid ||
        !dst.valid || src.area != host.area || dst.area != host.area || dst.hp <= 0)
        return;

    // A second component of the same accepted cast must not replace a live corridor.
    const auto& previous = host.records[i];
    if (airborne && (previous.padding & 0x80000000u) && !previous.transport_landed) {
        const auto freq = kja_npc::frequency();
        if (freq && z.sampled >= previous.qpc && z.sampled - previous.qpc < freq * 4) return;
    }
    const float sign = a.caster == host.player && offence01::pull(a.spell) ? -1.f : 1.f;
    const float dx = sign * (dst.feet.x - src.feet.x), dy = sign * (dst.feet.y - src.feet.y), d2 = dx * dx + dy * dy;
    if ((k == Wave || pushdist) && (!std::isfinite(d2) || d2 < .0001f)) {
        if (airborne)
            jetstate241::publishForce(kja_throwfix02_host::jetFallHits, airCause, jetstate241::Resolution::applied,
                                      host.epoch, host.area, id, gen, prior_sample);
        return;
    }
    // native_down is K2's already-applied effect, not a busy JA lease. Only the player->owned-NPC path uses this
    // distinction. Native incoming Push/Wave stays unchanged.
    const bool reuse =
        (kja_mdforce13s1_bridge::features & kja_mdforce13s1::Knock) && i < 7 && a.caster == host.player && native_down;
    if (!airborne && ((reuse && ja_busy) || (!reuse && !knock(id, gen, down)))) {
        if (logger)
            logger(
                "FORCEPWR13J refused target=%08x effect=%llu kind=%u reason=knockdown_busy_immunity_or_native_refused",
                id, a.id, k);
        return;
    }
    Record r;
    r.caster = a.caster;
    r.target = id;
    r.generation = gen;
    r.owner = owner;
    r.kind = k;
    r.effect = a.id;
    LARGE_INTEGER q{};
    QueryPerformanceCounter(&q);
    r.qpc = airborne ? prior_sample : uint64_t(q.QuadPart);
    if (k == Wave || pushdist) {
        const float n = std::sqrt(d2);
        r.direction[0] = dx / n;
        r.direction[1] = dy / n;
    }
    if (pushdist) {
        const float dz = sign * (dst.feet.z - src.feet.z), n = std::sqrt(d2 + dz * dz);
        r.direction[0] = dx / n;
        r.direction[1] = dy / n;
        r.direction[2] = dz / n;
        pushdist_corridor(r, dst, n);
    }
    // Previously unused sidecar word. Old peers ignore it and old hosts write zero.
    if (k == Wave && a.caster == host.player && offence01::repulse(a.spell) && (a.spell == 304 || a.spell == 305))
        r.padding = a.spell;
    if (airborne) r.padding |= 0x80000000u;
    host.records[i] = r;
    if (airborne && logger)
        logger(
            "AIRSTEER242 native_applied host=%u area=%08x target=%08x gen=%u owner=%u spell=%u effect=%llu action=away corridor=%u",
            host.epoch, host.area, id, gen, owner, a.spell, a.id, r.corridor.count);
    if (logger)
        logger(
            "FORCEPWR13J accepted target=%08x gen=%u owner=%u effect=%llu spell=%u kind=%s native_knock_ms=2500 direction=%.3f,%.3f caster=%08x area=%08x epoch=%u",
            id, gen, owner, a.id, a.spell, k == Wave ? "wave" : "push", double(r.direction[0]), double(r.direction[1]),
            a.caster, host.area, host.epoch);
}
inline uint64_t off_stamp = 0;
inline void clock(uint64_t now, uint64_t frequency, bool active) {
    // The normal creature bridge owns this clock when enabled; never advance it twice.
    auto& l = kja_cr02_bridge::layer;
    if (!kja_cr02_bridge::enabled) {
        if (active && off_stamp && now > off_stamp && frequency)
            l.unpaused_ms += std::min(250., double(now - off_stamp) * 1000. / double(frequency));
        l.paused = !active;
    }
    off_stamp = now;
}
inline void frame(const kja_enemy::FrameIn& in, const kja_cb_k2& cb) {
    auto& rt = kja_enemy::runtime;
    const bool context = in.requested && in.action && !in.paused && !in.gui && in.focus && !in.loading &&
                         !in.scripted && rt.live() && rt.peer_fresh && !kja_cr02_bridge::faulted && cb.host_epoch &&
                         rt.out.host_epoch == cb.host_epoch && rt.area == cb.area_id;
    if (host.epoch != cb.host_epoch || host.area != cb.area_id || host.player != cb.player_id) {
        host = Host{};
        for (auto& s : seen) s = {};
        for (unsigned j = 0; j < 8; ++j) {
            pushdist_last_effect[j] = 0;
            pushdist_saw_air[j] = pushdist_done[j] = false;
        }
    }
    host.epoch = cb.host_epoch;
    host.area = cb.area_id;
    host.player = cb.player_id;
    host.enabled = context ? 1u : 0u;
    host.pushdist = pushdist ? 1u : 0u;
    LARGE_INTEGER q{};
    QueryPerformanceCounter(&q);
    host.qpc = uint64_t(q.QuadPart);
    clock(host.qpc, kja_npc::frequency(), context);
    if (destructair::cast.serial && (!context || destructair::cast.epoch != host.epoch ||
                                     destructair::cast.area != host.area || destructair::cast.player != host.player))
        destructair::cast = {};
    if (context) {
        resolve();
        offence01::resolve();
        // The Force adapter remains available when creature02 is off; use the same ledger and recovery rules.
        auto& l = kja_cr02_bridge::layer;
        if (!l.enabled)
            for (auto& v : l.knock_victims)
                if (v.id && v.host == host.epoch && v.area == host.area) {
                    kja_cr02_native::Facts f{};
                    if (kja_cr02_bridge::op_facts(nullptr, v.id, f) && f.valid && f.area == host.area && f.hp > 0)
                        v.recovery.observe(l.unpaused_ms, (f.status & KJA_CR_ST_KNOCKDOWN) != 0);
                }
        for (unsigned i = 0; i < 7; ++i) {
            auto& r = rt.slot[i];
            const auto& o = rt.owner.slot[i];
            auto& fdVictim = destructair::cast.victims[i];
            if (fdVictim.id && !destructair::seat(i, fdVictim)) fdVictim = {};
            if (o.state != KJA_NPC_OWNED || !r.active_echo || r.grant.hp <= 0) {
                seen[i] = {};
                host.records[i] = {};
                continue;
            }
            const uintptr_t c = kja_enemy_native::creature(o.object_id);
            const bool down = (r.effects.mask & (KJA_NPC_E_KNOCKDOWN | kja_stun::hold_bits)) ||
                              (r.status.flags & (KJA_NPC_S_KNOCKDOWN | KJA_NPC_S_HELD));
            const bool md_on = (kja_mdforce13s1_bridge::features & kja_mdforce13s1::Knock) != 0;
            const bool busy =
                (r.effects.mask & kja_stun::hold_bits) || (r.status.flags & (KJA_NPC_S_KNOCKDOWN | KJA_NPC_S_HELD));
            observe(i, o.object_id, r.grant.generation, o.owner_epoch, c, down,
                    md_on && (r.effects.mask & KJA_NPC_E_KNOCKDOWN) != 0, busy);
        }
        const uintptr_t pc = kja_enemy_native::creature(cb.player_id);
        const bool down = (rt.player_effects.mask & (KJA_NPC_E_KNOCKDOWN | kja_stun::hold_bits)) ||
                          (rt.peer.player.flags & (KJA_NPC_JP_KNOCKDOWN | KJA_NPC_JP_HELD));
        if (cb.player_hp > 0)
            observe(7, cb.player_id, cb.host_epoch, cb.host_epoch, pc, down);
        else {
            seen[7] = {};
            host.records[7] = {};
        }
    } else if (!pushdist)
        for (auto& r : host.records) r = {}; // Retain the exact flight receipt through soft stops
    // A paid self-centred effect has no NPC grant dependency. Targeted requests still require its actor readback.
    const bool presentation =
        in.requested && in.action && !in.paused && !in.gui && in.focus && !in.loading && !in.scripted;
    offence01::frame(cb, presentation);
    kja_mdforce13s1_bridge::frame(host.player, host.epoch, host.area, host.qpc, context);
    if (mapping.open(true)) write(mapping.data, host);
}
// The tag shares the NPC effect snapshot, so a missing/torn optional sidecar cannot add generic Push momentum. Publish
// only an applied, externally cast Force interruption. The generic incapacitation bit also covers grenades, poison and
// scripts.
inline bool jetflight50Incoming(uint32_t player, uint32_t mask) {
    const auto pc = kja_enemy_native::creature(player);
    if (!pc) return false;
    const auto external = [player](uint32_t caster) {
        return caster && caster != player && caster != 0x7f000000u && kja_enemy_native::creature(caster);
    };
    const auto knockSpell = [](uint32_t spell) {
        return (push_row != ~0u && spell == push_row) || (wave_row != ~0u && spell == wave_row) ||
               offence01::pull(spell) || offence01::repulse(spell) || offence01::match(spell, 1303) ||
               offence01::match(spell, 1305) || offence01::match(spell, 1311);
    };
    if (mask & KJA_NPC_E_KNOCKDOWN) {
        Applied pushEffect{}, persistent{}, incomingDown{};
        const auto incoming = [&](const Applied& e) { return e.valid && external(e.caster) && knockSpell(e.spell); };
        if (applied(pc, pushEffect, persistent, &incomingDown) && (incoming(pushEffect) || incoming(incomingDown)))
            return true;
    }
    if (!(mask & (Whirl | KJA_NPC_E_HELPLESS))) return false;
    kja_grip::Applied effect{};
    if (!kja_grip_native::read_applied(pc, effect) || !effect.valid || effect.ambiguous || !effect.id ||
        !external(effect.caster))
        return false;
    // Both campaign copies of spells.2da bind these retail rows.
    return ((mask & Whirl) && effect.spell == 27u) ||
           ((mask & KJA_NPC_E_HELPLESS) && (effect.spell == 29u || effect.spell == 44u || effect.spell == 46u));
}
inline uint32_t mark(uint32_t id, uint32_t mask) {
    auto& rt = kja_enemy::runtime;
    if (id == rt.player && id != 0x7f000000u && (mask & (KJA_NPC_E_KNOCKDOWN | KJA_NPC_E_HELPLESS | Whirl)) &&
        jetflight50Incoming(id, mask)) {
        mask |= Jetflight50Incoming;
        if (logger && !(rt.player_effects.mask & Jetflight50Incoming))
            logger("JETFLIGHT50 incoming_effect actor=%08x mask=%x", id, mask);
    }
    if (!(mask & KJA_NPC_E_KNOCKDOWN) || !host.enabled || host.epoch != rt.out.host_epoch || host.area != rt.area ||
        host.player != rt.player)
        return mask;
    const uint64_t now = kja_npc::now(), freq = kja_npc::frequency();
    for (unsigned i = 0; i < 8; ++i) {
        const auto& r = host.records[i];
        if (r.target != id || !r.effect || !r.qpc || !freq || r.qpc > now || now - r.qpc > freq * 3) continue;
        const bool key = i == 7 ? r.target == rt.player && r.generation == host.epoch && r.owner == host.epoch
                                : rt.owner.slot[i].object_id == r.target && rt.owner.slot[i].owner_epoch == r.owner &&
                                      rt.slot[i].grant.generation == r.generation;
        if (key) return mask | NativeDown;
    }
    return mask;
}
inline void configure(const wchar_t* ini, void (*log)(const char*, ...)) {
    kja_mdforce13s1_bridge::configure(ini, log);
    logger = log;
    pushdist = GetPrivateProfileIntW(L"kja", L"pushdist13p", 1, ini) != 0;
    if (logger)
        logger("PUSHDIST13P bridge config enabled=%d authority=native_effect endpoint=K2_walkmesh", int(pushdist));
    push = GetPrivateProfileIntW(L"kja", L"force_push_knockdown13j", 1, ini) != 0;
    wave = GetPrivateProfileIntW(L"kja", L"force_wave_motion13j", 1, ini) != 0;
    whirl = GetPrivateProfileIntW(L"kja", L"force_whirlwind_native13j", 1, ini) != 0;
    if (logger)
        logger("FORCEPWR13J config push=%d wave=%d whirlwind=%d authority=native_effect knock_rules=KNOCK01", int(push),
               int(wave), int(whirl));
}
}

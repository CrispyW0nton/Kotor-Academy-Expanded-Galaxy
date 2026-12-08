#pragma once
// Versioned copy of grip_native_GRIP01_v002.h. Include after enemy_runtime. All native reads on its pinned game thread,
// under SEH.
//  - GRIP02 mapping (protocol/kja_grip_win_GRIP02_v001.h, Version2): a GRIP01-only JA never maps it (STUN01 fallback).
//  - attribute: the creator-less candidate status comes from the resolved tiers (native_status), and an ok verdict also
//    needs the tier of the native last spell to name that status. Choke (status 7) is attributed for the PLAYER only,
//    through the unchanged cast-record + post-rise last-caster/spell match + foreign-caster veto. A failed attribution
//    leaves the effect to STUN01 exactly as before (no authorize).
//  - A SuspendOnRelease grant keeps its authorization through soft host stops (pause, menu, focus, player held): the
//    native effect still runs and JA keeps the victim suspended. Hard stops, EffectGone and Death still withdraw it.
//  - defer_death accepts the Suspended echo phase.
#include "kjfd_shared.h"
#include "grip_config_GRIP02_v001.h"
#include "mdforce13s1_impact_v002.h"
#include "force_tiers_native_FORCETIER01_v002.h"
#include "../../protocol/kja_grip_win_GRIP02_v001.h"
#include <fstream>
#include "grip_effect_GRIP02_v001.h"
#include "grasp241_candidates_v001.h"
#include "../../protocol/kja_grip_CRUSH03_v001.h"
#include "../../protocol/kja_grip_placement_CHOKEKILL13J_v001.h"
#include "ragdoll01_physics_v001.h"
#include "../../protocol/dominion_edge_v001.h"
#include "../../protocol/dominion_fresh_wire_v001.h"
namespace kja_grip_native {
using namespace kja_grip;
inline Mapping4 mapping;
inline Host out{};
inline Peer4 peer{};
inline bool coherent_grip_sample = false;
inline uint32_t cast_press = 0, dominion_press = 0;
inline bool gripctrl_wait_up = false;
inline constexpr uint32_t WoundRow = 50;  // Paired installed spells.2da: FORCE_POWER_WOUND.
inline constexpr uint32_t CrushRow = 177; // FORCE_POWER_FORCE_CRUSH, paired native provider.
inline bool gripctrl_single(uint32_t row, uint32_t status) {
    return ((row == 9 || row == WoundRow) && status == 7) || (row == CrushRow && status == CrushStatus);
}
inline bool gripctrl_spell(uint32_t row) {
    return row == 9 || row == 32 || row == WoundRow || row == CrushRow;
}
inline constexpr unsigned GripCtrlDominionLimit = 3;
inline constexpr unsigned GripCtrlFormationShift = 8;
inline constexpr uint32_t GripCtrlView = 0x314a4647u;
inline kja_grip_config::Config config;
inline bool resolved = false, failed = false;
inline DWORD thread = 0;
inline uint32_t last_player = ~0u, last_area = ~0u, last_epoch = 0;
inline void (*logger)(const char*, ...) = nullptr;
namespace dominion_fresh = kja_dominion_return_fresh262;
struct Seen {
    uint32_t return_edge = 0;
    unsigned return_trace = 0;
    uint64_t return_next_log = 0;
    uint32_t id = ~0u, epoch = 0, generation = 0, mask = 0, rev = 0;
    bool seeded = false;
    uint64_t attr_id = 0;
    uint32_t attr_caster = 0, attr_spell = ~0u; // Cached attribution per effect id
    uint64_t consumed = 0, rise_ms = 0;         // Authorization window per effect id
    uint64_t hold_started_ms = 0;
    uint32_t hold_press = 0;
    uint32_t soft_logged = 0;
    uint64_t last_effect = 0;
}; // Soft host stop retained (logged once per stop value)
inline Seen seen[Slots];
struct CastProof {
    uint32_t spell = ~0u, target = ObjectInvalid, player = ObjectInvalid, epoch = 0, area = 0, id = 0;
    uint64_t ms = 0;
    unsigned landed = 0;
    uint32_t press = 0;
    bool summarized = false;
};
struct GripCandidate {
    uint32_t id = 0, owner = 0, generation = 0;
    uint64_t before = 0;
    bool read = false;
};
inline CastProof cast_proof;
inline GripCandidate candidates[Slots]{};
inline kja_grasp241::CandidateSet<KJA_CB_ENTITIES + Slots> dominion_candidates;

inline bool fresh_cast_candidate(uint32_t slot, const kja_npc_grant& grant, const Applied& effect) {
    if (!effect.valid || effect.ambiguous || !effect.id) return false;
    if (cast_proof.spell == 32) {
        const auto* candidate = dominion_candidates.find(grant.object_id, grant.generation);
        return candidate && candidate->fresh(effect.id);
    }
    const auto& c = candidates[slot];
    return c.read && c.id == grant.object_id && c.owner == grant.owner_epoch && c.generation == grant.generation &&
           effect.id != c.before;
}
inline bool (*dominion_marker)(uint32_t, uint32_t) = nullptr;

inline bool cast_input_matches() {
    return !out.stop_reason && out.f_held && cast_proof.press == cast_press && cast_proof.id &&
           cast_proof.player == out.player_id && cast_proof.area == out.area_id && cast_proof.epoch == out.host_epoch;
}
inline bool grip_cast_current(uint64_t now) {
    return cast_input_matches() && cast_proof.ms && now >= cast_proof.ms && now - cast_proof.ms <= CastMs;
}

inline bool dominion_status(uint32_t spell, uint32_t status) {
    return spell == 32 && (status == 7 || status == 10);
}
inline std::array<uint32_t, KJA_CB_ENTITIES> overflow_logged{};
inline unsigned overflow_count = 0;
inline uint64_t overflow_polled = 0;
inline int native_dc(uint32_t player, uint32_t spell) {
    __try {
        const uintptr_t c = kja_enemy_native::creature(player);
        return c ? reinterpret_cast<int(__thiscall*)(uintptr_t, int)>(0x58a1c0)(c, int(spell)) : -1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
inline int native_fort(uint32_t target, int effects) {
    __try {
        const uintptr_t c = kja_enemy_native::creature(target);
        const uintptr_t stats = c ? kja_cb_native::field<uintptr_t>(c, 0x1198) : 0;
        return stats ? int(reinterpret_cast<int8_t(__thiscall*)(uintptr_t, int)>(0x6ba620)(stats, effects ? 0 : 1))
                     : -999;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -999;
    }
}
inline Cast cast;            // Last accepted moving-tier F-cast (dispatch); single use
inline bool jka_grip = true; // FORCEJKA: Choke/Kill drop on release; native save/damage unchanged
inline bool choke_throw = true;
inline bool held_dead = true, jka_motion = true, impact_damage = true;
inline bool death_position = true;
inline uint32_t position_logged[Slots]{}, death_logged[Slots]{};
inline uint64_t death_wait_since[Slots]{};
inline uint32_t impact_seen[Slots]{};
inline bool (*throw_knockdown)(void*, uint32_t) = nullptr; // existing kja_sr_knock path, same as KNOCK
inline uint32_t landing_seen[Slots]{}, landing_armed[Slots]{};
inline bool verbose = false; // Debug level; k2_hold skips (every player Choke) log only when set
#include "dominion_lease258_host_v001.inl"
#include "host_ground_v001.inl"
inline uint32_t (*return_input)(bool, bool, bool, bool, bool) = nullptr;
inline dominion_fresh::Witness (*return_publish)() = nullptr;
inline const dominion_fresh::QueueSample* return_queue = nullptr;
inline void configure(const wchar_t* ini, DWORD gt, void (*log)(const char*, ...)) {
    thread = gt;
    logger = log;
    jka_grip = GetPrivateProfileIntW(L"kja", L"force_jka_grip", 1, ini) != 0;
    choke_throw = GetPrivateProfileIntW(L"kja", L"force_choke_throw", 1, ini) != 0;
    jka_motion = GetPrivateProfileIntW(L"kja", L"kja_grip_throw_mode", 1, ini) != 0;
    held_dead = GetPrivateProfileIntW(L"kja", L"grip_held_dead", 1, ini) != 0;
    impact_damage = GetPrivateProfileIntW(L"kja", L"grip_impact_damage", 1, ini) != 0;
    death_position = GetPrivateProfileIntW(L"kja", L"choke_death_position", 1, ini) != 0;
    if (logger)
        logger("CHOKEKILL13J config enabled=%d mapping=v4 ordinary_jump_limit_m=3 proof=feet_generation_epoch_revision",
               int(death_position));
    if (logger)
        logger("CRUSH03 bridge mode=%d held_dead=%d impact_damage=%d mapping=CHOKEKILL13J.v4", int(jka_motion),
               int(held_dead), int(impact_damage));
    if (logger) logger("CRUSH02 bridge force_choke_throw=%d state=KnockLease knockdown=kja_sr_knock", int(choke_throw));
    if (logger)
        logger("FORCEJKA grip config source_v001 enabled=%d landed_only=1 release=drop crush=unchanged", int(jka_grip));
    const auto path = std::filesystem::path(ini).parent_path() / L"kja_force_physics.ini";
    std::ifstream f(path);
    std::string why;
    if (!f || !kja_grip_config::parse(f, config, why)) {
        config = {};
        if (logger)
            logger("GRIP01 data kja_force_physics.ini ok=0 reason=%s; STUN01 fallback", f ? why.c_str() : "missing");
    }
}
inline const char* mode_name(uint32_t m) {
    return m == HoldMove ? "hold_move" : m == LiftMoveCrush ? "lift_move_crush" : "k2_hold";
}
inline void prepare() {
    if (resolved || !config.valid || !kja_force_tiers_native::prepare()) return;
    if (jka_motion || jka_grip) {
        // Wound uses the tier-1 motion values and must supply its own native status-7 effect.
        bool wound = false;
        for (const auto& t : config.tiers)
            if (kja_force_tiers::lower(t.label) == "force_power_wound") wound = true;
        if (!wound)
            for (const auto& t : config.tiers)
                if (kja_force_tiers::lower(t.label) == "force_power_choke") {
                    auto w = t;
                    w.label = "FORCE_POWER_WOUND";
                    w.v.tier = 1;
                    config.tiers.push_back(w);
                    break;
                }
    }
    kja_grip_config::resolve(config, kja_force_tiers_native::runtime.rows);
    resolved = true;
    uint32_t rows[3] = {~0u, ~0u, ~0u};
    for (const auto& t : config.tiers) {
        if (t.v.tier >= 1 && t.v.tier <= 3) rows[t.v.tier - 1] = t.row;
        if (logger && t.row == ~0u) logger("GRIP01 label=%s missing/ambiguous; K2-only", t.label.c_str());
        // One line per tier with the new keys, so a live log shows which contract is active.
        if (logger)
            logger(
                "GRIP02 tier label=%s row=%d mode=%s native_status=%u lift=%.1f flags=%u hover_floor=%d suspend_on_release=%d"
                " yaw_aim=%d hold_cap_ms=%u",
                t.label.c_str(), t.row == ~0u ? -1 : int(t.row), mode_name(t.v.mode), t.native_status,
                double(t.v.lift_units), flags(t.v), int(has(t.v, HoverFloor)), int(has(t.v, SuspendOnRelease)),
                int(has(t.v, YawAim)), t.v.hold_cap_ms);
    }
    if (logger)
        logger("GRIP01 data kja_force_physics.ini ok=1 choke=%u kill=%u crush=%s", rows[0], rows[1],
               rows[2] == ~0u ? "missing" : std::to_string(rows[2]).c_str());
}
// Called before ENEMY01 tick. Do not infer F from JA binds or globally poll a key.
inline void visible_grip_result(const char* reason);
inline void input(uint32_t stop, bool held, uint32_t player, uint32_t area, uint32_t epoch, bool observed = true,
                  bool physicalF = false, bool routeF = false, bool ownerF = false) {
    if (GetCurrentThreadId() != thread) return;
    if (!observed && !stop) stop = Focus;
    if (!stop) {
        if (last_player != ~0u && player != last_player)
            stop = PartySwitch;
        else if ((last_epoch && epoch != last_epoch) || (last_area != ~0u && area != last_area))
            stop = Area;
    }
    last_player = player;
    last_area = area;
    last_epoch = epoch;
    const bool raw_held = held;
    if (stop)
        gripctrl_wait_up = true;
    else if (observed && !held)
        gripctrl_wait_up = false;
    held = held && !stop && !gripctrl_wait_up;
    const bool newPress = !stop && held && !out.f_held;
    if (newPress) cast_press = kja_npc::next_epoch(cast_press);
    const auto edge = return_input ? return_input(!stop && observed && routeF, held, physicalF, newPress, ownerF) : 0;
    if (edge && logger) {
        logger("DOMINIONRETURN260 bind host=%u area=%08x caster=%08x routed=%u edge=%08x", epoch, area, player,
               cast_press, edge);
        logger("DOMINIONEDGE261 join host=%u routed=%u edge=%08x delayed=%d", epoch, cast_press, edge, int(!newPress));
    }
    if (gripctrl_spell(cast_proof.spell) && (stop || !held)) {
        if (!stop && !cast_proof.summarized) visible_grip_result("f_up");
        if (logger)
            logger("GRIPCTRL121 cancel cast=%u epoch=%u press=%u reason=%s", cast_proof.id, cast_proof.epoch,
                   cast_proof.press, stop ? reason_name(stop) : "f_up");
        cast_proof = {};
        cast = {};
    }
    if (logger && (stop != out.stop_reason || held != (out.f_held != 0)))
        logger("GRIPCTRL121 input epoch=%u area=%08x player=%08x press=%u raw=%d held=%d stop=%s observed=%d", epoch,
               area, player, cast_press, int(raw_held), int(held), reason_name(stop), int(observed));
    out.player_id = player;
    out.area_id = area;
    out.host_epoch = epoch;
    out.stop_reason = stop;
    out.qpc = out.f_qpc = kja_npc::now();
    out.f_held = held ? 1u : 0u;
    Peer4 sample{};
    coherent_grip_sample = mapping.open(true) && kja_npc::read(mapping.data->ja, sample);
    if (coherent_grip_sample) peer = sample;
}
// Match the original native effect or its attribution cached at admission.
inline bool gripctrl_same_effect(uint32_t i, const Applied& effect) {
    const auto& a = out.grants[i];
    const auto& s = seen[i];
    return effect.valid && !effect.ambiguous && effect.status == a.status && effect.id == a.effect_id &&
           ((effect.caster == a.caster && effect.spell == a.spell) ||
            (effect.caster == ObjectInvalid && effect.spell == ~0u && s.attr_id == effect.id &&
             s.attr_caster == a.caster && s.attr_spell == a.spell));
}
// A large ordinary step is still refused. Only the SAME current, traced grip body may corroborate it through the
// independent v4 echo. Never infer permission from HP or distance alone.
inline bool transform_ok(int i, const kja_npc_status& st) {
    auto& rt = kja_enemy::runtime;
    if (i < 0 || i >= int(Slots) || out.stop_reason || !mapping.data || !rt.live() || !rt.peer_fresh) return false;
    const auto& a = out.grants[i];
    const auto& e = peer.slots[i];
    const auto& r = rt.slot[i];
    if ((!death_position || !jka_motion) && !(gripctrl_spell(a.spell) && a.values.reserved[1] == GripCtrlView))
        return false;
    if (!coherent_grip_sample || !e.reserved2 || e.reserved2 != rt.peer.producer_session) return false;
    if (!a.revision || a.values.mode == K2Hold || a.caster != out.player_id || !key(a, r.grant, uint32_t(i)) ||
        !kja_npc::echoes(st, r.grant) || st.state != KJA_NPC_JA_ACTIVE || kja_companion::ally(r.grant) ||
        e.id != a.id || e.owner_epoch != a.owner_epoch || e.revision != a.revision ||
        e.generation != r.grant.generation || e.sample_frame != st.frame || e.sample_qpc != st.qpc ||
        peer.host_epoch != out.host_epoch ||
        (e.reserved & (MotionJka | PlacementProof)) != (MotionJka | PlacementProof))
        return false;
    if (e.phase != Holding && e.phase != Falling && e.phase != Landed && e.phase != Suspended) return false;
    if (a.authorized && a.release_reason != None) return false;
    const bool scoped = gripctrl_spell(a.spell) && a.values.reserved[1] == GripCtrlView;
    if (!a.authorized &&
        (e.phase == Holding || e.phase == Suspended ||
         (a.release_reason != EffectGone && a.release_reason != Death && !(scoped && a.release_reason == FUp))))
        return false;
    if (a.authorized && a.spell == 32 && !dominion_lease_active_allowed(r.grant)) return false;
    if (scoped && e.phase == Holding) {
        Applied effect{};
        if (!out.f_held || seen[i].hold_press != cast_press || r.grant.hp <= 0 ||
            !(dominion_ground_grant(a) ? dominion_ground_active(unsigned(i), r.grant, effect)
                                       : read_applied(kja_enemy_native::creature(a.id), effect)) ||
            !gripctrl_same_effect(i, effect))
            return false;
    }
    const uint64_t now = kja_npc::now(), freq = kja_npc::frequency();
    if (!kja_npc::fresh(peer.qpc, now, freq) || !kja_npc::fresh(st.qpc, now, freq) ||
        !kja_npc::fresh(e.sample_qpc, now, freq))
        return false;
    if (!kja_cb::finite(st.feet) || !kja_cb::finite(e.placement_feet) || !std::isfinite(st.yaw)) return false;
    for (float v : e.velocity)
        if (!std::isfinite(v)) return false;
    const float dx = st.feet.x - e.placement_feet.x, dy = st.feet.y - e.placement_feet.y,
                dz = st.feet.z - e.placement_feet.z;
    if (dx * dx + dy * dy + dz * dz > .0004f) return false; // <=2 cm: separate seqlocks must corroborate this position
    // Existing tier range is finite/bounded by the parser. Also bound recovery from an old accepted position.
    const float range = a.values.range_units / KJA_DEFAULT_UNITS_PER_METRE;
    const float x = st.feet.x - r.feet.x, y = st.feet.y - r.feet.y, z = st.feet.z - r.feet.z;
    if (!std::isfinite(range) || range <= 0 || range > 60.f || !kja_cb::finite(r.feet) ||
        x * x + y * y + z * z > range * range)
        return false;
    if (position_logged[i] != a.revision && x * x + y * y + z * z > 9.f) {
        position_logged[i] = a.revision;
        if (logger)
            logger(
                "CHOKEKILL13J transform id=%08x generation=%u owner=%u revision=%u phase=%s accepted=(%.3f,%.3f,%.3f) proof=paired_feet limit=ordinary_3m_unchanged",
                a.id, e.generation, a.owner_epoch, a.revision, phase_name(e.phase), st.feet.x, st.feet.y, st.feet.z);
    }
    return true;
}
// Death only: keep the native HP/XP/death decision, retain the JA body until its gravity landing. Never wait through
// area/load/script ownership boundaries or a stale peer.
inline bool gripctrl_transform_required(int i) {
    const auto& a = out.grants[i];
    if (!gripctrl_spell(a.spell) || a.values.reserved[1] != GripCtrlView) return false;
    const auto& e = peer.slots[i];
    // Refuse the ordinary short-step fallback while the peer still echoes the revoked hold.
    return a.authorized || ((e.phase == Holding || e.phase == Falling) && peer.host_epoch == out.host_epoch &&
                            e.id == a.id && e.owner_epoch == a.owner_epoch && e.revision == a.revision);
}
// Select the accepted actor's feet throughout render/cull/skin. A missing new proof leaves the last accepted feet in
// place and cannot admit a new position.
inline bool dominion_render_owner(int i) {
    const auto& a = out.grants[i];
    const auto& r = kja_enemy::runtime.slot[i];
    return a.spell == 32 && a.values.reserved[1] == GripCtrlView && a.revision && a.effect_id &&
           a.caster == out.player_id && key(a, r.grant, uint32_t(i)) && seen[i].generation == r.grant.generation &&
           gripctrl_transform_required(i) && !out.stop_reason;
}
inline bool gripctrl_readback(uintptr_t c, uintptr_t cc, uintptr_t gob, kja_vec3& server, kja_vec3& client,
                              kja_vec3& render) {
    __try {
        server = kja_enemy_native::field<kja_vec3>(c, 0x94);
        client = kja_enemy_native::client_pos(cc);
        render = kja_enemy_native::field<kja_vec3>(gob, 0xa4);
        return kja_cb::finite(server) && kja_cb::finite(client) && kja_cb::finite(render);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline void gripctrl_pose(int i, const kja_npc_status& st, uintptr_t c, uintptr_t cc, uintptr_t gob,
                          const kja_vec3& feet, bool committed) {
    const auto& a = out.grants[i];
    if (!logger || !gripctrl_transform_required(i) || !transform_ok(i, st)) return;
    static uint32_t sampled_revision[Slots]{};
    static uint64_t sampled_ms[Slots]{};
    const uint64_t now = GetTickCount64();
    if (sampled_revision[i] == a.revision && now - sampled_ms[i] < 125) return;
    sampled_revision[i] = a.revision;
    sampled_ms[i] = now;
    kja_vec3 server{}, client{}, render{};
    const bool read = committed && gripctrl_readback(c, cc, gob, server, client, render);
    const auto matches = [&](const kja_vec3& point) {
        const float x = point.x - st.feet.x, y = point.y - st.feet.y, z = point.z - st.feet.z;
        return x * x + y * y + z * z <= .0004f;
    };
    const bool ok = read && (a.spell != 32 || (matches(server) && matches(client) && matches(render)));
    logger("GRIPCTRL121 pose epoch=%u press=%u target=%08x gen=%u owner=%u rev=%u effect=%016llx frame=%u ok=%d "
           "peer=(%.4f,%.4f,%.4f) trace=(%.4f,%.4f,%.4f) cmd=(%.4f,%.4f,%.4f) server=(%.4f,%.4f,%.4f) "
           "client=(%.4f,%.4f,%.4f) render=(%.4f,%.4f,%.4f)",
           out.host_epoch, seen[i].hold_press, a.id, st.generation, a.owner_epoch, a.revision,
           (unsigned long long)a.effect_id, st.frame, int(ok), st.feet.x, st.feet.y, st.feet.z,
           peer.slots[i].placement_feet.x, peer.slots[i].placement_feet.y, peer.slots[i].placement_feet.z, feet.x,
           feet.y, feet.z, server.x, server.y, server.z, client.x, client.y, client.z, render.x, render.y, render.z);
}
inline bool owns_grip_pose(uint32_t target) {
    auto& rt = kja_enemy::runtime;
    const int i = rt.owner.find_owning(target);
    if (i < 0 || i >= int(Slots) || !rt.live() || !mapping.data) return false;
    const auto& grant = out.grants[i];
    if (!grant.revision || !grant.effect_id || grant.values.mode == K2Hold ||
        !key(grant, rt.slot[i].grant, uint32_t(i)))
        return false;
    // Render ownership is released by Owner::release. Block a pending grant too.
    if (grant.authorized) return true;
    const auto& e = peer.slots[i];
    return e.id == target && e.owner_epoch == grant.owner_epoch && e.revision == grant.revision &&
           e.generation == rt.slot[i].grant.generation &&
           (e.phase == Holding || e.phase == Suspended || e.phase == Falling || e.phase == Landed);
}
inline bool defer_death(int i, kja_mdrag13s1::ThrowRelease* motion) {
    if (i < 0 || i >= int(Slots) || out.stop_reason || !mapping.data) return false;
    const auto& g = out.grants[i];
    const auto& e = peer.slots[i];
    auto& rt = kja_enemy::runtime;
    if (!g.revision || g.values.reserved[1] == GripCtrlView || g.values.mode == K2Hold ||
        !key(g, rt.slot[i].grant, uint32_t(i)) || peer.host_epoch != out.host_epoch ||
        !kja_npc::fresh(peer.qpc, kja_npc::now(), kja_npc::frequency()) || e.id != g.id ||
        e.owner_epoch != g.owner_epoch || e.revision != g.revision)
        return false;
    // A suspended victim is still in the air; JA drops it on Death and lands it before the body is released.
    if (e.phase != Holding && e.phase != Falling && e.phase != Landed && e.phase != Suspended) return false;
    auto& r = rt.slot[i];
    if (!r.active_echo || !r.have_transform || !rt.peer_fresh) return false;
    const bool placed =
        death_position && jka_motion && (e.reserved & (MotionJka | PlacementProof)) == (MotionJka | PlacementProof);
    const bool heldEpisode = motion && held_dead && g.authorized && g.spell != 32 && e.phase == Holding && out.f_held &&
                             cast_press && seen[i].hold_press == cast_press && g.caster == out.player_id;
    if (heldEpisode && !placed) {
        if (logger)
            logger("RAGDOLL03 held_fallback id=%08x revision=%u reason=no_placement_proof grip_presentation=stock",
                   g.id, g.revision);
        return false;
    }
    if (placed) {
        // Wait for a coherent accepted sample, never release a corpse at a rejected/stale transform. Normal
        // stale/identity/scene checks above still terminate this ownership immediately.
        const uint64_t now = kja_npc::now(), freq = kja_npc::frequency();
        if (e.generation != r.grant.generation || !kja_npc::echoes(r.status, r.grant) ||
            r.status.state != KJA_NPC_JA_ACTIVE || !kja_npc::fresh(r.status.qpc, now, freq) ||
            !kja_npc::fresh(e.sample_qpc, now, freq))
            return false;
        const float x = r.feet.x - r.status.feet.x, y = r.feet.y - r.status.feet.y, z = r.feet.z - r.status.feet.z;
        if (!transform_ok(i, r.status) || x * x + y * y + z * z > .0004f) {
            if (heldEpisode) {
                if (logger)
                    logger(
                        "RAGDOLL03 held_fallback id=%08x revision=%u reason=unaccepted_position grip_presentation=stock",
                        g.id, g.revision);
                return false;
            }
            // A split publication may need the next JA frame. Never hold a corpse indefinitely on malformed proof.
            const uint64_t ms = GetTickCount64();
            if (!death_wait_since[i]) death_wait_since[i] = ms;
            if (ms >= death_wait_since[i] && ms - death_wait_since[i] <= 250) return true;
            if (logger)
                logger(
                    "CHOKEKILL13J coherence_timeout id=%08x revision=%u native_fallback=1 accepted_position_unchanged=1",
                    g.id, g.revision);
            return false;
        }
        death_wait_since[i] = 0;
    }
    kja_groundclip13q::clamp(g.id, r.feet, "choke_death_drop");
    const uintptr_t c = kja_enemy_native::creature(g.id);
    const uintptr_t cc = kja_enemy_native::client_creature(c);
    if (!kja_enemy_native::write_server(c, r.feet, r.yaw) ||
        (placed && !kja_enemy_native::write_server_raw(c, r.feet, r.yaw)) ||
        !kja_enemy_native::write_client(cc, r.feet, r.yaw))
        return false;
    if (placed) {
        const uintptr_t gob = kja_enemy_native::gob_of(cc);
        if (gob) {
            float q[4];
            rt.gob_quat(r.yaw, q);
            kja_enemy_native::write_gob(gob, r.feet, q);
        }
        const uint32_t logKey = e.phase == Landed ? ~g.revision : g.revision;
        if (death_logged[i] != logKey) {
            death_logged[i] = logKey;
            if (logger)
                logger(
                    "CHOKEKILL13J death id=%08x revision=%u phase=%s feet=(%.3f,%.3f,%.3f) ground=%d native_death=unchanged",
                    g.id, g.revision, phase_name(e.phase), r.feet.x, r.feet.y, r.feet.z,
                    int((r.status.flags & KJA_NPC_S_GROUND) != 0));
        }
    }
    // A survivor stays on the ordinary impact / knockdown path. For a dead target the returned motion describes the
    // paired status AFTER native placement.
    const bool carry = rag01::held_death(g.authorized, e.phase == Holding, heldEpisode, coherent_grip_sample && placed,
                                         kja_companion::ally(r.grant), unsigned(i));
    const bool flying = e.phase == Falling && (e.reserved & MotionThrown) && !(e.reserved & MotionGround);
    if (motion && coherent_grip_sample && placed && (carry || flying) && e.reserved2 &&
        e.reserved2 == rt.peer.producer_session && g.effect_id && g.caster == rt.player &&
        rt.combat_context.host_epoch == out.host_epoch && rt.area == out.area_id &&
        rt.owner.slot[i].object_id == g.id && rt.owner.slot[i].generation == e.generation &&
        rt.owner.slot[i].owner_epoch == g.owner_epoch && kja_mdrag13s1::rag01_prepare_throw) {
        motion->host = out.host_epoch;
        motion->area = out.area_id;
        motion->session = e.reserved2;
        motion->target = g.id;
        motion->generation = e.generation;
        motion->owner = g.owner_epoch;
        motion->revision = g.revision;
        motion->effect = g.effect_id;
        motion->qpc = e.sample_qpc;
        motion->frame = e.sample_frame;
        motion->feet = r.feet;
        motion->metresPerSecond = {e.velocity[0] / KJA_DEFAULT_UNITS_PER_METRE,
                                   e.velocity[1] / KJA_DEFAULT_UNITS_PER_METRE,
                                   e.velocity[2] / KJA_DEFAULT_UNITS_PER_METRE};
        if (carry) {
            motion->held = true;
            motion->caster = g.caster;
            motion->press = cast_press;
            motion->massGrip = g.spell == 32;
            motion->groupSlot = motion->massGrip ? unsigned(i) : 0u;
            const uint32_t cap = g.values.hold_cap_ms;
            motion->holdUntilMs = seen[i].hold_started_ms + std::min(cap ? cap : 6000u, 6000u);
            motion->rangeMetres = g.values.range_units / KJA_DEFAULT_UNITS_PER_METRE;
            motion->gripPoint = {e.hold_point[0] / KJA_DEFAULT_UNITS_PER_METRE,
                                 e.hold_point[1] / KJA_DEFAULT_UNITS_PER_METRE,
                                 e.hold_point[2] / KJA_DEFAULT_UNITS_PER_METRE};
        }
        if (kja_mdrag13s1::rag01_prepare_throw(*motion)) return false;
    }
    if (heldEpisode) {
        if (logger)
            logger("RAGDOLL03 held_fallback id=%08x revision=%u reason=handoff_refused grip_presentation=stock", g.id,
                   g.revision);
        return false; // native release cannot wait on optional held presentation
    }
    if (e.phase == Landed) return (r.status.flags & KJA_NPC_S_GROUND) == 0;
    return true;
}
// Why an owned HELPLESS rise was not authorized, once per effect id. The cast record and the native last-spell-cast-at
// pair are appended so an unattributed skip shows whether the native fields lag (plan open item 3).
inline void skip(uint32_t i, const kja_npc_grant& g, const Applied& e, bool good, const kja_grip_config::Tier* tier,
                 bool hostile, const char* forced, uint64_t now) {
    const char* why = forced;
    bool k2_hold = false;
    if (!why) {
        if (!good || failed)
            why = "read_fault";
        else if (!e.valid || !e.id)
            why = "no_effect";
        else if (e.ambiguous)
            why = "ambiguous";
        else if (e.caster == ObjectInvalid)
            why = "unattributed";
        else if (e.caster != out.player_id)
            why = "caster";
        else if (!tier)
            why = "no_tier";
        else if (tier->v.mode == K2Hold) {
            why = "k2_hold";
            k2_hold = true;
        } else if (out.stop_reason)
            why = "stop";
        else if (!hostile)
            why = "not_hostile";
        else
            why = "state";
    }
    if (!logger || (k2_hold && !verbose)) return;
    uint32_t lc = ObjectInvalid, ls = ~0u;
    const bool native = read_cast_at(kja_enemy_native::creature(g.object_id), lc, ls);
    const bool mine = cast.ms && cast.target == g.object_id;
    logger("GRIP01 skip slot=%u id=%08x effect=%016llx status=%u creator=%08x spell=%d reason=%s stop=%s"
           " cast_spell=%d cast_age_ms=%lld native=%d last_caster=%08x last_spell=%d",
           i, g.object_id, (unsigned long long)e.id, e.status, e.caster, int(e.spell), why,
           reason_name(out.stop_reason), mine ? int(cast.spell) : -1, mine ? (long long)(now - cast.ms) : -1ll,
           int(native), lc, int(ls));
}
inline bool impact_native(uint32_t caster, uint32_t victim, uint32_t area, uint32_t spell) {
    // JA reports contact, never a damage amount. Off means NO impact damage.
    if (spell != 32 && !(kja_mdforce13s1_bridge::features & kja_mdforce13s1::Impact)) return false;
    __try {
        const uintptr_t srv = kja_cb_native::server();
        const uintptr_t t = srv ? kja_cb_native::creature(srv, victim) : 0;
        const uintptr_t a = srv ? kja_cb_native::creature(srv, caster) : 0;
        if (!t || !a || kja_cb_native::field<uint32_t>(t, 0x90) != area ||
            kja_cb_native::field<uint32_t>(a, 0x90) != area || kja_cb_native::hp(t) <= 0 || kja_cb_native::hp(a) <= 0 ||
            !kja_cb_native::is_enemy(srv, victim, caster))
            return false;
        int save = -1, amount = 0;
        const int dc = native_dc(caster, spell);
        const bool rolled = kja_mdforce13s1_native::roll(caster, victim, dc, save, amount);
        if (logger)
            logger(
                "MDFORCE13S1 impact_roll caster=%08x target=%08x spell=%u dc=%d save=%d damage=%d rolled=%d dice=K2_2d6",
                caster, victim, spell, dc, save, amount, int(rolled));
        if (!rolled || save != 0 || !amount) return false;
        // Resolve again after the VM actions; no native pointer survives a script-capable operation.
        const uintptr_t current_srv = kja_cb_native::server();
        const uintptr_t current = current_srv ? kja_cb_native::creature(current_srv, victim) : 0;
        const uintptr_t current_caster = current_srv ? kja_cb_native::creature(current_srv, caster) : 0;
        if (!current || !current_caster || kja_cb_native::field<uint32_t>(current, 0x90) != area ||
            kja_cb_native::field<uint32_t>(current_caster, 0x90) != area || kja_cb_native::hp(current) <= 0 ||
            kja_cb_native::hp(current_caster) <= 0 || !kja_cb_native::is_enemy(current_srv, victim, caster))
            return false;
        int16_t types[15];
        for (auto& v : types) v = -1;
        types[0] = int16_t(amount);
        kja_cb::DamageEffect data{};
        if (!kja_cb::format_damage(types, amount, data)) return false;
        const uintptr_t effect = kja_cb_native::effect(caster, data);
        if (!effect) return false;
        kja_cb_native::apply(current, effect);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline void log_overflow(const kja_cb_k2& cb, uint64_t now) {
    if (!logger || !kja_mdrag13s1::rag01_enabled || out.stop_reason || !out.f_held || cast_proof.spell != 32 ||
        !cast_proof.ms || now - cast_proof.ms > CastMs || cast_proof.player != out.player_id ||
        cast_proof.epoch != out.host_epoch || cb.area_id != out.area_id || cb.host_epoch != out.host_epoch ||
        now - overflow_polled < 200)
        return;
    overflow_polled = now;
    const auto& rt = kja_enemy::runtime;
    for (unsigned i = 0; i < cb.entity_count && i < KJA_CB_ENTITIES && overflow_count < overflow_logged.size(); ++i) {
        const auto& e = cb.entities[i];
        if (!kja_cb::valid(e) || e.object_id == out.player_id ||
            std::find(overflow_logged.begin(), overflow_logged.begin() + overflow_count, e.object_id) !=
                overflow_logged.begin() + overflow_count)
            continue;
        const int owned = rt.owner.find_owning(e.object_id);
        if (owned >= 0 && owned < int(Slots) && key(out.grants[owned], rt.slot[owned].grant, uint32_t(owned)) &&
            out.grants[owned].authorized)
            continue;
        Applied effect{};
        if (!read_applied(kja_enemy_native::creature(e.object_id), effect) || !effect.valid || effect.ambiguous ||
            effect.spell != 32 || effect.caster != out.player_id)
            continue;
        // An ordinary slot can be publishing its first authorize, so avoid labelling it overflow.
        const auto* candidate = dominion_candidates.find(e.object_id, e.generation);
        if (owned >= 0 && owned < int(Slots) && candidate && !candidate->consumed) continue;
        overflow_logged[overflow_count++] = e.object_id;
        logger(
            "RAGDOLL03 overflow id=%08x generation=%u caster=%08x grants=7 presentation=stock reason=no_ordinary_grant",
            e.object_id, e.generation, out.player_id);
    }
}
inline void visible_dominion_result(const char* reason) {
    if (!logger || cast_proof.spell != 32) return;
    const auto& rt = kja_enemy::runtime;
    for (std::size_t i = 0; i < dominion_candidates.count; ++i) {
        const auto& c = dominion_candidates.entries[i];
        const int slot = rt.owner.find_owning(c.id);
        const bool same = slot >= 0 && slot < int(Slots) && rt.out.grants[slot].generation == c.generation;
        Applied effect{};
        // A final native sample does not authorize movement. Read only the actor generation still present in this
        // area's combat snapshot.
        const auto* live = kja_npc_core::snapshot_entity(rt.combat_context, c.id);
        const bool current = rt.combat_context.host_epoch == cast_proof.epoch &&
                             rt.combat_context.area_id == cast_proof.area &&
                             (same || (live && live->generation == c.generation));
        const bool ok = current && read_applied(kja_enemy_native::creature(c.id), effect);
        logger("FORCEVISIBLE139 grip_native cast=%u target=%08x gen=%u owner=%u status=%u"
               " caster=%08x row=%u effect=%016llx fresh=%d read=%d pre_slot=%d pre_owner=%u consumed=%d",
               cast_proof.id, c.id, c.generation, same ? rt.out.grants[slot].owner_epoch : 0, effect.status,
               effect.caster, effect.spell, (unsigned long long)effect.id,
               int(ok && effect.valid && !effect.ambiguous && c.fresh(effect.id)), int(ok), c.slot, c.owner,
               int(c.consumed));
    }
    logger("FORCEVISIBLE139 grip_end cast=%u spell=32 target=%08x candidates=%u grants=%u reason=%s", cast_proof.id,
           cast_proof.target, unsigned(dominion_candidates.count), cast_proof.landed, reason);
}

inline void tick() {
    if (GetCurrentThreadId() != thread) return;
    prepare();
    auto& rt = kja_enemy::runtime;
    out.qpc = kja_npc::now();
    const uint64_t now = GetTickCount64(); // Same clock as dispatch.
    dominion_fresh::ProofReason return_effect[Slots]{};
    if (cast_proof.spell == 32 && !dominion_lease_scope())
        for (size_t k = 0; k < dominion_candidates.count; ++k) dominion_candidates.entries[k].rebind.close();
    kjfd::U fd_ids[kjfd::Slots] = {};
    static_assert(unsigned(Slots) == unsigned(kjfd::Slots), "FORCEPOW02 slot layout");
    const auto* fd_tier = kja_grip_config::find(config, 32);
    const bool fd_live = rt.live() && rt.peer_fresh && !out.stop_reason && !failed && resolved;
    if (fd_live && jka_motion && jka_grip && fd_tier && fd_tier->v.mode != K2Hold && fd_tier->native_status == 7) {
        for (uint32_t i = 0; i < Slots; ++i) {
            const auto& g = rt.out.grants[i];
            if (seen[i].seeded && g.owner_epoch && g.hp > 0 && g.state == KJA_NPC_OWNED && !kja_companion::ally(g) &&
                rt.slot[i].active_echo)
                fd_ids[i] = g.object_id;
        }
    }
    kjfd::frame(out.host_epoch, out.area_id, out.player_id, fd_live, out.f_held != 0, fd_ids);
    for (uint32_t i = 0; i < Slots; ++i) {
        const auto& g = rt.out.grants[i];
        auto& s = seen[i];
        auto& a = out.grants[i];
        const bool same = s.id == g.object_id && s.epoch == g.owner_epoch && s.generation == g.generation;
        if (!same && a.authorized && a.spell == 32 && logger)
            logger(
                "GRIPCTRL121 revoke epoch=%u press=%u target=%08x gen=%u owner=%u rev=%u effect=%016llx reason=slot_release",
                out.host_epoch, s.hold_press, a.id, s.generation, a.owner_epoch, a.revision,
                (unsigned long long)a.effect_id);
        if (!same) {
            death_wait_since[i] = 0;
            position_logged[i] = death_logged[i] = 0;
            impact_seen[i] = 0;
            landing_seen[i] = landing_armed[i] = 0;
            s = {};
            s.id = g.object_id;
            s.epoch = g.owner_epoch;
            s.generation = g.generation;
            a = {};
            a.slot = i;
            a.id = g.object_id;
            a.owner_epoch = g.owner_epoch;
        }
        Applied effect;
        bool good = true;
        if (resolved && !failed && rt.live() && (g.state == KJA_NPC_OWNED || g.state == KJA_NPC_HOLD)) {
            good = read_applied(kja_enemy_native::creature(g.object_id), effect);
            if (!good) {
                const bool dominion_cast = cast_press && dominion_press == cast_press;
                if (dominion_cast) {
                    // A missing Dominion actor terminates only this key.
                    if (logger && a.authorized)
                        logger("GRASP241 read_fault target=%08x gen=%u owner=%u", g.object_id, g.generation,
                               g.owner_epoch);
                } else {
                    failed = true;
                    if (logger) logger("GRIP01 native effect read fault; movement disabled");
                }
            }
        }
        // Rise bookkeeping before s.mask is overwritten below.
        const bool rise = track_rise(s.seeded, s.mask, g.effects, now, s.rise_ms);
        // FORCEJKA: a landed replacement Choke can arrive while HELPLESS was already set. Open only for a new,
        // configured status-7 identity on this player's recent cast target. Attribution below still proves its caster.
        const bool landed_transition =
            jka_grip && s.seeded && effect.valid && !effect.ambiguous && effect.id && effect.id != s.last_effect &&
            effect.status == 7 &&
            ((effect.spell == 32 && effect.caster == out.player_id &&
              kja_grip_config::attributed_tier(config, 32, 7)) ||
             (cast.ms && cast.target == g.object_id && now >= cast.ms && now - cast.ms <= CastMs &&
              kja_grip_config::attributed_tier(config, cast.spell, effect.status)));
        const bool current_cast = grip_cast_current(now);
        auto* dominion = cast_proof.spell == 32 && cast_input_matches()
                             ? dominion_candidates.find(g.object_id, g.generation)
                             : nullptr;
        const bool activeGround = a.authorized && dominion_ground_grant(a);
        const bool grounded = dominion && current_cast && (g.effects & KJA_NPC_E_KNOCKDOWN);
        const bool groundProof = good && (activeGround ? dominion_ground_active(i, g, effect)
                                                       : grounded && dominion_lease_scope() &&
                                                             dominion_ground_sample(i, g, *dominion, effect, true));
        if (activeGround && !groundProof) effect = {};
        const bool replacing = dominion && dominion->rebind.retired;
        const bool rebound = replacing && good &&
                             dominion->rebind.acknowledged(g.owner_epoch, rt.slot[i].active_echo) &&
                             g.state == KJA_NPC_OWNED &&
                             kja_enemy_ownership::seat_live(g, rt.slot[i].status, g.object_id, g.generation, out.qpc,
                                                            kja_npc::frequency()) &&
                             dominion_lease_choke(*dominion, g.owner_epoch, now);
        const bool cast_member = (replacing ? rebound : current_cast) && fresh_cast_candidate(i, g, effect);
        const bool dominion_member = cast_member && dominion_status(cast_proof.spell, effect.status) &&
                                     (rebound || (dominion_marker && dominion_marker(out.player_id, g.object_id)));
        const bool newSingle = cast_member && gripctrl_single(cast_proof.spell, effect.status) &&
                               cast_proof.target == g.object_id && effect.id != s.consumed;
        if ((dominion_member || newSingle) && effect.caster == ObjectInvalid && effect.spell == ~0u &&
            s.attr_id != effect.id && effect.id != s.consumed) {
            uint32_t last_caster = ObjectInvalid, last_spell = ~0u;
            if (read_cast_at(kja_enemy_native::creature(g.object_id), last_caster, last_spell) &&
                last_caster == out.player_id && last_spell == cast_proof.spell) {
                s.attr_id = effect.id;
                s.attr_caster = last_caster;
                s.attr_spell = last_spell;
            }
        }
        const bool newDominion =
            jka_grip && dominion_member && effect.id != s.consumed &&
            ((effect.spell == 32 && effect.caster == out.player_id) || (s.attr_id == effect.id && s.attr_spell == 32));
        if (landed_transition || newDominion || newSingle) s.rise_ms = now;
        const bool open = window_open(s.rise_ms, now);
        const Applied returnSample = effect;
        // A cached attribution is substituted every tick so the EffectGone comparison stays stable; otherwise a
        // creator-less effect is attributed from the cast record plus the post-rise native cross-check.
        if (effect.valid && s.attr_id && s.attr_id == effect.id) {
            effect.caster = s.attr_caster;
            effect.spell = s.attr_spell;
        } else if (effect.valid && !gripctrl_spell(cast.spell) && !gripctrl_spell(effect.spell) && open &&
                   effect.id != s.consumed && g.state == KJA_NPC_OWNED && !failed) {
            uint32_t last_caster = ObjectInvalid, last_spell = ~0u;
            const bool native_ok = !rise && !landed_transition &&
                                   read_cast_at(kja_enemy_native::creature(g.object_id), last_caster, last_spell);
            const auto verdict = attribute(effect, g.object_id, out.player_id, cast, now, !rise, native_ok, last_caster,
                                           last_spell, kja_grip_config::accepts_status(config, effect.status));
            const auto* named = verdict == Attribution::ok ? kja_grip_config::find(config, last_spell) : nullptr;
            // The tier of the native last spell must name this status (a Choke spell cannot claim a status-15 effect).
            if (verdict == Attribution::ok && kja_grip_config::attributed_tier(config, last_spell, effect.status)) {
                s.attr_id = effect.id;
                s.attr_caster = last_caster;
                s.attr_spell = last_spell;
                cast.ms = 0; // one cast attributes one effect
                if (logger)
                    logger(
                        "GRIP01 attribute slot=%u id=%08x effect=%016llx status=%u source=spell_cast_at caster=%08x spell=%u",
                        i, g.object_id, (unsigned long long)effect.id, effect.status, last_caster, last_spell);
                effect.caster = last_caster;
                effect.spell = last_spell;
            } else if (verdict == Attribution::veto) {
                s.consumed = effect.id;
                skip(i, g, effect, good, nullptr, false, "caster", now);
            } else if (named) {
                s.consumed = effect.id;
                skip(i, g, effect, good, named, false, "status_mismatch", now);
            }
        }
        const auto* tier = effect.valid ? kja_grip_config::find(config, effect.spell) : nullptr;
        const bool hostile = rt.live() && !kja_companion::ally(g) && g.state == KJA_NPC_OWNED &&
                             (kja_enemy_native::is_enemy(g.object_id, out.player_id) ||
                              kja_enemy_native::is_enemy(out.player_id, g.object_id));
        const bool scopedDominion = newDominion && effect.spell == 32 && effect.caster == out.player_id;
        auto proof_grant = g;
        const bool scopedSingle = newSingle && effect.spell == cast_proof.spell && effect.caster == out.player_id;
        // A fresh, exact status-7 effect is authoritative even if the summarized HELPLESS bit is one native/peer
        // snapshot late.
        if (scopedDominion || scopedSingle) proof_grant.effects |= KJA_NPC_E_HELPLESS;
        unsigned active_dominion = 0;
        bool already_granted = false;
        if (effect.spell == 32)
            for (const auto& grant : out.grants) {
                if (!grant.authorized || grant.spell != 32) continue;
                ++active_dominion;
                already_granted |= grant.id == g.object_id;
            }
        const bool scoped = gripctrl_spell(effect.spell);
        const bool continuing = rebound && dominion->consumed && dominion->rebind.effect == effect.id;
        const bool exact = effect.spell == 32
                               ? (scopedDominion && dominion && !already_granted && (!grounded || groundProof) &&
                                  (continuing || (!dominion->consumed && cast_proof.landed < GripCtrlDominionLimit)) &&
                                  active_dominion < GripCtrlDominionLimit)
                               : scopedSingle && tier && tier->native_status == effect.status && cast_proof.landed == 0;
        const bool cast_match = !scoped || (jka_grip && exact && rt.peer_fresh && rt.slot[i].active_echo);
        if (dominion && good && logger) {
            const unsigned verdict = dominion->consumed         ? 6
                                     : grounded && !groundProof ? 8
                                     : !effect.valid            ? 1
                                     : !cast_member             ? 2
                                     : !dominion_member         ? 3
                                     : !scopedDominion          ? 4
                                     : !cast_match || !hostile  ? 5
                                                                : 7;
            if (dominion->trace != verdict) {
                dominion->trace = verdict;
                static constexpr const char* names[] = {"none",
                                                        "no_dominant_status",
                                                        "baseline_or_ambiguous",
                                                        "marker_or_status",
                                                        "caster_or_row",
                                                        "ownership_or_gate",
                                                        "previous_grant",
                                                        "ready",
                                                        "ground_unqualified"};
                logger("GRASP241 election cast=%u press=%u target=%08x gen=%u pre_slot=%d pre_owner=%u slot=%u owner=%u"
                       " status=%u caster=%08x row=%u effect=%016llx age_ms=%llu reason=%s",
                       cast_proof.id, cast_proof.press, g.object_id, g.generation, dominion->slot, dominion->owner, i,
                       g.owner_epoch, effect.status, effect.caster, effect.spell, (unsigned long long)effect.id,
                       (unsigned long long)(now - cast_proof.ms), names[verdict]);
            }
        }
        if (out.f_held && (!scoped || !a.authorized) && !out.stop_reason && !failed && (s.seeded || cast_member) &&
            cast_match && tier && tier->v.mode != K2Hold &&
            authorize(proof_grant, effect, out.player_id, hostile,
                      in_window(proof_grant.effects, effect.id, s.consumed, s.rise_ms, now))) {
            s.consumed = effect.id; // This native effect can never lift twice
            a.spell = effect.spell;
            a.caster = effect.caster;
            a.status = effect.status;
            a.effect_id = effect.id;
            a.revision = kja_npc::next_epoch(continuing ? dominion->rebind.revision : a.revision);
            a.effects_revision = g.effects_revision;
            a.values = tier->v;
            a.authorized = 1;
            a.release_reason = None;
            s.soft_logged = 0;
            s.return_edge = 0;
            s.return_trace = 0;
            s.return_next_log = 0;
            s.hold_started_ms = now;
            s.hold_press = out.f_held ? cast_press : 0;
            if (a.spell == 32 && dominion) {
                dominion->consumed = true;
                if (rebound) dominion->rebind.close();
            }
            if (jka_grip && (tier->native_status == a.status || (a.spell == 32 && a.status == 10))) {
                // Reuse the JA full-view grip and F-up release on each native status.
                if (a.spell != CrushRow) a.values.mode = HoldMove;
                a.values.reserved[0] = YawAim;
                if (a.spell == 32)
                    a.values.reserved[0] |= (continuing ? dominion->rebind.member : cast_proof.landed)
                                            << GripCtrlFormationShift;
                if (a.spell == 32 && a.status == 7 && grounded && groundProof && dominion) {
                    a.values.reserved[0] |= kja_dominion_ground::GroundLift;
                    if (logger)
                        logger(
                            "DOMINIONGROUND261 grant cast=%u host=%u press=%u target=%08x gen=%u owner=%u rev=%u choke=%016llx knock=%016llx",
                            cast_proof.id, out.host_epoch, cast_press, a.id, g.generation, a.owner_epoch, a.revision,
                            static_cast<unsigned long long>(a.effect_id),
                            static_cast<unsigned long long>(dominion->knockdown));
                }
                a.values.reserved[1] = GripCtrlView;
                a.values.auto_hold_ms = 0;
                if (logger)
                    logger("FORCEFIX09 grip target=%08x spell=%u tier=%u status=%u rev=%u control=view release=%s",
                           a.id, a.spell, a.values.tier, a.status, a.revision, scoped ? "measured_velocity" : "legacy");
            }
            if (rebound && a.spell == 32 && logger)
                logger(
                    "DOMINIONLEASE258 rebound host=%u press=%u id=%08x gen=%u old_owner=%u owner=%u rev=%u effect=%016llx continuing=%d",
                    out.host_epoch, cast_proof.press, a.id, g.generation, dominion->rebind.retired, a.owner_epoch,
                    a.revision, (unsigned long long)a.effect_id, int(continuing));
            if ((grip_cast_current(now) || continuing) && cast_proof.spell == a.spell &&
                (a.spell == 32 || cast_proof.target == a.id)) {
                if (!continuing) ++cast_proof.landed;
                if (logger && gripctrl_spell(a.spell))
                    logger(
                        "GRIPCTRL121 grant cast=%u epoch=%u press=%u spell=%u target=%08x gen=%u owner=%u rev=%u effect=%016llx member=%u",
                        cast_proof.id, out.host_epoch, cast_press, a.spell, a.id, g.generation, a.owner_epoch,
                        a.revision, (unsigned long long)a.effect_id, cast_proof.landed);
                if (logger)
                    logger(
                        "FORCEPLAY67 stage=grip_grant cast=%u spell=%u target=%08x gen=%u owner=%u rev=%u effect=%016llx status=%u provider=GRIP02_JA_view",
                        cast_proof.id, a.spell, a.id, g.generation, a.owner_epoch, a.revision,
                        (unsigned long long)a.effect_id, a.status);
            }
            if (logger)
                logger(
                    "GRIP01 authorize slot=%u id=%08x spell=%u caster=player status=%u rev=%u mode=%s flags=%u lift=%.1f",
                    i, g.object_id, a.spell, a.status, a.revision, mode_name(a.values.mode), flags(a.values),
                    double(a.values.lift_units));
        } else if (expire(s.rise_ms, s.consumed, effect.id, now) && g.state == KJA_NPC_OWNED)
            skip(i, g, effect, good, tier, hostile, nullptr, now);
        if (kja_mdrag13s1::rag01_enabled && kja_mdrag13s1::rag01_request_skin && rt.live() && rt.peer_fresh &&
            !out.stop_reason && a.authorized && a.effect_id && a.values.mode != K2Hold && a.caster == rt.player &&
            key(a, g, i) && !kja_companion::ally(g))
            kja_mdrag13s1::rag01_request_skin(rt.combat_context, g.object_id, g.generation);
        const auto& landed = peer.slots[i];
        const bool motionJka = jka_motion && (landed.reserved & MotionJka);
        auto& pose = rt.slot[i].pose;
        pose.held_dead = false;
        if (jka_motion && held_dead && landed.held_dead && landed.id == g.object_id &&
            landed.owner_epoch == g.owner_epoch && landed.revision == a.revision && peer.host_epoch == out.host_epoch &&
            kja_npc::fresh(peer.qpc, kja_npc::now(), kja_npc::frequency())) {
            pose.held_dead = true;
            pose.held_height =
                std::clamp(landed.hold_point[2] / KJA_DEFAULT_UNITS_PER_METRE - rt.slot[i].feet.z, 0.f, 3.f);
            // World XY pendulum is transformed into body-yaw local axes.
            const float c = std::cos(rt.slot[i].yaw), sn = std::sin(rt.slot[i].yaw);
            pose.held_swing[0] = std::clamp(c * landed.swing[0] + sn * landed.swing[1], -.3f, .3f);
            pose.held_swing[1] = std::clamp(-sn * landed.swing[0] + c * landed.swing[1], -.3f, .3f);
        }
        if (out.stop_reason)
            landing_armed[i] = 0;
        else if ((a.authorized || motionJka) && kja_npc::fresh(peer.qpc, kja_npc::now(), kja_npc::frequency()) &&
                 peer.host_epoch == out.host_epoch && landed.id == a.id && landed.owner_epoch == a.owner_epoch &&
                 landed.revision == a.revision && (landed.phase == Falling || landed.phase == Landed) &&
                 (motionJka ? (landed.reserved & MotionThrown) != 0 : landed.reason == FUp))
            landing_armed[i] = a.revision;
        const bool controlledContact =
            a.values.reserved[1] == GripCtrlView && gripctrl_spell(a.spell) && landed.reason == FUp && motionJka &&
            coherent_grip_sample && (a.authorized || a.release_reason == FUp) && landed.generation == g.generation &&
            (landed.reserved & PlacementProof) && landed.reserved2 && landed.reserved2 == rt.peer.producer_session &&
            landed.sample_frame == rt.slot[i].status.frame && landed.sample_qpc == rt.slot[i].status.qpc &&
            kja_npc::echoes(rt.slot[i].status, g);
        if ((a.values.reserved[1] != GripCtrlView || controlledContact) && choke_throw && throw_knockdown &&
            a.revision && landing_seen[i] != a.revision && landing_armed[i] == a.revision &&
            (motionJka || (a.values.mode == HoldMove && a.values.reserved[1] == 0x314a4647u)) &&
            a.caster == out.player_id && key(a, g, i) && rt.live() && rt.peer_fresh && rt.slot[i].active_echo &&
            !out.stop_reason && g.hp > 0 && !kja_companion::ally(g) && peer.host_epoch == out.host_epoch &&
            kja_npc::fresh(peer.qpc, kja_npc::now(), kja_npc::frequency()) && landed.id == a.id &&
            landed.owner_epoch == a.owner_epoch && landed.revision == a.revision &&
            (motionJka
                 ? ((landed.reserved & MotionThrown) && (landed.phase == Landed || (landed.reserved & MotionImpact)))
                 : (landed.phase == Landed && landed.reason == FUp))) {
            landing_seen[i] = a.revision; // consume before native script; one attempt per revision, no chained retries
            const bool ok = throw_knockdown(nullptr, g.object_id);
            if (logger)
                logger("CRUSH02 native landing id=%08x revision=%u state=KnockLease applied=%d", g.object_id,
                       a.revision, int(ok));
        }
        if (a.values.reserved[1] != GripCtrlView && motionJka && (impact_damage || a.spell == 32) && a.revision &&
            impact_seen[i] != a.revision && landed.impact_damage && (landed.reserved & MotionThrown) &&
            (landed.reserved & MotionImpact) && a.caster == out.player_id && key(a, g, i) && rt.live() &&
            rt.peer_fresh && !out.stop_reason && g.hp > 0 && !kja_companion::ally(g) && landed.id == a.id &&
            landed.owner_epoch == a.owner_epoch && landed.revision == a.revision && landed.generation == g.generation &&
            (landed.phase == Falling || landed.phase == Landed) && landed.sample_frame == rt.slot[i].status.frame &&
            landed.sample_qpc == rt.slot[i].status.qpc && kja_npc::echoes(rt.slot[i].status, g) &&
            peer.host_epoch == out.host_epoch && kja_npc::fresh(peer.qpc, kja_npc::now(), kja_npc::frequency())) {
            impact_seen[i] = a.revision; // consume before a native effect can trigger scripts
            const bool ok = impact_native(a.caster, a.id, out.area_id, a.spell);
            if (logger)
                logger("MDFORCE13S1 impact id=%08x revision=%u contact_only=1 applied=%d authority=K2_ReflexSave_K2_d6",
                       a.id, a.revision, int(ok));
        }
        if (a.authorized) {
            const bool controlled = a.values.reserved[1] == GripCtrlView && gripctrl_spell(a.spell);
            uint32_t why =
                gripctrl_spell(a.spell) && out.stop_reason ? out.stop_reason : host_stop(a.values, out.stop_reason);
            if (out.stop_reason && !why && s.soft_logged != out.stop_reason) {
                s.soft_logged = out.stop_reason;
                if (logger)
                    logger("GRIP02 retain slot=%u id=%08x rev=%u stop=%s (soft; effect still running)", i, g.object_id,
                           a.revision, reason_name(out.stop_reason));
            }
            if (!out.stop_reason) s.soft_logged = 0;
            const bool deadGrip =
                !controlled && motionJka && held_dead && a.spell != 32 && a.caster == out.player_id && key(a, g, i) &&
                peer.host_epoch == out.host_epoch && kja_npc::fresh(peer.qpc, kja_npc::now(), kja_npc::frequency()) &&
                landed.id == a.id && landed.owner_epoch == a.owner_epoch && landed.revision == a.revision &&
                ((out.f_held && (landed.phase == Holding || landed.phase == Suspended)) || landed.held_dead ||
                 (a.values.reserved[2] == HeldDeadFlag && landed.phase == Falling));
            if (g.hp <= 0 && deadGrip) {
                if (a.values.reserved[2] != HeldDeadFlag && logger)
                    logger("CRUSH03 held_dead id=%08x revision=%u death_bookkeeping=K2 moment=hp_zero", a.id,
                           a.revision);
                a.values.reserved[2] = HeldDeadFlag;
            }
            if (controlled && out.stop_reason)
                why = out.stop_reason;
            else if (g.hp <= 0 && !deadGrip)
                why = Death;
            else if ((activeGround && !groundProof) || kja_companion::ally(g) ||
                     (a.spell == 32 && !dominion_lease_active_allowed(g)))
                why = Invalid;
            else if (g.state != KJA_NPC_OWNED && g.state != KJA_NPC_HOLD)
                why = SlotRelease;
            else if (!deadGrip && (!good || failed || !effect.valid || effect.ambiguous || effect.id != a.effect_id ||
                                   effect.caster != a.caster || effect.spell != a.spell ||
                                   (!(g.effects & KJA_NPC_E_HELPLESS) && !dominion_status(a.spell, a.status) &&
                                    !gripctrl_single(a.spell, a.status))))
                why = EffectGone;
            else if (controlled && (!rt.peer_fresh || !rt.slot[i].active_echo))
                why = Stale;
            else if (controlled && (!out.f_held || s.hold_press != cast_press))
                why = FUp;
            if (why) {
                if (logger)
                    logger(
                        "GRIP01 effect_end slot=%u id=%08x owner=%u rev=%u effect=%016llx status=%u spell=%u"
                        " reason=%s read=%d valid=%d ambiguous=%d seen_effect=%016llx seen_status=%u mask=%u echo_phase=%s",
                        i, g.object_id, g.owner_epoch, a.revision, (unsigned long long)a.effect_id, a.status, a.spell,
                        reason_name(why), int(good && !failed), int(effect.valid), int(effect.ambiguous),
                        (unsigned long long)effect.id, effect.status, g.effects,
                        peer.slots[i].id == a.id && peer.slots[i].revision == a.revision
                            ? phase_name(peer.slots[i].phase)
                            : "none");
                if (logger && gripctrl_spell(a.spell))
                    logger(
                        "GRIPCTRL121 revoke epoch=%u press=%u target=%08x gen=%u owner=%u rev=%u effect=%016llx reason=%s",
                        out.host_epoch, s.hold_press, a.id, g.generation, a.owner_epoch, a.revision,
                        (unsigned long long)a.effect_id, reason_name(why));
                a.authorized = 0;
                a.release_reason = why;
            }
        }
        if (gripctrl_spell(a.spell) && a.values.reserved[1] == GripCtrlView) {
            using R = dominion_fresh::ProofReason;
            a.values.reserved[0] &= ~dominion_fresh::PendingOriginal;
            a.values.reserved[2] = 0;
            return_effect[i] = !good || failed                          ? R::native_read
                               : returnSample.ambiguous                 ? R::native_ambiguous
                               : !returnSample.valid                    ? R::native_missing
                               : !key(a, g, i)                          ? R::actor_identity
                               : a.caster != out.player_id              ? R::caster
                               : returnSample.id != a.effect_id         ? R::native_identity
                               : returnSample.status != a.status        ? R::native_status
                               : !gripctrl_same_effect(i, returnSample) ? R::native_identity
                               : !a.authorized                          ? R::revoked
                                                                        : R::original;
        }
        s.mask = g.effects;
        s.rev = g.effects_revision;
        s.seeded = true;
        s.last_effect = effect.valid ? effect.id : 0;
    }
    if (fd_live) log_overflow(rt.combat_context, now);
    if (!cast_proof.summarized && cast_proof.ms && now >= cast_proof.ms && now - cast_proof.ms >= CastMs) {
        if (logger && cast_proof.player == out.player_id && cast_proof.epoch == out.host_epoch) {
            logger("FORCEPLAY67 stage=grip_summary cast=%u spell=%u aim=%08x grants=%u reason=%s", cast_proof.id,
                   cast_proof.spell, cast_proof.target, cast_proof.landed,
                   cast_proof.landed ? "none"
                   : out.f_held      ? "no_authorized_member"
                                     : "input_released");
            if (cast_proof.spell == 32)
                visible_dominion_result("impact_window_end");
            else
                for (unsigned i = 0; i < Slots; ++i) {
                    const auto& c = candidates[i];
                    if (!c.owner) continue;
                    const auto& g = rt.out.grants[i];
                    if (c.id != g.object_id || c.owner != g.owner_epoch || c.generation != g.generation) {
                        logger("FORCEPLAY67 stage=grip_native cast=%u target=%08x gen=%u reason=owner_changed",
                               cast_proof.id, c.id, c.generation);
                        continue;
                    }
                    Applied e{};
                    const bool ok = read_applied(kja_enemy_native::creature(c.id), e);
                    if (e.id && e.id == out.grants[i].effect_id && e.id != c.before) continue;
                    logger(
                        "FORCEPLAY67 stage=grip_native cast=%u target=%08x gen=%u status=%u creator=%08x row=%u effect=%016llx reason=%s",
                        cast_proof.id, c.id, c.generation, e.status, e.caster, e.spell, (unsigned long long)e.id,
                        !c.read || !ok     ? "read_fault"
                        : e.ambiguous      ? "ambiguous_status"
                        : !e.id            ? "no_applied_status"
                        : e.id == c.before ? "same_precast_effect"
                        : !out.f_held      ? "input_released"
                                           : "effect_not_authorized");
                }
        }
        if (cast_proof.spell == 32)
            cast_proof.summarized = true;
        else
            cast_proof = {};
    }
    dominion_fresh::Witness inputProof;
    bool sampledInput = false;
    for (uint32_t i = 0; i < Slots; ++i) {
        auto& grant = out.grants[i];
        auto& slot = seen[i];
        if (!gripctrl_spell(grant.spell) || !grant.revision || grant.values.reserved[1] != GripCtrlView) continue;
        const bool live = grant.authorized && !out.stop_reason && out.f_held;
        if (live && !sampledInput) {
            if (return_publish) inputProof = return_publish();
            sampledInput = true;
        }
        using R = dominion_fresh::ProofReason;
        const auto result =
            live
                ? dominion_fresh::publish(slot.return_edge, inputProof, return_effect[i], slot.hold_press == cast_press)
                : dominion_fresh::Publication{0, false,
                                              return_effect[i] == R::original ? R::revoked : return_effect[i]};
        grant.values.reserved[2] = result.word;
        if (result.pending) grant.values.reserved[0] |= dominion_fresh::PendingOriginal;
        const unsigned trace = 1 + unsigned(result.why) * 4 + unsigned(result.pending) + 2 * unsigned(live);
        if (logger && (slot.return_trace != trace || (live && !result.word && now >= slot.return_next_log))) {
            slot.return_trace = trace;
            slot.return_next_log = now + 200;
            const dominion_fresh::QueueSample empty{};
            const auto& keys = live && return_queue ? *return_queue : empty;
            logger("DOMINIONFRESH262 host slot=%u host=%u target=%08x gen=%u owner=%u rev=%u effect=%016llx "
                   "press=%u input_edge=%08x word=%08x pending=%d reason=%s native=%s stop=%s held=%u "
                   "qs_before=%d qs_after=%d vk=%x msg=%x native_down=%d physical_down=%d grip_qpc=%llu",
                   i, out.host_epoch, grant.id, slot.generation, grant.owner_epoch, grant.revision,
                   (unsigned long long)grant.effect_id, slot.hold_press, inputProof.edge, result.word,
                   int(result.pending), dominion_fresh::name(result.why), dominion_fresh::name(return_effect[i]),
                   reason_name(out.stop_reason ? out.stop_reason : grant.release_reason), out.f_held,
                   int(keys.qsBefore), int(keys.qsAfter), unsigned(keys.key), keys.keyMessage, int(keys.nativeDown),
                   int(keys.physicalDown), (unsigned long long)out.qpc);
        }
    }
    if (mapping.open(true)) kja_npc::write(mapping.data->k2, out);
}
inline void visible_grip_result(const char* reason) {
    if (!logger || !cast_proof.id) return;
    if (cast_proof.spell == 32) {
        visible_dominion_result(reason);
        return;
    }
    unsigned candidates_count = 0;
    for (const auto& c : candidates) {
        if (!c.owner) continue;
        ++candidates_count;
        Applied effect{};
        const bool ok = read_applied(kja_enemy_native::creature(c.id), effect);
        logger(
            "FORCEVISIBLE139 grip_native cast=%u target=%08x gen=%u owner=%u status=%u caster=%08x row=%u effect=%016llx fresh=%d",
            cast_proof.id, c.id, c.generation, c.owner, effect.status, effect.caster, effect.spell,
            (unsigned long long)effect.id,
            int(c.read && ok && effect.valid && !effect.ambiguous && effect.id && effect.id != c.before));
    }
    logger("FORCEVISIBLE139 grip_end cast=%u spell=%u target=%08x candidates=%u grants=%u reason=%s", cast_proof.id,
           cast_proof.spell, cast_proof.target, candidates_count, cast_proof.landed, reason);
}
// Diagnostics for accepted F dispatches, without changing the selector or its native dispatch files.
inline void dispatch(uint32_t spell, uint32_t target, uint32_t id, uint32_t player, uint32_t area) {
    if (!id || (gripctrl_spell(spell) && !jka_grip)) return;
    const uint64_t now = GetTickCount64();
    const bool scoped = gripctrl_spell(spell);
    const uint32_t expected_press = out.f_held ? cast_press : kja_npc::next_epoch(cast_press);
    if (scoped && (gripctrl_wait_up || dominion_press == expected_press)) {
        if (logger)
            logger("FORCEVISIBLE139 grip_refused cast=%u spell=%u target=%08x reason=%s", id, spell, target,
                   gripctrl_wait_up ? "boundary_requires_f_up" : "dominion_active");
        return;
    }
    prepare();
    const auto* t = kja_grip_config::find(config, spell);
    if (!t || t->v.mode == K2Hold) {
        if (logger && scoped)
            logger("FORCEPLAY67 stage=grip_dispatch cast=%u spell=%u target=%08x reason=%s", id, spell, target,
                   t ? "native_only_tier" : "tier_missing");
        return;
    }
    if (!scoped && gripctrl_spell(cast_proof.spell) && grip_cast_current(now)) return;
    cast = Cast{spell, target, now};
    cast_proof = {spell, target, player, out.host_epoch, area, id, cast.ms, 0, expected_press};
    if (spell == 32) dominion_press = expected_press;
    if (logger && scoped)
        logger("GRIPCTRL121 dispatch cast=%u epoch=%u press=%u spell=%u target=%08x tier=%u status=%u", id,
               out.host_epoch, expected_press, spell, target, t->v.tier, t->native_status);
    auto& rt = kja_enemy::runtime;
    if (spell == 32) {
        dominion_candidates = {};
        const auto snapshot = [&](uint32_t actor, uint32_t generation, int slot, uint32_t owner) {
            if (!actor || actor == ObjectInvalid || actor == player || !generation ||
                dominion_candidates.find(actor, generation))
                return;
            Applied before{};
            const auto native = kja_enemy_native::creature(actor);
            GroundEffects ground{};
            const bool ok = read_applied(native, before, true, &ground);
            auto* captured =
                dominion_candidates.remember({actor, generation, owner, slot, before.id, ok && !before.ambiguous});
            if (captured) {
                captured->actor = native;
                if (ok && !ground.knock.ambiguous) captured->knockdown = ground.knock.uid;
            }
            if (logger && captured)
                logger("GRASP241 snapshot cast=%u press=%u target=%08x gen=%u slot=%d owner=%u"
                       " before=%016llx read=%d dominant=%u knock=%016llx knock_ambiguous=%d",
                       id, expected_press, actor, generation, slot, owner, (unsigned long long)before.id,
                       int(ok && !before.ambiguous), unsigned(ground.dominant),
                       static_cast<unsigned long long>(ground.knock.uid), int(ground.knock.ambiguous));
        };
        for (unsigned i = 0; i < Slots; ++i) {
            const auto& grant = rt.out.grants[i];
            if ((grant.state == KJA_NPC_OWNED || grant.state == KJA_NPC_GRANTING || grant.state == KJA_NPC_HOLD) &&
                grant.hp > 0 && !kja_companion::ally(grant))
                snapshot(grant.object_id, grant.generation, int(i), grant.owner_epoch);
        }
        const auto& cb = rt.combat_context;
        if (cb.player_id == player && cb.area_id == area && cb.host_epoch == out.host_epoch &&
            kja_cb::fresh(cb.qpc, kja_npc::now(), kja_npc::frequency())) {
            for (unsigned i = 0; i < cb.entity_count && i < KJA_CB_ENTITIES; ++i) {
                const auto& actor = cb.entities[i];
                if (kja_cb::valid(actor) && !(actor.flags & kja_companion::Party))
                    snapshot(actor.object_id, actor.generation, -1, 0);
            }
        }
    } else
        for (unsigned i = 0; i < Slots; ++i) {
            const auto& g = rt.out.grants[i];
            auto& c = candidates[i];
            c = {};
            if (g.object_id != target || g.state != KJA_NPC_OWNED || !g.owner_epoch || !g.generation || g.hp <= 0 ||
                kja_companion::ally(g) || !rt.slot[i].active_echo)
                continue;
            Applied before{};
            const bool ok = read_applied(kja_enemy_native::creature(g.object_id), before);
            c = {g.object_id, g.owner_epoch, g.generation, before.id, ok && !before.ambiguous};
        }
    if (logger)
        logger("FORCEPLAY67 stage=grip_dispatch cast=%u spell=%u aim=%08x player=%08x epoch=%u", id, spell, target,
               player, out.host_epoch);
    overflow_count = 0;
    overflow_polled = 0;
    if (logger)
        logger(
            "FORCEJKA grip cast id=%08x spell=%u player=%08x native_dc=%d native_fort_base=%d native_fort_generic=%d save_rule=impact_script native_status=%u",
            target, spell, out.player_id, native_dc(out.player_id, spell), native_fort(target, 0),
            native_fort(target, 1), t->native_status);
    const int slot = kja_enemy::runtime.owner.find_owning(target);
    if (!logger) return;
    if (slot < 0 && spell == 32)
        logger("GRASP241 aim cast=%u target=%08x reason=awaiting_peer_lease", id, target);
    else if (slot < 0)
        logger("GRIP01 refused id=%08x spell=%u reason=not_owned; K2-only", target, spell);
    else
        logger("GRIP01 dispatch id=%08x spell=%u slot=%d owned=1 native_status=%u", target, spell, slot,
               t->native_status);
}
}

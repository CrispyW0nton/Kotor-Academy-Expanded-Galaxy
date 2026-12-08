#include "force_ticket139.h"
#include "slamheld242_policy_v001.h"
#include "castvis141_policy_v001.h"
// Included by the exact-EXE-gated FORCEPWR13J host owner, inside kja_forcepwr13.
namespace offence01 {
struct Rule {
    const char* label;
    unsigned visual, kind;
};
constexpr Rule rules[] = {
    {"kjfp_pull1", 1300, kjfp::pull},          {"kjfp_pull2", 1300, kjfp::pull},
    {"kjfp_repulse1", 1301, kjfp::repulse},    {"kjfp_repulse2", 1301, kjfp::repulse},
    {"kjfp_judge1", 1302, kjfp::judge},        {"kjfp_judge2", 1302, kjfp::judge},
    {"kjfp_ej1", 1302, kjfp::judge},           {"kjfp_ej2", 1302, kjfp::judge},
    {"kjfp_ej3", 1302, kjfp::judge},           {"kjfp_flame1", 1304, kjfp::flame},
    {"kjfp_flame2", 1304, kjfp::flame},        {"kjfp_slam1", 1303, kjfp::slam},
    {"kjfp_slam2", 1303, kjfp::slam},          {"kjfp_hurl1", 1305, kjfp::hurl},
    {"kjfp_hurl2", 1305, kjfp::hurl},          {"force_power_kill", 1309, ff01::Grasp},
    {"kjfd_destroy", 1311, ff01::Destruction},
};
constexpr auto rule_count = sizeof(rules) / sizeof(*rules);
inline std::array<unsigned, rule_count> rows{};
inline bool resolved = false;

inline unsigned match(unsigned spell, unsigned visual) {
    if (!resolved) return 0;
    for (unsigned i = 0; i < rows.size(); ++i)
        if (spell == rows[i] && spell != ~0u && visual == rules[i].visual) return rules[i].kind;
    return 0;
}

inline bool pull(unsigned spell) {
    return spell != ~0u && match(spell, 1300) == kjfp::pull;
}

inline bool repulse(unsigned spell) {
    return spell != ~0u && match(spell, 1301) == kjfp::repulse;
}

inline void resolve() {
    if (resolved || !kja_force_tiers_native::prepare()) return;
    rows.fill(~0u);
    std::array<bool, rule_count> used{};
    for (const auto& spell : kja_force_tiers_native::runtime.rows) {
        const auto label = kja_force_tiers::lower(spell.label);
        for (unsigned i = 0; i < rows.size(); ++i) {
            if (label == rules[i].label) {
                rows[i] = used[i] ? ~0u : spell.id;
                used[i] = true;
            }
        }
    }
    for (unsigned i = 0; i < rows.size(); ++i) {
        if (rules[i].kind != kjfp::judge || rows[i] == ~0u || !kja_force_tiers_native::uses_native_judgment(rows[i]))
            continue;
        kja_force_tiers_native::note((rows[i] == 330 ? "POWERWHEEL146 provider=m_imp_fpaligned spell="
                                                     : "POWERWHEEL146 provider=kj_judge146 spell=") +
                                     std::to_string(rows[i]) + " route=native_effect_beam");
        rows[i] = ~0u;
    }
    resolved = true;
}

// Private to this consumer. Never put this kind on the peer event wire.
constexpr unsigned DominionOutcome = 0x443332u;
struct Marker {
    uint64_t effect;
    unsigned kind, value;
};

inline unsigned markers(uintptr_t actor, unsigned caster, unsigned spell, Marker (&out)[16]) {
    unsigned found = 0;
    __try {
        if (!actor) return 0;
        const int count = *reinterpret_cast<const int*>(actor + 0x14c);
        const auto list = *reinterpret_cast<const uintptr_t* const*>(actor + 0x148);
        if (count < 0 || count > 4096 || (count && !list)) return 0;
        for (int i = 0; i < count && found < 16; ++i) {
            const auto e = list[i];
            if (!e || *reinterpret_cast<const uint16_t*>(e + 8) != 30 ||
                *reinterpret_cast<const unsigned*>(e + 0x18) != caster)
                continue;
            const unsigned row = *reinterpret_cast<const unsigned*>(e + 0x1c);
            if (row != spell && row != ~0u) continue;
            const int n = *reinterpret_cast<const int*>(e + 0x30);
            const auto args = *reinterpret_cast<const unsigned* const*>(e + 0x34);
            if (n < 3 || n > 4096 || !args) continue;
            if (args[0] != 2399) continue;
            const unsigned channel = 1300 + args[2] / 8192;
            const unsigned kind = spell == 32 && channel == 1361 ? DominionOutcome : match(spell, channel);
            const auto payload = args[2] % 8192;
            if (kind == DominionOutcome ? payload / 512 < 1 || payload / 512 > 6
                : kind == kjfp::slam    ? !slamheld242::marker_value(payload)
                                        : !ff01::payload_valid(kind, payload))
                continue;
            const auto effect = *reinterpret_cast<const uint64_t*>(e);
            if (effect) out[found++] = {effect, kind, payload};
        }
        return found;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

inline bool dominion_marker(uint32_t caster, uint32_t target) {
    resolve();
    Marker list[16]{};
    const unsigned n = markers(kja_enemy_native::creature(target), caster, 32, list);
    for (unsigned i = 0; i < n; ++i)
        if (list[i].kind == ff01::Grasp) return true;
    return false;
}

struct Pending {
    uint32_t target = 0, generation = 0;
    unsigned spell = 0, kind = 0, payload = 0, cast = 0;
    uint64_t time = 0;
};
inline Pending pending;
inline Pending settling;
inline int hp_before = 0;
inline uint32_t epoch = 0, area = 0, player = 0;
inline unsigned cursor = 0, current_cast = 0, seen_next = 0, sent = 0;
inline bool channel_busy = false;
inline uint32_t current_row = ~0u;
inline uint64_t cast_at = 0;
inline uint64_t seen[256]{};

inline bool seen_effect(uint64_t effect) {
    for (uint64_t id : seen)
        if (id == effect) return true;
    return false;
}

inline bool post_request(const kjfp::State& wire, uint32_t id, uint32_t generation, const Marker& marker,
                         forcevisible139::Permit* native_visual = nullptr) {
    auto& c = kjfp::channel();
    if (!c.lock()) return false;
    auto& state = *c.p;
    const bool current = kjfp::fresh(state) && state.pid == wire.pid && state.area == wire.area &&
                         state.player == wire.player && state.cast == wire.cast && state.castrow == wire.castrow;
    if (current) {
        if (native_visual) {
            // Reserve the ordinary event serial without asking either peer presentation route to render Judgment.
            kjfp::post(state, wire.player, id, kjfp::none, 0, 0);
            const auto& event = state.events[(state.tail - 1) % 64];
            *native_visual = {state.pid,  event.area, event.actor, event.cast,   event.serial,  id,
                              generation, epoch,      marker.kind, marker.value, GetTickCount()};
        } else {
            kjfp::post(state, wire.player, id, marker.kind, marker.value, ff01::Request);
            forcevisible139::issue_locked(state, generation, epoch);
        }
    }
    c.unlock();
    return current;
}

inline bool live_actor(uintptr_t server, uint32_t id, bool allow_dead = false) {
    __try {
        const auto actor = kja_enemy_native::creature(id);
        if (!actor || kja_companion_native::member(id) || (!allow_dead && kja_cb_native::hp(actor) <= 0) ||
            !kja_cb_native::is_enemy(server, id, player))
            return false;
        // Existing exact-EXE RAGDOLL01 plot and minimum-HP readback contract.
        const auto obj = kja_vfx_native::vf<uintptr_t(__thiscall*)(uintptr_t)>(actor, 0x10)(actor);
        return obj && !*reinterpret_cast<const uint32_t*>(obj + 0xfc) &&
               !*reinterpret_cast<const uint32_t*>(obj + 0x22c);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

#include "castvis141_host_v001.inl"
#include "slamheld242_host_v001.inl"

inline void read_actor(const kjfp::State& wire, uint32_t id, uint32_t generation, uint64_t now) {
    Marker list[16]{};
    const unsigned n = markers(kja_enemy_native::creature(id), player, wire.castrow, list);
    for (unsigned i = 0; i < n; ++i) {
        const auto m = list[i];
        if (m.kind == DominionOutcome) {
            if (id == player || seen_effect(m.effect)) continue;
            seen[seen_next++ % 256] = m.effect;
            const unsigned result = m.value / 512;
            kja_grip::Applied native{};
            const bool read = kja_grip_native::read_applied(kja_enemy_native::creature(id), native, true);
            const bool submitted = result == 3 || result == 4;
            const bool tagged = native.caster == player && native.spell == 32;
            uint32_t last_caster = 0, last_spell = ~0u;
            const bool untagged =
                native.caster == kja_grip_native::ObjectInvalid && native.spell == ~0u &&
                kja_grip_native::read_cast_at(kja_enemy_native::creature(id), last_caster, last_spell) &&
                last_caster == player && last_spell == 32;
            const bool attributable =
                submitted && read && native.valid && !native.ambiguous && native.id && (tagged || untagged);
            static constexpr const char* outcomes[] = {
                "", "resisted", "saved", "submitted", "link_immune", "pre_roll_excluded", "save_immune"};
            if (logger)
                logger("DOMINION256 impact epoch=%u force_cast=%u caster=%08x target=%08x gen=%u "
                       "dc=%u result=%s resist=%d fort_save=%d link_immune=%d marker=%016llx effect=%016llx "
                       "native_read=%d status=%u ambiguous=%d",
                       epoch, unsigned(wire.cast), player, id, generation, m.value % 512, outcomes[result],
                       result == 5 ? -1 : int(result == 1),
                       result == 1 || result == 5 ? -1
                       : result == 6              ? 2
                                                  : int(result == 2),
                       submitted ? int(result == 4) : -1, static_cast<unsigned long long>(m.effect),
                       static_cast<unsigned long long>(attributable ? native.id : 0), int(read), native.status,
                       int(native.ambiguous));
            continue;
        }
        const bool ring = m.kind == kjfp::repulse;
        const bool destruction = m.kind == ff01::Destruction;
        if (destruction) {
            if (ff01::value(m.value) != 35 && id != player) continue;
        } else if (ring != (id == player))
            continue;
        if (m.kind == kjfp::slam || m.kind == ff01::Grasp || m.kind == kjfp::judge || seen_effect(m.effect)) continue;
        const bool ticketed = !destruction && ff01::ticket(m.value);
        if (ticketed && pending.time) continue;
        if ((m.kind == kjfp::pull || (ticketed && m.kind == kjfp::hurl)) &&
            !forcevisible139::target_matches(wire, epoch, id, generation)) {
            seen[seen_next++ % 256] = m.effect;
            if (logger)
                logger("FORCEVISIBLE139 ticket_refused cast=%u target=%08x gen=%u kind=%u reason=cast_target_mismatch",
                       unsigned(wire.cast), id, generation, m.kind);
            continue;
        }
        if (!post_request(wire, id, generation, m)) {
            if (!channel_busy && logger)
                logger("FORCEPLAY67 stage=host_request cast=%u target=%08x reason=channel_busy_or_cast_changed",
                       unsigned(wire.cast), id);
            channel_busy = true;
            return;
        }
        seen[seen_next++ % 256] = m.effect;
        ++sent;
        channel_busy = false;
        if (m.kind == kjfp::flame && forcevisible139::retail_flame)
            forcevisible139::retail_flame(player, id, area, wire.cast, generation);
        if (ticketed) pending = {id, generation, wire.castrow, m.kind, m.value, wire.cast, now};
        if (m.kind == kjfp::pull && logger)
            logger("CASTCONTROL241 pull request cast=%u row=%u target=%08x gen=%u marker=%llu", unsigned(wire.cast),
                   unsigned(wire.castrow), id, generation, m.effect);
        if (logger)
            logger("FORCEFIX01 phase=native_authorized cast=%u target=%08x gen=%u spell=%u kind=%u payload=%u",
                   unsigned(wire.cast), id, generation, wire.castrow, m.kind, m.value);
    }
}

inline void ack(const kjfp::State& wire, const kja_cb_k2& cb, uintptr_t server) {
    if (wire.tail - cursor > 64) {
        cursor = wire.tail;
        pending = {};
        held_slam::interrupt("event_ring_gap");
        return;
    }
    while (cursor != wire.tail) {
        const auto& event = wire.events[cursor % 64];
        ++cursor;
        if (event.serial != cursor) continue;
        if (held_slam::receive(event)) continue;
        if (!pending.time || event.phase != ff01::Contact || event.area != area || event.actor != player ||
            event.target != pending.target || event.kind != pending.kind || event.tier != pending.payload ||
            event.cast != pending.cast)
            continue;
        const auto accepted = pending;
        pending = {};
        const kja_cb_entity* found = nullptr;
        for (unsigned i = 0; i < cb.entity_count && i < KJA_CB_ENTITIES; ++i) {
            const auto& actor = cb.entities[i];
            if (actor.object_id == accepted.target && actor.generation == accepted.generation) found = &actor;
        }
        if (!found || !live_actor(server, accepted.target)) {
            if (logger)
                logger("FORCEPLAY67 stage=host_contact cast=%u target=%08x gen=%u reason=target_stale_or_ineligible",
                       accepted.cast, accepted.target, accepted.generation);
            continue;
        }
        namespace tn = kja_testkit_native;
        namespace sg = kja_sabergui_native;
        tn::Vm vm{};
        const int token = int(ff01::ticket(event.tier));
        const bool ok =
            tn::open(vm) == tn::Open::ok && sg::globals_handlers(vm) && kja_force_ticket139::acknowledge(vm, token);
        if (ok) {
            settling = accepted;
            settling.time = GetTickCount64();
            hp_before = kja_cb_native::hp(kja_enemy_native::creature(accepted.target));
        }
        if (logger)
            logger("FORCEFIX01 phase=host_contact cast=%u target=%08x gen=%u kind=%u ticket=%d committed=%d reason=%s",
                   accepted.cast, unsigned(event.target), accepted.generation, unsigned(event.kind), token, int(ok),
                   ok ? "none" : "native_ticket_missing_changed_or_ack_write_failed");
    }
}

inline void observe_hp(const kja_cb_k2& cb, uint64_t now) {
    if (!settling.time) return;
    if (now - settling.time > 400) {
        settling = {};
        return;
    }
    for (unsigned i = 0; i < cb.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& actor = cb.entities[i];
        if (actor.object_id != settling.target || actor.generation != settling.generation) continue;
        kja_enemy_native::Facts facts{};
        if (!kja_enemy_native::facts(settling.target, facts, false) || !facts.valid || facts.area != area ||
            facts.last_damager != player || facts.hp >= hp_before)
            return;
        const unsigned amount = settling.kind == kjfp::hurl ? ff01::value(settling.payload)
                                : settling.spell == 311     ? 18u
                                                            : 12u;
        const int delta = hp_before - facts.hp;
        if (logger && unsigned(delta) <= amount)
            logger("FORCEFIX01 phase=host_hp cast=%u target=%08x gen=%u kind=%u ticket=%u damage=%d", settling.cast,
                   settling.target, settling.generation, settling.kind, ff01::ticket(settling.payload), delta);
        settling = {};
        return;
    }
}

inline uint64_t last_ward_publish = 0;

inline void pull_unresolved(const char* reason) {
    if (logger && cast_at && !sent && pull(current_row))
        logger("CASTCONTROL241 pull skip cast=%u row=%u target=%08x reason=%s", current_cast, current_row,
               forcevisible139::dispatch_target.cast == current_cast ? forcevisible139::dispatch_target.target : 0u,
               reason);
}

inline void frame(const kja_cb_k2& cb, bool live) {
    // Both campaign bridges run the qualified K2 VM. Native swkotor.exe has a separate layout.
    if (GetModuleHandleW(L"swkotor.exe")) return;
    kjfp::State wire{};
    if (!live || !cb.host_epoch) {
        held_slam::interrupt("host_presentation_lost");
        pull_unresolved("context_lost");
        judgment_cast.count = 0;
        pending = {};
        settling = {};
        cast_at = 0;
        return;
    }
    // A busy seqlock read is transient. Keep the cast and ACK cursor on the current owner.
    if (!kjfp::snapshot(wire)) return;
    if (wire.pid != GetCurrentProcessId() || wire.player != cb.player_id || wire.area != cb.area_id) {
        held_slam::reset("wire_identity_changed");
        judgment_cast.count = 0;
        pending = {};
        settling = {};
        cast_at = 0;
        return;
    }
    if (epoch != cb.host_epoch || area != cb.area_id || player != cb.player_id) {
        epoch = cb.host_epoch;
        area = cb.area_id;
        player = cb.player_id;
        pending = {};
        settling = {};
        cursor = wire.tail;
        cast_at = 0;
        current_cast = 0;
        for (auto& item : seen) item = 0;
    }
    const uint64_t now = GetTickCount64();
    if (current_cast != wire.cast) {
        pull_unresolved("cast_replaced_before_marker");
        current_cast = wire.cast;
        current_row = wire.castrow;
        cast_at = wire.cast ? now : 0;
        sent = 0;
        channel_busy = false;
        if (pending.time && logger)
            logger("FORCEPLAY67 stage=host_contact cast=%u target=%08x reason=cast_replaced", pending.cast,
                   pending.target);
        pending = {};
    }
    constexpr unsigned contactDeadline = 1750u;
    if (pending.time && now - pending.time > contactDeadline) {
        if (logger)
            logger("FORCEPLAY67 stage=host_contact cast=%u target=%08x reason=contact_timeout", pending.cast,
                   pending.target);
        pending = {};
    }
    const auto server = kja_cb_native::server();
    if (!server) return;
    const int ward_rank = kja_cb_native::forcefix02_ward.rank(kja_forcefix02::Mode::jka, player, area, 2);
    if (ward_rank && (!last_ward_publish || now - last_ward_publish >= 120)) {
        kjfp::effect(player, player, 0, kjfp::tuta, unsigned(ward_rank), 27u);
        last_ward_publish = now;
    } else if (!ward_rank && last_ward_publish) {
        kjfp::effect(player, player, 0, kjfp::tuta, 0, 27u);
        last_ward_publish = 0;
    }
    observe_hp(cb, now);
    ack(wire, cb, server);
    held_slam::frame(wire, cb, server, now);
    if (!cast_at) return;
    if (now - cast_at > 2600) {
        pull_unresolved("no_admissible_native_marker");
        if (logger && !sent &&
            (repulse(wire.castrow) || match(wire.castrow, 1302) || match(wire.castrow, 1303) ||
             match(wire.castrow, 1305)))
            logger("FORCEPLAY67 stage=host_marker cast=%u spell=%u caster=%08x reason=no_admissible_native_marker",
                   unsigned(wire.cast), unsigned(wire.castrow), player);
        cast_at = 0;
        return;
    }
    resolve();
    if (match(wire.castrow, 1302) == kjfp::judge) {
        observe_judgment(wire, cb);
        return;
    }
    read_actor(wire, player, cb.host_epoch, now);
    for (unsigned i = 0; i < cb.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& a = cb.entities[i];
        if (a.object_id != player && a.object_id != KJA_ITEM_NONE && a.generation && kja_cb::valid(a) &&
            live_actor(server, a.object_id))
            read_actor(wire, a.object_id, a.generation, now);
    }
}
}

#pragma once
// 2.0-only. Saber contacts on big creatures, K2 side.
//  Included by the compiled native root right after mesh_collision_native_MESHCOLL01_v001.h.
//  - [kja] crsaber13n_blade_radius_mm (default 20, 0..40) sets kja_crsaber::radius_m, which MESHCOLL01's
// confirm uses for the swept blade quad (kja_blade_contact_CRSABER13N_v001.h).
//  - Wraps combat_stream.mesh_confirm and mesh_frame (pointers chained by configure(); no hook, roll, damage
//    or verdict change) to classify every player saber proposal on a stream-selected big creature by geometry
//    (MESHCOLL01 counters) and by the K2 verdict (read-only scan of the verdict ring), and prints one
#include "kja_blade_contact_CRSABER13N_v001.h"
namespace kja_crsaber13n {
namespace A = kja_mesh_native;
inline bool enabled = true, split_log = true;
inline unsigned radius_mm = 20;
inline void (*log)(const char*, ...) = nullptr;
inline void (*prev_frame)(const kja_cb_k2&) = nullptr;
inline int (*prev_confirm)(uint32_t, const kja_cb_k2&, kja_cb_event&, kja_cb::DamageRequest&) = nullptr;
enum Geo : uint8_t { GeoNone = 0, GeoHit = 1, GeoMiss = 2, GeoPending = 3, GeoFallback = 4 };
struct Sent {
    uint32_t session = 0, sequence = 0, target = 0;
    uint8_t geo = GeoNone;
};
inline Sent sent[KJA_CB_EVENTS]{};
struct Window {
    uint64_t start = 0;
    uint32_t target = 0;
    unsigned proposals = 0, hit = 0, miss = 0, fallback = 0, pending = 0, k2_hit = 0, k2_miss = 0, k2_zero = 0,
             k2_paced = 0, k2_other = 0;
};
inline Window win{};
inline uint32_t verdict_seen = 0;
inline bool verdict_primed = false;
// Big creature = one of the (at most two) rider-large creatures MESHCOLL02 currently streams near the player.
inline bool big(uint32_t id) {
    return A::physical_id(id);
}
inline void flush(uint64_t now) {
    const uint64_t freq = kja_cb::frequency();
    if (!win.start || !freq || now < win.start || now - win.start < 10 * freq) return;
    if (log)
        log("CRSABER13N split v001 window_s=%.1f target=%08x proposals=%u geometry_hit=%u geometry_miss=%u geometry_fallback=%u pending_retries=%u k2_hit=%u k2_miss_d20=%u k2_hit_no_damage=%u k2_paced=%u k2_other=%u blade_radius_mm=%u",
            double(now - win.start) / double(freq), win.target, win.proposals, win.hit, win.miss, win.fallback,
            win.pending, win.k2_hit, win.k2_miss, win.k2_zero, win.k2_paced, win.k2_other, radius_mm);
    win = Window{};
}
inline int confirm(uint32_t session, const kja_cb_k2& host, kja_cb_event& e, kja_cb::DamageRequest& req) {
    const uint64_t hit0 = A::confirmed, miss0 = A::missed, fall0 = A::fallbacks;
    const int result = prev_confirm ? prev_confirm(session, host, e, req) : 1;
    if (!split_log || e.kind != KJA_CB_SABER || e.attacker != host.player_id || !big(e.target)) return result;
    const uint8_t geo = result == 2             ? GeoPending
                        : A::confirmed != hit0  ? GeoHit
                        : A::missed != miss0    ? GeoMiss
                        : A::fallbacks != fall0 ? GeoFallback
                                                : GeoNone;
    if (geo == GeoNone) return result; // MESHCOLL01 did not test it (off, suspended, not a blade proposal)
    if (!win.start) win.start = kja_cb::now();
    win.target = e.target;
    if (geo == GeoPending) {
        ++win.pending;
        return result;
    } // re-queued for the next native draw; classified on its retry
    ++win.proposals;
    if (geo == GeoHit)
        ++win.hit;
    else if (geo == GeoMiss)
        ++win.miss;
    else
        ++win.fallback;
    if (geo != GeoMiss)
        sent[e.sequence % KJA_CB_EVENTS] = {session, e.sequence, e.target, geo}; // a miss carries no roll
    return result;
}
inline void classify(const kja_cb_verdict& v) {
    auto& s = sent[v.event_sequence % KJA_CB_EVENTS];
    if (s.geo == GeoNone || s.session != v.producer_session || s.sequence != v.event_sequence || s.target != v.target)
        return;
    s = Sent{};
    if (kja_tempo::tempo_verdict(v))
        ++win.k2_paced; // No round token, no die rolled
    else if (v.status == KJA_CB_VS_ROLLED && v.result >= 1 && v.result <= 3)
        (v.damage > 0 ? ++win.k2_hit : ++win.k2_zero);
    else if (v.status == KJA_CB_VS_ROLLED && v.result == KJA_CB_MISS)
        ++win.k2_miss; // K2's d20 said miss
    else
        ++win.k2_other; // refused by another existing gate
}
inline void frame(const kja_cb_k2& host) {
    if (prev_frame) prev_frame(host);
    if (!split_log) return;
    const uint32_t head = host.verdict_head;
    if (!verdict_primed || head < verdict_seen) {
        verdict_seen = head;
        verdict_primed = true;
    }
    if (head - verdict_seen > KJA_CB_VERDICTS) verdict_seen = head - KJA_CB_VERDICTS;
    while (verdict_seen != head) {
        const auto& v = host.verdicts[verdict_seen % KJA_CB_VERDICTS];
        ++verdict_seen;
        if (v.attacker == host.player_id) classify(v);
    }
    flush(kja_cb::now());
}
template <class Frame, class Confirm>
inline void configure(const wchar_t* ini, void (*logger)(const char*, ...), Frame& frame_hook, Confirm& confirm_hook) {
    log = logger;
    enabled = GetPrivateProfileIntW(L"kja", L"crsaber13n", 1, ini) != 0;
    radius_mm = std::min(40u, unsigned(GetPrivateProfileIntW(L"kja", L"crsaber13n_blade_radius_mm", 20, ini)));
    split_log = enabled && GetPrivateProfileIntW(L"kja", L"crsaber13n_split_log", 1, ini) != 0;
    kja_crsaber::radius_m = enabled ? float(radius_mm) * .001f : 0.f;
    // Chain once: a repeated configure must never make a wrapper its own predecessor.
    if (split_log && frame_hook != &frame) {
        prev_frame = frame_hook;
        frame_hook = frame;
    }
    if (split_log && confirm_hook != &confirm) {
        prev_confirm = confirm_hook;
        confirm_hook = confirm;
    }
    if (log)
        log("CRSABER13N config v001 enabled=%d blade_radius_mm=%u swept=previous_to_current_blade_quad split_log=%d split_window_s=10 targets=stream_selected_big_creatures rolls=K2_unchanged",
            int(enabled), enabled ? radius_mm : 0u, int(split_log));
}
}

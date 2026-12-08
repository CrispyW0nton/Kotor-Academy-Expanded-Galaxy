#pragma once
#include "stealth_native_STEALTH01_v003.h"
#include "../../protocol/kja_stealth_win_STEALTH01_v003.h"
#include "../../protocol/kja_companion_COMP01a_v001.h"
namespace kja_stealth_runtime {
inline bool enabled = false, ready = false, context_live = false, motion_fault = false;
inline kja_stealth::Mapping mapping;
inline kja_stealth::Snapshot out{};
inline kja_stealth::Ack ack{};
inline uint32_t session = 0, peer_session = 0, torn = 0, releases = 0, refused = 0;
struct Loss {
    uint32_t id = 0, gen = 0, owner = 0, frame = 0;
    bool pending = false;
};
inline Loss loss[7]{};
inline uint32_t waiting = 0;
inline void loss_reset(unsigned slot) {
    if (slot < 7) loss[slot] = {};
}
// A live enemy was handed back to the game's round AI the moment the game's own perception list dropped the player
// (about 20 m), mid-fight. An owned enemy now keeps its live controller for [kja] stealth_hold_ms after its last native
// knowledge, with that knowledge remembered for the peer, unless the player is in stealth mode (then the old rule
// applies at once). The window does not run in pause / menus. 0 = old behaviour.
inline uint32_t hold_ms = 8000, holds = 0, hold_expired = 0;
struct Hold {
    uint32_t id = 0, owner = 0, frame = 0;
    uint64_t known = 0, seen = 0;
    bool told = false;
};
inline Hold held[7]{};
inline void hold_known(unsigned slot, const kja_npc_grant& g) {
    if (slot >= 7) return;
    const uint64_t now = GetTickCount64();
    Hold& h = held[slot];
    h.id = g.object_id;
    h.owner = g.owner_epoch;
    h.known = h.seen = now;
    h.frame = 0;
    h.told = false;
}
inline bool hold(const kja_cb_k2& cb, unsigned slot, const kja_npc_grant& g);
inline bool holding(unsigned slot, const kja_npc_grant& g) {
    return slot < 7 && hold_ms && held[slot].id == g.object_id && held[slot].owner == g.owner_epoch &&
           held[slot].frame && out.frame - held[slot].frame <= 2;
}
// Pause/menu/focus loss (context_live=false), a stale ack (>250 ms, e.g. the first live frames after a long pause), an
// epoch/area/player mismatch and the one-frame reconnect handshake (ready=false) are NOT "no knowledge": the owned slot
// is kept and ENEMY01's own HOLD/stale/peer rules decide. consider still refuses NEW grants there through can_own.
inline bool evaluable() {
    return enabled && ready && context_live;
}
inline bool release_ready(const kja_cb_k2& cb, unsigned slot, const kja_npc_grant& g) {
    if (!ready || !context_live || slot >= 7)
        return false; // H1: not evaluable => keep (c007 integrated head released here)
    auto& l = loss[slot];
    if (!l.pending || l.id != g.object_id || l.gen != g.generation || l.owner != g.owner_epoch)
        l = {g.object_id, g.generation, g.owner_epoch, out.frame, true};
    const bool done = kja_stealth::drained(ack, slot, l.id, l.gen, l.owner, l.frame, cb.ack_session, cb.ack_sequence);
    if (!done) ++waiting;
    return done;
}
// The ENEMY01 upkeep gate for an owned slot. can wraps can_own (native reads) and runs only on evaluable frames. True =
// release the slot now (live, fresh peer, no native knowledge, flights drained).
template <class CanOwn>
inline bool upkeep_release(const kja_cb_k2& cb, unsigned slot, const kja_npc_grant& g, CanOwn can) {
    if (!evaluable()) return false;
    if (can()) {
        loss_reset(slot);
        hold_known(slot, g);
        return false;
    }
    if (hold(cb, slot, g)) return false;
    return release_ready(cb, slot, g);
}
inline uint64_t freq = 1;
inline void (*log)(const char*, ...) = nullptr;
inline bool hold(const kja_cb_k2& cb, unsigned slot, const kja_npc_grant& g) {
    if (!hold_ms || slot >= 7) return false;
    Hold& h = held[slot];
    const uint64_t now = GetTickCount64();
    if (h.id != g.object_id || h.owner != g.owner_epoch) {
        h = {};
        h.id = g.object_id;
        h.owner = g.owner_epoch;
        h.known = h.seen = now;
    }                                                // a new owner: its own window
    if (now - h.seen > 500) h.known += now - h.seen; // pause, menu, focus loss: the window does not run
    h.seen = now;
    kja_stealth_native::Cache pc;
    if (!kja_stealth_native::snapshot(cb.player_id, cb.area_id, pc) || pc.mode)
        return false; // a stealthed player: the old rule
    if (now - h.known >= hold_ms) {
        if (h.told) {
            h.told = false;
            ++hold_expired;
            if (log && hold_expired <= 48)
                log("STEALTHHOLD53 expired observer=%08x slot=%u owner=%u hold_ms=%u", g.object_id, slot, g.owner_epoch,
                    hold_ms);
        }
        return false;
    }
    h.frame = out.frame ? out.frame : 1;
    if (!h.told) {
        h.told = true;
        ++holds;
        if (log && holds <= 48)
            log("STEALTHHOLD53 keep observer=%08x slot=%u owner=%u hold_ms=%u", g.object_id, slot, g.owner_epoch,
                hold_ms);
    }
    return true;
}
inline void configure(const wchar_t* ini, DWORD thread, void (*logger)(const char*, ...)) {
    // Invoked only after bridge exact_exe acceptance; no standalone injection path.
    log = logger;
    enabled = GetPrivateProfileIntW(L"kja", L"stealth01", 0, ini) != 0;
    hold_ms = GetPrivateProfileIntW(L"kja", L"stealth_hold_ms", 8000, ini);
    kja_stealth_native::thread = thread;
    kja_stealth_native::qualified = true;
    freq = kja_stealth::frequency();
    session = uint32_t(kja_stealth::clock()) ^ (GetCurrentProcessId() << 16) ^ kja_stealth::Capability;
    if (!session) session = 1;
}
inline void begin(const kja_cb_k2& cb, uint32_t frame, bool live) {
    ready = false;
    context_live = live;
    motion_fault = false;
    if (!enabled) return;
    out = {};
    out.session = session;
    out.qpc = kja_stealth::clock();
    out.frame = frame;
    out.host_epoch = cb.host_epoch;
    out.area = cb.area_id;
    out.player = cb.player_id;
    out.enabled = 1;
    if (!mapping.open(true)) return;
    if (!kja_stealth::read(mapping.data->ja, ack)) {
        ++torn;
        return;
    }
    ready = live && kja_stealth::peer(ack, out, out.qpc, freq);
    if (ready && peer_session != ack.session) {
        peer_session = ack.session;
        ready = false;
    } // reconnect: one empty handshake frame
}
template <class F> inline void targets(const kja_cb_k2& cb, uint32_t observer, F visit) {
    if (cb.player_hp > 0 && observer != cb.player_id && kja_companion::direction(cb, observer, cb.player_id))
        visit(cb.player_id, 0u);
    for (uint32_t n = 0; n < cb.entity_count && n < KJA_CB_ENTITIES; ++n) {
        const auto& e = cb.entities[n];
        if (e.object_id != observer && e.object_id != cb.player_id && kja_cb::valid(e) && e.hp > 0 &&
            kja_companion::direction(cb, observer, e.object_id))
            visit(e.object_id, e.generation);
    }
}
inline bool can_own(const kja_cb_k2& cb, uint32_t id, bool ally) {
    if (!enabled) return true;
    if (!ready || !context_live || cb.entity_count > KJA_CB_ENTITIES) return false;
    kja_stealth_native::Cache c;
    if (!kja_stealth_native::snapshot(id, cb.area_id, c)) return false;
    kja_stealth::Motion motion{};
    if (!kja_stealth_native::motion(id, 0, 0, motion) || motion.area != cb.area_id) return false;
    bool known = false, unknown = false;
    targets(cb, id, [&](uint32_t target, uint32_t gen) {
        auto p = kja_stealth_native::pair(c, 0, 0, target, gen);
        known |= kja_stealth::detected(p.sample, p.native_bits);
        unknown |= p.sample == kja_stealth::Unknown;
    });
    // Enemies with no known opponent return to K2 investigation. Allies can still follow with explicitly empty native
    // knowledge; unknown reads release them to native too.
    return known || (ally && !unknown);
}
inline bool may_cast(uint32_t observer, uint32_t target, uint32_t area) {
    if (!enabled || observer == target) return true;
    if (!ready) return false;
    kja_stealth_native::Cache c;
    if (!kja_stealth_native::snapshot(observer, area, c)) return false;
    const auto p = kja_stealth_native::pair(c, 0, 0, target, 0);
    return kja_stealth::detected(p.sample, p.native_bits);
}
inline void publish(const kja_cb_k2& cb, const kja_npc_k2& npc) {
    if (!enabled || !mapping.data) return;
    // Cross-channel transition must never relabel old pairs with a new host identity.
    out.count = 0;
    out.overflow = 0;
    out.qpc = kja_stealth::clock();
    if (context_live) {
        motion_fault = !kja_stealth_native::motion(cb.player_id, 0, cb.host_epoch, out.motion[0]) ||
                       out.motion[0].area != cb.area_id;
        if (motion_fault) out.motion[0].valid = 0;
    }
    if (ready && cb.host_epoch == out.host_epoch && cb.area_id == out.area && cb.player_id == out.player) {
        for (unsigned i = 0; i < KJA_NPC_SLOTS; ++i) {
            const auto& g = npc.grants[i];
            if (g.state != KJA_NPC_OWNED && g.state != KJA_NPC_GRANTING) continue;
            kja_stealth_native::Cache c;
            kja_stealth_native::snapshot(g.object_id, cb.area_id, c);
            c.id = g.object_id;
            if (!kja_stealth_native::motion(g.object_id, g.generation, g.owner_epoch, out.motion[i + 1]) ||
                out.motion[i + 1].area != cb.area_id) {
                out.motion[i + 1].valid = 0;
                c.valid = false;
            }
            const bool remembered = holding(i, g) && c.valid; // The peer keeps the knowledge the hold keeps
            targets(cb, g.object_id, [&](uint32_t target, uint32_t gen) {
                auto p = kja_stealth_native::pair(c, g.generation, g.owner_epoch, target, gen);
                if (remembered && target == cb.player_id && p.sample != kja_stealth::Unknown &&
                    !kja_stealth::detected(p.sample, p.native_bits)) {
                    p.sample = kja_stealth::Cached;
                    p.native_bits |= kja_stealth::Seen;
                }
                kja_stealth::append(out, p);
            });
        }
    }
    kja_stealth::write(mapping.data->k2, out);
    // Observe native mode only; the native paused quickbar owns request/eligibility/execution.
    static uint32_t actor = 0, area = 0;
    static int mode = -1;
    kja_stealth_native::Cache pc;
    if (context_live && kja_stealth_native::snapshot(cb.player_id, cb.area_id, pc) &&
        (actor != cb.player_id || area != cb.area_id || mode != pc.mode)) {
        actor = cb.player_id;
        area = cb.area_id;
        mode = pc.mode;
        if (log)
            log("STEALTH01 native_mode actor=%08x area=%08x host=%u mode=%d source_qpc=%llu frame=%u request=unobserved",
                actor, area, cb.host_epoch, mode, out.qpc, out.frame);
    }
}
inline void status() {
    if (log)
        log("STEALTH01 enabled=%d peer=%d session=%u host=%u area=%08x player=%08x pairs=%u overflow=%u torn=%u faults=%u release=%u refuse=%u native_updates_requested=0 toggle_dispatches=0 drain_wait=%u motion_fault=%d source_qpc=%llu frame=%u",
            enabled, ready, session, out.host_epoch, out.area, out.player, out.count, out.overflow, torn,
            kja_stealth_native::faults, releases, refused, waiting, motion_fault, out.qpc, out.frame);
}
}

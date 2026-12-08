// Bridge only; the JA DLL and the JA selftests are unchanged.
//
// "In combat" for the three swing rules (DOORBASH01 L7, BASH02 r1 fix 2, SABERUNLOCK01 R1) becomes K2's +0x520 AND
// explicit evidence of a live hostile within bash_threat_dm (100 = 10 m): a CB01 entity, i.e. one that passed CB01's
// own filter (alive, hp > 0, GetIsEnemy toward the player, same area), excluding Party and the player. K2's own Bash
// sets +0x520 for 5-8 s, so the bare flag refused every swing after a bash (13 of 17 contacts, reason=combat). The
// selected-target exception is unchanged (the three headers apply it). Edges log "BASH03 threat...". RC2
// bash_click_hold (0). While an INT04 hold, a DOORBASH01 pending bash, a SABERUNLOCK01 pending cut or an INT04 lease is
// in flight (JKA requested, Action mode, foreground, no GUI, no pause, no scene other than K2's approach), the
// world-click button's WINDOW MESSAGES never reach K2: its DOWN/DBLCLK and the UP of a DOWN swallowed here. K2 runs its
// world click on the release (CClientExoAppInternal::HandleLMouseUp 0x7B3680 -> ActivateWorldClick,
// pause_mouse_core_PAUSE02_v001.h:12-14); The C009-FIX A2 mask (KjaMouse, DirectInput st[12..15]) is unchanged. RMB,
// MMB, X buttons and the wheel stay K2's; popups (tutorial OK, XP OK) have gui/pause set and are never filtered. K2's
// swap-buttons option makes WM_RBUTTON the world-click button (kja_pause02::Filter::click_button). One "BASH03
// clickhold begin/end" pair per hold. RC3 door_bash_pause_clock (0). DOORBASH01's round budget (door_bash_round_ms)
// counts scene-free time only (GUI, pause, scripted scene: K2's Bash tutorial is a modal pause), and no_effect is never
// declared under a scene, so K2's queue is not cleared while its own popup is up (the INT04 Hold04 rule,
// interact_lease_core_INT04_v001.h:55-59). Coalescing door_bash_coalesce (0) + door_bash_coalesce_rounds (2). While a
// DOORBASH01 bash is pending, a contact on the SAME target is folded into it: no busy/not_owner refusal, no new
// dispatch, no cooldown restart ("BASH03 coalesce"); a world click swallowed by RC2 counts as a swing at it. the round
// clock, the baseline sample and the INT04 waiver window are renewed. At most door_bash_coalesce_rounds extra rounds
// per dispatch; With door_bash_coalesce on, (a) while the coalesced bash is pending on the INT04 hold's own target, the
// hold's progress clock is renewed every frame, so INT04's 3 s stall cannot clear K2's queue before DOORBASH01's own
// round budget; that budget, the coalesce cap and the INT04 timeout bound the bash; (b) a continuation also restarts
// the INT04 hold timeout (since/frozen); Game thread only, except ClickFilter::on_message (the K2 window procedure;
// plain counters as kja_pause02::Filter). No engine pointer is kept.
#pragma once
#include "../../protocol/kja_combat_core_CB01_v001.h"
#include "../../protocol/kja_companion_COMP01a_v001.h"
#include "../../protocol/kja_scripted_DLG01_v001.h"
#include "doorbash_DOORBASH01_v002.h" // the bridge's DOORBASH01 header (kja_doorbash, kja_int03, kja_int04, kja_int04_flow)
#include "pause_mouse_core_PAUSE02_v001.h" // kja_pause02::classify / Msg / Filter::click_button (pure)
#include <cmath>
#include <cstdint>

namespace kja_bash03 {
namespace db = kja_doorbash;
constexpr uint32_t none = kja_int03::none;
struct Config {
    bool threat_rule = false; // [kja] bash_threat_rule: RC1
    float threat_m =
        10.f; // [kja] bash_threat_dm (100; 20..400): a live hostile this close keeps the swing rules refusing
    bool click_hold = false;      // [kja] bash_click_hold: RC2 window-message world-click hold
    bool pause_clock = false;     // [kja] door_bash_pause_clock: RC3 scene-free round clock
    bool coalesce = false;        // [kja] door_bash_coalesce: same-target swings fold into the pending bash
    uint32_t coalesce_rounds = 2; // [kja] door_bash_coalesce_rounds (0..4): extra K2 Bash rounds per dispatch
};
inline Config cfg;
inline void (*report)(const char*, ...) = nullptr;
#define BASH03_LOG(...)                                                                                                \
    do {                                                                                                               \
        if (::kja_bash03::report) ::kja_bash03::report(__VA_ARGS__);                                                   \
    } while (0)
struct Stats {
    unsigned threat_edges = 0, cleared = 0, episodes = 0, swallowed = 0, coalesced = 0, clicks = 0, continued = 0,
             scene_waits = 0, results = 0, missed = 0;
    unsigned long long frozen_ms = 0;
};
inline Stats stats;

// RC1: threat evidence ----
struct Foe {
    bool found = false;
    uint32_t id = none;
    float dist = INFINITY;
};
// CB01's list holds only GetIsEnemy hostiles toward the player and COMP01 party members (alive, same area, <= 40 m).
inline Foe nearest_foe(const kja_cb_k2& cs, kja_vec3 feet, uint32_t player) {
    Foe f;
    if (!kja_cb::finite(feet)) return f;
    for (uint32_t k = 0; k < cs.entity_count && k < KJA_CB_ENTITIES; ++k) {
        const auto& e = cs.entities[k];
        if (!kja_cb::valid(e) || (e.flags & kja_companion::Party) || e.object_id == cs.player_id ||
            e.object_id == player)
            continue;
        const float dx = e.feet.x - feet.x, dy = e.feet.y - feet.y, dz = e.feet.z - feet.z;
        const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (d < f.dist) {
            f.found = true;
            f.id = e.object_id;
            f.dist = d;
        }
    }
    return f;
}
enum class Basis : uint8_t { clear, raw, raw_no_list, foe, no_foe };
inline const char* basis_name(Basis b) {
    static const char* n[] = {"clear", "raw", "raw_no_list", "foe", "no_foe"};
    return n[unsigned(b)];
}
struct Threat {
    bool fight = false, raw = false, list = false;
    Basis basis = Basis::clear;
    Foe foe;
};
// raw = K2 +0x520 (bridge host.in_combat); list = CB01 publishes a live hostile list (state.flags & KJA_CB_ENABLED).
inline Threat judge(const Config& c, bool raw, bool list, const Foe& foe) {
    Threat t;
    t.raw = raw;
    t.list = list;
    t.foe = foe;
    if (!c.threat_rule) {
        t.fight = raw;
        t.basis = raw ? Basis::raw : Basis::clear;
        return t;
    }
    if (!raw) {
        t.basis = Basis::clear;
        return t;
    }
    if (!list) {
        t.fight = true;
        t.basis = Basis::raw_no_list;
        return t;
    }
    if (foe.found && foe.dist <= c.threat_m) {
        t.fight = true;
        t.basis = Basis::foe;
        return t;
    }
    t.basis = Basis::no_foe;
    return t; // K2's own Bash (or a stale flag)
}
struct ThreatEdge {
    bool have = false, fight = false;
    Basis basis = Basis::clear;
    unsigned logs = 0;
};
inline ThreatEdge threat_edge;
// Per bridge frame, before the DOORBASH01/BASH02/SABERUNLOCK01 frames; the result's .fight is their Context in_combat.
inline Threat assess(bool raw, const kja_cb_k2& cs, kja_vec3 feet, uint32_t player) {
    const bool list = (cs.flags & KJA_CB_ENABLED) != 0;
    const Threat t = judge(cfg, raw, list, (cfg.threat_rule && raw && list) ? nearest_foe(cs, feet, player) : Foe{});
    if (cfg.threat_rule && (!threat_edge.have || t.fight != threat_edge.fight || t.basis != threat_edge.basis)) {
        threat_edge.have = true;
        threat_edge.fight = t.fight;
        threat_edge.basis = t.basis;
        ++stats.threat_edges;
        if (t.basis == Basis::no_foe) ++stats.cleared;
        if (++threat_edge.logs <= 256)
            BASH03_LOG("BASH03 threat fight=%d raw=%d list=%d basis=%s foe=%08x dist=%.1f radius=%.1f", int(t.fight),
                       int(t.raw), int(t.list), basis_name(t.basis), t.foe.id, t.foe.found ? double(t.foe.dist) : -1.0,
                       double(cfg.threat_m));
    }
    return t;
}

// RC2: world-click hold ----
struct HoldInputs {
    bool requested = false, action = false; // control.requested, combat_mode == Action
    bool lease = false, int04 = false, doorbash = false,
         saber = false; // control.lease_now, INT04 hold, DOORBASH01/SABERUNLOCK01 pending
    bool foreground = false, gui = false, paused = false;
    uint32_t scripted = KJA_SCRIPT_NONE;
};
inline bool held_action(const HoldInputs& h) {
    return h.lease || h.int04 || h.doorbash || h.saber;
}
inline bool scene(const HoldInputs& h) {
    return h.gui || h.paused || (h.scripted != KJA_SCRIPT_NONE && h.scripted != KJA_SCRIPT_APPROACH);
}
inline bool click_hold(const Config& c, const HoldInputs& h) {
    return c.click_hold && h.requested && h.action && held_action(h) && h.foreground && !scene(h);
}
inline const char* release_why(const Config& c, const HoldInputs& h) {
    if (!c.click_hold) return "off";
    if (!h.requested || !h.action) return "mode";
    if (!held_action(h)) return "resolved";
    if (!h.foreground) return "focus";
    if (h.gui) return "gui";
    if (h.paused) return "pause";
    return "scene";
}
// Window-message filter, chained IN FRONT of PAUSE02's (a swallowed message never reaches PAUSE02's K2-held tracker,
// exactly as K2 never sees it). True = forward.
struct ClickFilter {
    bool down_swallowed = false;
    unsigned downs = 0, ups = 0;
    bool on_message(const kja_pause02::Msg& x, bool hold, uint8_t click) {
        if (!x.button || x.button != click) return true;
        if (x.kind == kja_pause02::Kind::Down) {
            if (!hold) {
                down_swallowed = false;
                return true;
            } // a press K2 sees: an UP lost earlier (focus change) is not ours any more
            down_swallowed = true;
            ++downs;
            return false;
        }
        if (x.kind == kja_pause02::Kind::Up && down_swallowed) {
            down_swallowed = false;
            ++ups;
            return false;
        } // never an orphan world click
        return true;
    }
};
struct HoldEdge {
    bool on = false;
    uint64_t since = 0;
    unsigned downs = 0, ups = 0;
};
inline HoldEdge hold_edge;
// Per bridge frame (game thread), after the INT04 frame: the value the window filter reads until the next frame.
inline bool publish(const HoldInputs& h, uint64_t now, const ClickFilter& f) {
    const bool on = click_hold(cfg, h);
    if (on && !hold_edge.on) {
        hold_edge.on = true;
        hold_edge.since = now;
        hold_edge.downs = f.downs;
        hold_edge.ups = f.ups;
        ++stats.episodes;
        BASH03_LOG("BASH03 clickhold begin lease=%d int04=%d doorbash=%d saber=%d scripted=%u", int(h.lease),
                   int(h.int04), int(h.doorbash), int(h.saber), h.scripted);
    } else if (!on && hold_edge.on) {
        hold_edge.on = false;
        const unsigned sw = f.downs - hold_edge.downs;
        stats.swallowed += sw;
        BASH03_LOG("BASH03 clickhold end swallowed=%u ups=%u ms=%llu why=%s", sw, f.ups - hold_edge.ups,
                   static_cast<unsigned long long>(now - hold_edge.since), release_why(cfg, h));
    }
    return on;
}
inline unsigned clicks_seen = 0;
// Swallowed world-click DOWNs since the last call.
inline unsigned take_clicks(const ClickFilter& f) {
    const unsigned d = f.downs - clicks_seen;
    clicks_seen = f.downs;
    return d;
}

// RC3 + coalescing: the DOORBASH01 frame ----
// Per-dispatch bookkeeping beside kja_doorbash::pending.
struct Tally {
    uint32_t target = none;
    uint64_t since = 0, last = 0, frozen = 0, frozen_total = 0, dispatched = 0;
    unsigned hits = 0, clicks = 0, rounds = 0, coalesced = 0, clicks_total = 0;
};
inline Tally tally;
inline void sync(uint64_t now) {
    const auto& p = db::pending;
    if (!p.active) {
        tally = Tally{};
        return;
    }
    if (tally.target != p.target || tally.since != p.since) {
        tally = Tally{};
        tally.target = p.target;
        tally.since = tally.dispatched = p.since;
        tally.last = now;
    }
}
inline uint64_t elapsed(uint64_t now) {
    const uint64_t total = now >= db::pending.since ? now - db::pending.since : 0;
    return cfg.pause_clock ? (total > tally.frozen ? total - tally.frozen : 0) : total;
}
inline bool may_continue(bool ok, bool in_scene) {
    const auto& p = db::pending;
    return cfg.coalesce && !p.shot && ok && !in_scene && tally.rounds < cfg.coalesce_rounds &&
           (tally.hits + tally.clicks) > 0 && p.hold && kja_int04_flow::state.hold.held &&
           kja_int04_flow::state.hold.target == p.target;
}
inline void interrupt_inner(const kja_int03::Native& n, bool& interrupted) {
    __try {
        kja_int03::api.interrupt(n.srv, n.pid);
        interrupted = true;
        ++db::stats.interrupts;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++db::stats.faults;
    }
}
// kja_doorbash::track with the scene-free clock, the scene guard and the coalesced continuation.
inline void track(uint64_t now, bool in_scene) {
    auto& p = db::pending;
    if (!p.active) return;
    sync(now);
    {
        auto& h = kja_int04_flow::state.hold; // FIX D2a: K2's Bash round is progress for the INT04 hold (no 3 s stall)
        if (cfg.coalesce && p.hold && h.held && h.target == p.target) h.progress_at = now;
    }
    if (cfg.pause_clock && in_scene && now > tally.last) {
        tally.frozen += now - tally.last;
        tally.frozen_total += now - tally.last;
        stats.frozen_ms += now - tally.last;
    }
    tally.last = now;
    kja_int03::Native n{};
    db::Sample s;
    const bool ok = kja_int03::native_safe(n) && db::read_sample(n, p.target, p.kind, s);
    if (ok)
        p.last = s;
    else
        s = p.last;
    const uint64_t ms = elapsed(now);
    const db::Outcome o = db::judge(p.first, s, ms, p.hold, db::cfg);
    if (o == db::Outcome::pending) return;
    if (cfg.pause_clock && in_scene && o == db::Outcome::no_effect) {
        ++stats.scene_waits;
        return;
    } // never under K2's own popup
    if ((o == db::Outcome::damaged || o == db::Outcome::no_effect) && may_continue(ok, in_scene)) {
        BASH03_LOG("BASH03 continue obj=%08x hp %d->%d round=%u hits=%u clicks=%u ms=%llu outcome=%s", p.target,
                   p.first.hp, s.hp, tally.rounds + 1, tally.hits, tally.clicks, static_cast<unsigned long long>(ms),
                   db::outcome_name(o));
        p.first = s;
        p.since = now;
        tally.since = now;
        tally.last = now;
        tally.frozen = 0;
        tally.hits = tally.clicks = 0;
        ++tally.rounds;
        ++stats.continued;
        if (o == db::Outcome::no_effect) ++stats.missed;
        if (kja_int04::bash.target == p.target)
            kja_int04::bash.until_ms = now + db::cfg.window_ms; // the same waiver, one more round
        {
            auto& h = kja_int04_flow::state.hold; // FIX D2b: one more INT04 hold budget (timeout) for the extra round
            if (h.held && h.target == p.target) {
                h.since = now;
                h.frozen = 0;
                h.progress_at = now;
            }
        }
        return;
    }
    ++db::stats.results;
    ++stats.results;
    bool interrupted = false;
    if (db::interrupt_after(o) && ok && n.pid != none) {
        if (p.hold && kja_int04_flow::state.hold.held && kja_int04_flow::state.hold.target == p.target)
            kja_int04_flow::end_hold();
        interrupt_inner(n, interrupted);
    }
    if (kja_int04::bash.target == p.target) kja_int04::disarm("doorbash_result");
    DOORBASH_LOG("DOORBASH01 result obj=%08x hp %d->%d state=%d->%d outcome=%s ms=%llu weapon=%u lease=%d interrupt=%d",
                 p.target, p.first.hp, s.hp, p.first.state, s.state, db::outcome_name(o),
                 static_cast<unsigned long long>(ms), p.weapon, int(p.hold), int(interrupted));
    BASH03_LOG("BASH03 result obj=%08x outcome=%s total_ms=%llu frozen_ms=%llu rounds=%u coalesced=%u clicks=%u",
               p.target, db::outcome_name(o),
               static_cast<unsigned long long>(now >= tally.dispatched ? now - tally.dispatched : 0),
               static_cast<unsigned long long>(tally.frozen_total), tally.rounds, tally.coalesced, tally.clicks_total);
    p = db::Pending{};
    tally = Tally{};
}
// A contact on the pending bash's own target: folded into it. True = consumed (never reaches gate/handle).
inline bool coalesce(const db::Contact& c, const db::Context& x) {
    const auto& p = db::pending;
    if (!cfg.coalesce || !p.active || c.object_id != p.target) return false;
    if (p.shot) return true;
    sync(x.now_ms);
    if (c.age_ms > db::cfg.stale_ms || (db::limiter.any && c.swing == db::limiter.last_swing)) {
        ++db::stats.ignored;
        return true;
    }
    if (c.player_id != x.player_id || x.player_id == none || !kja_doorbash_wire::melee_class(c.weapon_class))
        return false;
    db::limiter.any = true;
    db::limiter.last_swing = c.swing; // one per swing; the per-target cooldown is NOT restarted
    ++tally.hits;
    ++tally.coalesced;
    ++stats.coalesced;
    BASH03_LOG("BASH03 coalesce obj=%08x swing=%u seq=%u round=%u hits=%u", c.object_id, c.swing, c.seq, tally.rounds,
               tally.hits);
    return true;
}
// Replaces kja_doorbash::frame in the bridge. All BASH03 keys at their code defaults. Clicks = take_clicks: world-click
// DOWNs RC2 swallowed since the last frame.
inline void doorbash_frame(const db::Frame& fr, unsigned clicks) {
    if (!cfg.pause_clock && !cfg.coalesce) {
        db::frame(fr);
        return;
    }
    const uint64_t now = fr.x.now_ms;
    sync(now);
    if (db::pending.active && clicks && cfg.coalesce) {
        tally.clicks += clicks;
        tally.clicks_total += clicks;
        stats.clicks += clicks;
    }
    track(now, fr.x.scene);
    if (!db::cfg.enabled) return;
    auto& ch = db::channel;
    if (ch.data && ch.bad && !ch.writer) {
        const auto* m = ch.data;
        if (m->magic == KJA_DOORBASH_MAGIC && m->version == KJA_DOORBASH_VERSION &&
            m->total_size == sizeof(kja_doorbash_shared)) {
            ch.bad = false;
            ++db::stats.reopens;
        } else if (m->magic == 0) {
            ch.close();
            ch.bad = false;
            ++db::stats.reopens;
        }
    }
    if (!ch.open(false, now)) return;
    kja_doorbash_ja b;
    if (!ch.read(b)) return;
    if (b.producer != db::producer) {
        db::producer = b.producer;
        db::cursor = 0;
        db::limiter.reset(db::producer);
        DOORBASH_LOG("DOORBASH01 producer=%08x head=%u (JA session)", db::producer, b.head);
    }
    if (b.head == db::cursor) return;
    if (b.head - db::cursor > KJA_DOORBASH_RING) {
        db::stats.ignored += b.head - db::cursor - KJA_DOORBASH_RING;
        db::cursor = b.head - KJA_DOORBASH_RING;
    }
    while (db::cursor != b.head) {
        const kja_doorbash_contact& r = b.contacts[db::cursor % KJA_DOORBASH_RING];
        ++db::cursor;
        if (r.sequence != db::cursor) {
            ++db::stats.ignored;
            continue;
        }
        ++db::stats.contacts;
        db::Contact c;
        c.seq = r.sequence;
        c.swing = r.swing;
        c.object_id = r.object_id;
        c.kind = r.kind;
        c.weapon_class = r.weapon_class;
        c.item_id = r.item_id;
        c.player_id = r.player_id;
        c.hand = r.hand;
        c.age_ms = fr.qpc_now >= r.qpc ? (fr.qpc_now - r.qpc) * 1000 / (fr.qpc_freq ? fr.qpc_freq : 1) : 0;
        db::Context x = fr.x;
        x.busy = x.busy || db::pending.active;
        if (coalesce(c, x)) continue;
        const db::Why g = db::gate(c, x, db::cfg, db::limiter);
        if (g == db::Why::duplicate || g == db::Why::stale) {
            ++db::stats.ignored;
            continue;
        }
        db::limiter.note(c, now);
        if (g != db::Why::ok) {
            db::refuse(c, g, 0, nullptr, now);
            continue;
        }
        db::handle(c, now);
    }
}
inline void status() {
    BASH03_LOG(
        "BASH03 v001 status threat_rule=%d threat_m=%.1f click_hold=%d pause_clock=%d coalesce=%d rounds=%u threat_edges=%u cleared=%u "
        "episodes=%u swallowed=%u coalesced=%u clicks=%u continued=%u scene_waits=%u results=%u frozen_ms=%llu hold=%d missed=%u",
        int(cfg.threat_rule), double(cfg.threat_m), int(cfg.click_hold), int(cfg.pause_clock), int(cfg.coalesce),
        cfg.coalesce_rounds, stats.threat_edges, stats.cleared, stats.episodes, stats.swallowed, stats.coalesced,
        stats.clicks, stats.continued, stats.scene_waits, stats.results, stats.frozen_ms, int(hold_edge.on),
        stats.missed);
}
}

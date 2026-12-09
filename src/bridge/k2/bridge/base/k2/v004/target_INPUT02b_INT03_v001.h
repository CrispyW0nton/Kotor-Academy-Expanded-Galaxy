#pragma once
// INT03: SUPERSEDES target_INPUT02b_HUD05_v001.h (include exactly one). Like HUD05 it defines KJA_TARGET02_HUD05 first,
// so target_INPUT02b_v001.h (still included by hud_target_FPV01_v003.h) compiles to nothing. Include order matters:
// this header goes where the HUD05 header was. Changes against HUD05 (the drawn-weapon path, the HUD05 aim hold and its
// logs are unchanged).
//  - resolve no longer requires IsHostile (vtable +0x138, RC1): focus list + As* kind + area + range + line of sight.
//  - holstered pick = INT03 camera cone (20 deg) then facing fallback, 10 m, non-hostiles win ties; a holstered Q/E
//    pick ends when it leaves the list or the camera turns more than 35 deg away from it.
//  - Q/E is bridge-ordered over the native focus list (left to right around the view) and never yields 7f000000 while a
//    candidate exists; a refusal is logged and never calls handoff_off.
//  - apply/focus only on a selection edge; force_target keeps a non-hostile selection out of FTGT01.
//  - TARGET02/INT03 selection lines go through kja_int03::report (the bridge's log), not KJA_HUD_LOG.
#ifdef KJA_TARGET02_V001_INCLUDED
#error "target_INPUT02b_INT03_v001.h must be included before target_INPUT02b_v001.h"
#endif
#ifdef KJA_TARGET02_HUD05
#error "target_INPUT02b_INT03_v001.h supersedes target_INPUT02b_HUD05_v001.h: include only one of them"
#endif
#define KJA_TARGET02_HUD05 1
#define KJA_TARGET02_INT03 1
#include "input_core_INPUT02b_v001.h"
#include "interact_native_INT03_v001.h"
#include "target_hold_HUD05_v001.h"
// Client selection IDs are normalized to server IDs on storage (00798160). No native pointer is retained. The native
// focus list is the eligibility source.
namespace kja_target02 {
using kja_interact::field;
inline kja_input02::Selection selection;
inline uint32_t player = kja_input02::none, area = kja_input02::none, epoch = 1;
inline bool active = false, drawn = false, faulted = false;
inline float range_m = 40.f;
// Temporary HUD override, independent of manual Q/E selection and HUD05 retention.
inline bool grenade_aim = false;
inline kja_hud02::Key grenade_key{};
inline uint64_t grenade_qpc = 0;
inline constexpr float grenade_cone_deg = 20.f, grenade_range_m = 18.f;
inline uint32_t hold_ms = 600; // [kja] target_aim_hold_ms, clamped 0..2000
inline kja_hud05::Hold hold;
inline kja_int03::Shown shown;  // INT03b prompt: what the holstered selection is
inline kja_int03::Aim last_aim; // Q/E orders around the latest view
inline kja_int03::List scratch; // per-call scratch; never holds a pointer across frames
// Temporary closest-facing HUD while RMB is held; manual selection is retained.
inline bool special_aim = false;
inline kja_hud02::Key (*special_choose)(const kja_ja_block&) = nullptr;
inline uint32_t logged_id = kja_input02::none;
inline kja_int03::Source logged_source = kja_int03::Source::none;
inline uintptr_t client() {
    const auto app = field<uintptr_t>(0xa1b4a4, 0);
    return app ? field<uintptr_t>(app, 4) : 0;
}
inline uint32_t server_id(uint32_t id) {
    return kja_int03::server_id(id);
}
inline uint32_t client_id(uint32_t id) {
    return kja_int03::client_id(id);
}
// Force (inspect/eligible) and HUD02 select_now. No SEH here: every caller owns one.
inline uintptr_t resolve(uintptr_t cl, uint32_t id) {
    if (id == kja_input02::none || id == player || !cl) return 0;
    kja_int03::Native n;
    if (!kja_int03::native(n) || n.cl != cl || n.area != area) return 0;
    return kja_int03::lookup(n, id, range_m, true, nullptr);
}
// With the weapon drawn, a MANUAL selection stays valid only while it is hostile (IsHostile routing, as the drawn Q/E
// list), so a holstered Q/E pick of a door or friendly ends when the weapon is drawn and the drawn pick falls back to
// aim_hostile. Same caller-owned SEH as resolve.
inline uintptr_t resolve_hostile(uintptr_t cl, uint32_t id) {
    if (id == kja_input02::none || id == player || !cl) return 0;
    kja_int03::Native n;
    if (!kja_int03::native(n) || n.cl != cl || n.area != area) return 0;
    kja_int03::Candidate c;
    const auto obj = kja_int03::lookup(n, id, range_m, true, &c);
    return obj && c.hostile ? obj : 0;
}
// "TARGET02 select" logs object changes only (an aim<->facing source flip of the same object is not logged) and at most
// select_budget lines per second; the next logged line carries skipped=N.
inline constexpr uint32_t select_budget = 4;
inline uint64_t select_window = 0;
inline uint32_t select_lines = 0, select_skipped = 0, select_seen = kja_input02::none;
inline void reset() {
    selection.reset(++epoch);
    active = false;
    hold.reset();
    shown = {};
    grenade_key = {};
    grenade_qpc = 0;
    kja_int03::focused_id = kja_input02::none;
}
inline void context(bool on, bool weapon_drawn, uint32_t pid, uint32_t aid) {
    if (player != pid || area != aid || (!on && active)) {
        reset();
        player = pid;
        area = aid;
    }
    active = on && !faulted;
    drawn = weapon_drawn;
}
// Focus feedback for an explicit selection edge only (UpdateFocusFeedback turns the PC and the camera).
inline bool apply(uint32_t id) {
    __try {
        if (id == kja_input02::none) return true;
        kja_int03::Native n;
        if (!kja_int03::native(n)) return false;
        const auto obj = kja_int03::lookup(n, id, range_m, false, nullptr);
        if (!obj) return false;
        kja_int03::focus_edge(n, obj, id);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        reset();
        return false;
    }
}
inline void show(const kja_int03::Candidate& c, kja_int03::Source source) {
    shown.id = c.id;
    shown.kind = c.kind;
    shown.hostile = c.hostile;
    shown.dist = c.dist;
    shown.in_reach = kja_int03::in_reach(c, kja_int03::cfg);
    shown.source = source;
}
inline bool cycle_inner(unsigned event) {
    using namespace kja_int03;
    const char* name = event == event_prev ? "Q" : "E";
    Native n;
    if (!native(n) || n.area != area) {
        INT03_LOG("INT03 refuse reason=context event=%s", name);
        return true;
    }
    List& L = scratch;
    gather(n, drawn ? range_m : cfg.range_m, L);
    // Q/E is an explicit request: trace every candidate once. A drawn weapon cycles hostiles only (attack targets).
    Candidate vis[max_candidates];
    uintptr_t objs[max_candidates];
    int m = 0;
    for (int i = 0; i < L.n; ++i) {
        if (drawn && !L.c[i].hostile) continue;
        if (!visible(n, L.obj[i])) continue;
        vis[m] = L.c[i];
        objs[m] = L.obj[i];
        ++m;
    }
    const uint32_t id = kja_int03::cycle(vis, m, last_aim, selection.id, event == event_next);
    if (id == none) {
        INT03_LOG("INT03 refuse reason=no_target event=%s listed=%d usable=%d drawn=%d", name, L.listed, L.n,
                  int(drawn));
        return true;
    }
    int k = 0;
    while (k < m && vis[k].id != id) ++k;
    selection.pick(id, epoch);
    focus_edge(n, objs[k], id);
    show(vis[k], Source::manual);
    logged_id = id;
    logged_source = Source::manual;
    INT03_LOG("TARGET02 cycle event=%s id=%08x kind=%s hostile=%d dist=%.2f n=%d epoch=%u", name, id,
              kind_name(vis[k].kind), int(vis[k].hostile), double(vis[k].dist), m, epoch);
    return true;
}
// Q/E (204/205). Returns false only on a native fault (the bridge then turns off, as before); "nothing to cycle" is a
// logged refusal and keeps JKA running.
inline bool cycle(unsigned event) {
    if (!active || (event != kja_int03::event_prev && event != kja_int03::event_next)) return false;
    __try {
        return cycle_inner(event);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        reset();
        return false;
    }
}
// Holstered pick and selection validity for this frame (INT03 candidates, lazy line of sight in score order).
inline uint32_t holstered(const kja_ja_block& j, bool& valid, kja_int03::Source& source, kja_int03::Candidate& picked,
                          kja_int03::Candidate& selected) {
    using namespace kja_int03;
    valid = selection.id == kja_input02::none;
    source = Source::none;
    picked = {};
    selected = {};
    Native n;
    if (!native(n) || n.area != area) return none;
    List& L = scratch;
    gather(n, cfg.range_m, L);
    const Aim a = aim_of(j);
    int sel = -1;
    for (int i = 0; i < L.n; ++i)
        if (L.c[i].id == selection.id) sel = i;
    if (selection.manual && selection.id != none) {
        const char* why = sel < 0                          ? "left_list"
                          : !manual_keep(a, L.c[sel], cfg) ? "looked_away"
                          : !visible(n, L.obj[sel])        ? "los"
                                                           : nullptr;
        if (why) {
            INT03_LOG("TARGET02 manual release id=%08x reason=%s epoch=%u", selection.id, why, epoch);
            selection.pick(none, epoch);
            sel = -1;
            valid = true;
        }
    }
    if (sel >= 0) {
        valid = true;
        selected = L.c[sel];
    }
    const Pick p = pick(L.c, L.n, a, cfg, [&](int i) { return visible(n, L.obj[i]); });
    if (p.index >= 0) {
        picked = L.c[p.index];
        source = p.source;
    }
    return p.id;
}
inline uint32_t aimed(const kja_ja_block& j) {
    bool valid = false;
    kja_int03::Source s;
    kja_int03::Candidate p, c;
    return holstered(j, valid, s, p, c);
}
// Selection for Force (FTGT01): a holstered non-hostile selection (door, container, friendly NPC) is no Force target,
// so FTGT01 falls through to its hostile cone instead of logging and discarding it every frame.
inline uint32_t force_target() {
    if (selection.id == kja_input02::none) return kja_input02::none;
    if (drawn) return selection.id; // drawn picks are HUD02 hostiles or a hostile-only Q/E pick
    return shown.id == selection.id && shown.hostile ? selection.id : kja_input02::none;
}
// Same native candidate list, camera view, cone math, hostility and LOS as TARGET02/INT03. Distance ranks them.
inline kja_hud02::Key grenade_choose(const kja_ja_block& j) {
    using namespace kja_int03;
    grenade_qpc = j.qpc;
    grenade_key = {};
    shown = {};
    Native n;
    if (!native(n) || n.pid != player || n.area != area) return grenade_key;
    List& L = scratch;
    gather(n, grenade_range_m, L);
    Config gc = cfg;
    gc.range_m = grenade_range_m;
    gc.cone_deg = grenade_cone_deg;
    gc.near_m = 0.f;
    const Aim aim = aim_of(j);
    int best = -1;
    for (int i = 0; i < L.n; ++i) {
        const auto& c = L.c[i];
        if (c.kind != Kind::creature || !c.hostile) continue;
        const auto creature = kja_cb_native::creature(n.srv, c.id);
        if (cone_offset(aim, c, gc) < 0) { // A listed tall body (AC-PT walker) is also tested up its height
            const float th = kja_tall57::height(creature);
            bool in = false;
            for (int s = 1; th > 0.f && s <= 4 && !in; ++s) {
                Candidate u = c;
                u.pos[2] += th * float(s) / 4.f - gc.lift_m;
                in = cone_offset(aim, u, gc) >= 0;
            }
            if (!in) continue;
        }
        if (!creature || kja_cb_native::hp(creature) <= 0 || !kja_cb_native::is_enemy(n.srv, c.id, n.pid)) continue;
        if (best >= 0 && (c.dist > L.c[best].dist || (c.dist == L.c[best].dist && c.id > L.c[best].id))) continue;
        if (visible(n, L.obj[i])) best = i;
    }
    if (best >= 0) {
        show(L.c[best], Source::aim);
        grenade_key = {shown.id, epoch};
    }
    if (logged_id != grenade_key.id || logged_source != shown.source) {
        logged_id = grenade_key.id;
        logged_source = shown.source;
        INT03_LOG("TARGET02 select source=%s id=%08x kind=%s hostile=%d dist=%.2f grenade=1 cone_deg=20 range_m=18",
                  source_name(shown.source), grenade_key.id, kind_name(shown.kind), int(shown.hostile),
                  double(shown.dist));
    }
    return grenade_key;
}
inline kja_hud02::Key choose(kja_hud02::Key automatic, const kja_hud02::View& view, const kja_cb_k2& combat,
                             const kja_ja_block& j) {
    const auto cl = client();
    const uint64_t now = GetTickCount64();
    if (special_aim && special_choose) {
        hold.reset(now);
        return special_choose(j);
    }
    last_aim = kja_int03::aim_of(j); // Q/E orders around the latest view, drawn or holstered
    if (grenade_aim) {
        hold.reset(now);
        return grenade_choose(j);
    } // no manual pick, facing fallback or 600-ms hold
    // (unchanged): the drawn pick (aim_hostile) briefly keeps the last hostile instead of blinking to none between
    // swings; the held key is presentation only (kja_hud05::present below).
    const kja_hud02::Key raw = automatic;
    kja_hud02::Key shown_key = raw;
    if (drawn && !selection.manual) {
        const auto srv = kja_cb_native::server();
        shown_key = hold.step(raw, hold_ms, view.fallback_m, now, [&](kja_hud02::Key k, bool held) {
            kja_hud05::Probe p;
            for (uint32_t i = 0; i < combat.entity_count && i < KJA_CB_ENTITIES; ++i) {
                const auto& e = combat.entities[i];
                if (e.object_id != k.id || e.generation != k.generation) continue;
                const float ox = e.feet.x - view.feet.x, oy = e.feet.y - view.feet.y, oz = e.feet.z - view.feet.z;
                p.found = true;
                p.alive = (e.flags & KJA_CB_ALIVE) && e.hp > 0;
                p.dist_m = std::sqrt(ox * ox + oy * oy + oz * oz);
                break;
            }
            if (held)
                p.valid =
                    p.found && srv && resolve(cl, k.id) != 0 && kja_cb_native::is_enemy(srv, k.id, combat.player_id);
            return p;
        });
    } else
        hold.reset(now);
    if (hold.ended != kja_hud05::End::none)
        KJA_HUD_LOG("INPUT02 target hold id=%08x ms=%u end=%s", hold.ended_id, unsigned(hold.ended_ms),
                    kja_hud05::end_name(hold.ended));
    bool deliberate = false;
    for (uint32_t i = 0; i < combat.entity_count; ++i)
        if (combat.entities[i].object_id == raw.id)
            deliberate = kja_hud02::metric(view, combat.entities[i]).kind < 2; // exclude nearby fallback takeover
    const auto old = selection.id;
    uint32_t id = kja_input02::none;
    if (drawn) {
        shown = {};
        const bool valid = (selection.manual ? resolve_hostile(cl, selection.id) : resolve(cl, selection.id)) != 0;
        id = selection.choose(epoch, valid, true, raw.id, deliberate, now);
        if (old != id)
            INT03_LOG("INPUT02 target source=%s id=%08x epoch=%u", selection.manual ? "manual" : "aim_hostile", id,
                      epoch);
    } else {
        bool valid = false;
        kja_int03::Source source = kja_int03::Source::none;
        kja_int03::Candidate picked, selected;
        const uint32_t automatic_id = holstered(j, valid, source, picked, selected);
        id = selection.choose(epoch, valid, false, automatic_id, deliberate, now);
        if (id == kja_input02::none)
            shown = {};
        else if (selection.manual && selected.id == id)
            show(selected, kja_int03::Source::manual);
        else if (picked.id == id)
            show(picked, source);
        else
            shown = {};
        // Object changes only, select_budget lines per second; a change made while over budget is logged (with
        // skipped=N) once the budget allows, if the selection still differs from the last logged one.
        if (id != select_seen) {
            select_seen = id;
            if (id != logged_id) ++select_skipped;
        }
        if (id != logged_id) {
            if (now - select_window >= 1000) {
                select_window = now;
                select_lines = 0;
            }
            if (select_lines < select_budget) {
                ++select_lines;
                const uint32_t skipped = select_skipped ? select_skipped - 1 : 0;
                select_skipped = 0;
                logged_id = id;
                logged_source = shown.source;
                INT03_LOG("TARGET02 select source=%s id=%08x kind=%s hostile=%d dist=%.2f reach=%d epoch=%u skipped=%u",
                          kja_int03::source_name(shown.source), id, kja_int03::kind_name(shown.kind),
                          int(shown.hostile), double(shown.dist), int(shown.in_reach), epoch, skipped);
            }
        } else
            select_skipped = 0;
    }
    return kja_hud05::present({id, id == raw.id ? raw.generation : epoch}, raw, shown_key, drawn, selection.manual);
}
}

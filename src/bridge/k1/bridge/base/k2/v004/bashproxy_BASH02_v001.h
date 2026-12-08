// Stacked on DOORBASH01: the K2 side PUBLISHES hit proxies; the contact/dispatch path is DOORBASH01's, unchanged (K2's
// own menu rebuilt for the target, its Bash entry run with INT04's target-scoped waiver, the INT04 hold).
//
// Why: DOORBASH01 contacts come only from JA brush entities (DOOR08 doors and COLL01 solid-PWK placeables). Most small
// bashable placeables (locked footlockers, containers, crates) have no PWK, so no JA collision and no contact. What:
// every refresh_ms (250, 4 Hz) while JA owns the player in Action mode with a melee weapon drawn, the bridge walks the
// player's server area object list (CSWSArea +0x194/+0x198, as module_snapshot_MOD01b_v002.h), keeps doors and
// placeables (server casts +0x18 / +0x48; everything else, creatures included, is skipped before any client read)
// within range_m (6 m), and asks the SAME native conditions K2's BuildActionMenu uses for the group-0 Bash entry (the
// fields DOORBASH01 reads).
//   placeable (0x842D40): +0x110 plot == 0, server area +0x2E4 == 0, +0x118 locked != 0 (+0x118 also gates the group-1
//     Security entry in the same function, so "locked" is corroborated).
//   door (0x87BEC0): server open state +0x31C == 0, not animating (+0x13C == 0), +0x10C locked, +0x104 not plot, area ok.
// The menu itself is NOT rebuilt here (that would move K2's focus every 250 ms): the authoritative check stays at
// contact time in DOORBASH01 handle (focus edge -> RefreshActionLists/BuildTargetMenu -> Bash entry or K2's refusal
// reason). Each eligible object gets an oriented box: the client model (CSWCObject::GetModel slot +0x98, selector -1 ->
// Gob) local bounds (Gob::GetBoundingBox 0x460040, slot +0xF0; cached per object per area), rotated by the server
// orientation +0xA0 (DOOR08: the Y axis of the Bearing quaternion), around the client position +0x24; no mesh -> a 0.8
// m fallback cube. Nearest first, at most max_proxies (12, hard cap 16). Objects that do not offer Bash are logged with
// K2's reason once per
// change ("BASH02 skip obj=... reason=not_locked|plot|area_no_bash|open|busy"); contacts on them (a stale proxy) are refused
// by DOORBASH01 with the same reasons. Game thread only, SEH-guarded, no engine pointer kept across frames (only ids).
// Low objects are raised to min_height_m (1.6 m) above their base: JKA slashes cross at ~1.2 m, a footlocker is 0.5 m
// tall. INI [kja]: bash_proxy (1), bash_proxy_range_dm (60), bash_proxy_refresh_ms (250), bash_proxy_max (12),
// bash_proxy_min_height_dm (16). r1: while K2 reports the player in combat (host.in_combat) only the SELECTED target
// (kja_target02) is published, so a swing at an enemy beside/behind a locked footlocker never bashes it; the model
// bounds cache is keyed by object id AND the Gob pointer it came from (value compare only, never dereferenced across
// frames): a reused object id with another model re-reads its bounds (fix 4).
#pragma once
#include "../../protocol/kja_bashproxy_BASH02_v001.h"
// Include AFTER the bridge's DOORBASH01 header: this file uses kja_doorbash::api (native offsets, GetServerArea), the
// kja_int03 natives and kja_doorbash_wire::melee_class from it.
#include <algorithm>
#include <cmath>
#include <cstring>

namespace kja_bash02 {
using kja_int03::Kind;
using kja_int03::field;
using kja_int03::vcast;
constexpr uint32_t none = kja_int03::none;
struct Config {
    bool enabled = true;       // [kja] bash_proxy
    float range_m = 6.f;       // [kja] bash_proxy_range_dm (60)
    uint32_t refresh_ms = 250; // [kja] bash_proxy_refresh_ms
    unsigned max_proxies = 12; // [kja] bash_proxy_max (1..16)
    float min_half_m = .1f;    // thin model sides are widened to 10 cm
    float min_height_m =
        1.6f; // [kja] bash_proxy_min_height_dm (16): low objects (footlockers) reach at least this high, because JKA's
              // slashes cross at ~1.2 m above the floor
};
enum class Skip : uint8_t {
    ok,
    not_object,
    creature,
    other_area,
    too_far,
    open,
    busy,
    not_locked,
    plot,
    area_no_bash,
    combat
};
inline const char* skip_name(Skip s) {
    static const char* n[] = {"ok",   "not_object", "creature", "other_area",   "far",   "open",
                              "busy", "not_locked", "plot",     "area_no_bash", "combat"};
    return unsigned(s) < sizeof(n) / sizeof(n[0]) ? n[unsigned(s)] : "?";
}
// K2 menu reasons worth a log line (the others are routine: far, creatures, triggers,...).
inline bool logged_reason(Skip s) {
    return s == Skip::open || s == Skip::busy || s == Skip::not_locked || s == Skip::plot || s == Skip::area_no_bash;
}
struct Candidate {
    uint32_t id = none;
    Kind kind = Kind::none;
    float dist = INFINITY;
    bool same_area = false, locked = false, plot = false, area_flag = false, open = false, busy = false;
    bool in_combat = false, selected = false;
}; // r1 fix 2: K2 reports the player in combat / this object is the selected target
// BuildActionMenu group 0 Bash conditions, named in DOORBASH01 decide order.
inline Skip eligible(const Candidate& c, const Config& cfg) {
    if (c.kind == Kind::creature) return Skip::creature;
    if (c.kind != Kind::door && c.kind != Kind::placeable) return Skip::not_object;
    if (!c.same_area) return Skip::other_area;
    if (!(c.dist <= cfg.range_m)) return Skip::too_far;
    if (c.kind == Kind::door) {
        if (c.open) return Skip::open;
        if (c.busy) return Skip::busy;
    }
    if (!c.locked) return Skip::not_locked;
    if (c.plot) return Skip::plot;
    if (c.area_flag) return Skip::area_no_bash;
    if (c.in_combat && !c.selected) return Skip::combat; // r1 fix 2: mid-fight only the selected target
    return Skip::ok;
}
inline unsigned cap(const Config& cfg) {
    return std::min<unsigned>(std::max<unsigned>(cfg.max_proxies, 1u), KJA_BASHPROXY_MAX);
}
// Performance bound: nearest first (id breaks ties), at most cap; the rest are counted as dropped.
inline void pick(kja_bashproxy* all, unsigned n, const Config& cfg, kja_bashproxy_k2& out) {
    std::sort(all, all + n, [](const kja_bashproxy& a, const kja_bashproxy& b) {
        return a.distance < b.distance || (a.distance == b.distance && a.object_id < b.object_id);
    });
    const unsigned kept = std::min(n, cap(cfg));
    out.count = kept;
    out.dropped = n - kept;
    for (unsigned i = 0; i < kept; ++i) out.proxies[i] = all[i];
    for (unsigned i = kept; i < KJA_BASHPROXY_MAX; ++i) out.proxies[i] = kja_bashproxy{};
}
// Same set and boxes (distance ignored): the generation only moves when JA has something new to test.
inline bool same_set(const kja_bashproxy_k2& a, const kja_bashproxy_k2& b) {
    if (a.count != b.count || a.area_id != b.area_id) return false;
    for (unsigned i = 0; i < a.count && i < KJA_BASHPROXY_MAX; ++i) {
        const auto& x = a.proxies[i];
        const auto& y = b.proxies[i];
        if (x.object_id != y.object_id || x.kind != y.kind || x.source != y.source ||
            std::memcmp(&x.center, &y.center, sizeof(x.center)) || std::memcmp(&x.half, &y.half, sizeof(x.half)) ||
            std::memcmp(x.axis_x, y.axis_x, sizeof(x.axis_x)))
            return false;
    }
    return true;
}

// native adapter ----
struct Api {
    using Area = uintptr_t(__thiscall*)(uintptr_t);
    using Model = uintptr_t(__thiscall*)(uintptr_t, char, int); // 0x7ED850 ends ret 8 (natives push 0, 0xff)
    using Bounds = void(__thiscall*)(uintptr_t, float*, float*);
    Area get_area = reinterpret_cast<Area>(0x5453c0); // server object -> CSWSArea (module_snapshot_MOD01b_v002.h)
    unsigned area_ids = 0x194, area_count = 0x198;    // CSWSArea object id list (X-sorted)
    unsigned slot_server_door = 0x18, slot_server_placeable = 0x48,
             server_orientation = 0xa0; // snapshot casts; +0xA0 = DOOR08 yaw source
    unsigned slot_client_model =
        0x98; // CSWCObject::GetModel(char,int) 0x7ED850 -> CSWCAnimBase slot +8 (Gob +0xB8 for -1)
    unsigned slot_gob_bounds = 0xf0; // Gob::GetBoundingBox 0x460040 (RebuildLocalBounds slot +0x1CC, then min/max)
};
inline Api api;
inline Config cfg;
inline void (*report)(const char*, ...) = nullptr;
#define BASH02_LOG(...)                                                                                                \
    do {                                                                                                               \
        if (::kja_bash02::report) ::kja_bash02::report(__VA_ARGS__);                                                   \
    } while (0)
struct Stats {
    unsigned publishes = 0, generations = 0, scans = 0, faults = 0, model = 0, fallback = 0, dropped = 0, combat = 0,
             rebounds = 0;
};
inline Stats stats;
inline kja_bashproxy_wire::Channel channel;
inline kja_bashproxy_k2 last{};
inline uint32_t producer = 0, generation = 0;
inline uint64_t next_ms = 0;
// Model bounds, once per object per area (static placeables; the whole Part tree is walked only on the first look).
struct Cached {
    uint32_t id = none;
    uintptr_t gob = 0;
    bool model = false;
    float mn[3]{}, mx[3]{};
}; // r1 fix 4: gob = identity check only
inline Cached cache[64];
inline unsigned cache_next = 0;
inline uint32_t cache_area = none;
// Last logged skip reason per object (logged on change only).
struct Noted {
    uint32_t id = none;
    Skip why = Skip::ok;
};
inline Noted noted[64];
inline unsigned noted_next = 0;
inline void reset_area(uint32_t area) {
    for (auto& c : cache) c = Cached{};
    for (auto& n : noted) n = Noted{};
    cache_next = noted_next = 0;
    cache_area = area;
}
inline void note(const Candidate& c, Skip why) {
    for (auto& n : noted)
        if (n.id == c.id) {
            if (n.why != why && (logged_reason(why) || logged_reason(n.why)))
                BASH02_LOG("BASH02 %s obj=%08x kind=%s reason=%s dist=%.2f", why == Skip::ok ? "offer" : "skip", c.id,
                           kja_int03::kind_name(c.kind), skip_name(why), double(c.dist));
            n.why = why;
            return;
        }
    noted[noted_next++ % 64] = {c.id, why};
    if (logged_reason(why))
        BASH02_LOG("BASH02 skip obj=%08x kind=%s reason=%s dist=%.2f", c.id, kja_int03::kind_name(c.kind),
                   skip_name(why), double(c.dist));
}
inline const Cached& bounds(uintptr_t obj, uint32_t id) {
    // GetModel is a cheap getter (Gob +0xB8); the bounds walk (the whole Part tree) runs only for a new (id, Gob) pair.
    const auto gob = reinterpret_cast<Api::Model>(field<uintptr_t>(field<uintptr_t>(obj, 0), api.slot_client_model))(
        obj, char(-1), 0);
    Cached* slot = nullptr;
    for (auto& c : cache)
        if (c.id == id) {
            if (c.gob == gob) return c;
            slot = &c;
            ++stats.rebounds;
            break;
        } // same id, another model: re-read
    Cached& c = slot ? *slot : cache[cache_next++ % 64];
    c = Cached{};
    c.id = id;
    c.gob = gob;
    if (gob) {
        reinterpret_cast<Api::Bounds>(field<uintptr_t>(field<uintptr_t>(gob, 0), api.slot_gob_bounds))(gob, c.mn, c.mx);
        c.model = true;
    }
    return c;
}
struct Scan {
    kja_bashproxy all[64];
    unsigned n = 0, considered = 0, combat = 0;
};
inline bool scan_inner(const kja_int03::Native& n, Scan& s, bool in_combat, uint32_t selected) {
    const auto area = api.get_area(n.player);
    if (!area) return false;
    const auto ids = field<uintptr_t>(area, api.area_ids);
    const int count = field<int>(area, api.area_count);
    if (count < 0 || count > 65536 || (count && !ids)) return false;
    float pc[3];
    if (!kja_int03::position(n.pc, pc)) return false;
    for (int i = 0; i < count && s.n < 64; ++i) {
        const uint32_t oid = field<uint32_t>(ids, unsigned(i) * 4);
        if (oid == n.pid) continue;
        const auto raw = kja_int03::api.server_object(n.srv, oid);
        if (!raw) continue;
        const auto sdoor = vcast(raw, api.slot_server_door);
        const auto splc = sdoor ? 0 : vcast(raw, api.slot_server_placeable);
        if (!sdoor && !splc) continue; // creatures, items, triggers, sounds...: never a proxy (no client read at all)
        const auto obj = kja_int03::client_object(n, oid);
        if (!obj) continue;
        Candidate c;
        c.id = oid;
        c.kind = kja_int03::kind_of(obj); // the real As* casts decide (a creature never passes)
        c.in_combat = in_combat;
        c.selected = selected != none && oid == selected;
        const auto so = vcast(raw, kja_int03::slot_server_object);
        c.same_area = so && field<uint32_t>(so, 0x90) == n.area;
        float p[3];
        if (!kja_int03::position(obj, p)) continue;
        const float dx = p[0] - pc[0], dy = p[1] - pc[1], dz = p[2] - pc[2];
        c.dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (!(c.dist <= cfg.range_m)) continue; // far: no further native read
        ++s.considered;
        const auto& A = kja_doorbash::api;
        if (c.kind == Kind::door) {
            const auto d = vcast(obj, kja_int03::slot_as_door);
            if (d) {
                c.locked = field<uint32_t>(d, A.door_locked) != 0;
                c.plot = field<uint32_t>(d, A.door_plot) != 0;
                c.busy = field<uint32_t>(d, A.door_busy) != 0;
            }
            c.open = sdoor && field<uint8_t>(sdoor, A.server_open) != 0;
        } else if (c.kind == Kind::placeable) {
            const auto pl = vcast(obj, kja_int03::slot_as_placeable);
            if (pl) {
                c.plot = field<uint32_t>(pl, A.plc_plot) != 0;
                c.locked = field<uint32_t>(pl, A.plc_locked) != 0;
            }
        }
        if (const auto ca = field<uintptr_t>(obj, A.client_area)) {
            const auto sa = A.server_area(ca);
            if (sa) c.area_flag = field<uint32_t>(sa, A.area_no_bash) != 0;
        }
        const Skip why = eligible(c, cfg);
        note(c, why);
        if (why == Skip::combat) ++s.combat;
        if (why != Skip::ok) continue;
        const kja_vec3 o3 = field<kja_vec3>(sdoor ? sdoor : splc, api.server_orientation);
        const float o[2] = {o3.x, o3.y};
        kja_bashproxy& b = s.all[s.n];
        b = kja_bashproxy{};
        b.object_id = oid;
        b.kind = c.kind == Kind::door ? KJA_DOORBASH_DOOR : KJA_DOORBASH_PLACEABLE;
        b.distance = c.dist;
        const Cached& m = bounds(obj, oid);
        if (!m.model || !kja_bashproxy_wire::from_bounds(p, o, m.mn, m.mx, cfg.min_half_m, b, cfg.min_height_m))
            kja_bashproxy_wire::fallback(p, o, b, cfg.min_height_m);
        if (!kja_bashproxy_wire::valid(b)) continue;
        ++s.n;
    }
    return true;
}
inline bool scan(const kja_int03::Native& n, Scan& s, bool in_combat, uint32_t selected) {
    __try {
        return scan_inner(n, s, in_combat, selected);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s.n = 0;
        return false;
    }
}
struct Frame {
    bool owner = false, scene = false, drawn = false;
    uint32_t right_class = 0;
    uint64_t now_ms = 0, qpc = 0;
    bool in_combat = false;
    uint32_t selected = none;
}; // r1 fix 2: bridge host.in_combat, kja_target02::selection.id
// Per bridge frame (game thread). Publishes at refresh_ms: the proxies while JKA owns the player with a melee weapon
// drawn, an empty set otherwise (JA tests nothing then); the qpc heartbeat keeps a live set fresh.
inline void frame(const Frame& f) {
    if (!cfg.enabled || f.now_ms < next_ms) return;
    next_ms = f.now_ms + cfg.refresh_ms;
    if (!channel.open(true, f.now_ms)) return;
    if (!producer) producer = (uint32_t(GetCurrentProcessId()) ^ uint32_t(f.qpc)) | 1u;
    kja_bashproxy_k2 out{};
    out.producer = producer;
    out.qpc = f.qpc;
    const bool want = f.owner && !f.scene && f.drawn && kja_doorbash_wire::melee_class(f.right_class);
    kja_int03::Native n;
    if (want && kja_int03::native_safe(n)) {
        if (n.area != cache_area) reset_area(n.area);
        out.area_id = n.area;
        out.player_id = n.pid;
        static Scan s;
        s = Scan{};
        ++stats.scans;
        if (scan(n, s, f.in_combat, f.selected)) {
            out.considered = s.considered;
            pick(s.all, s.n, cfg, out);
            stats.combat += s.combat;
        } else
            ++stats.faults;
    }
    if (!same_set(out, last)) {
        ++generation;
        ++stats.generations;
        stats.dropped += out.dropped;
        if (stats.generations <= 64 || stats.generations % 32 == 0) {
            char list[480]{};
            size_t used = 0;
            for (unsigned i = 0; i < out.count && used + 48 < sizeof list; ++i) {
                const auto& p = out.proxies[i];
                used += size_t(_snprintf_s(
                    list + used, sizeof list - used, _TRUNCATE, " %08x:%c:%s:%.2fm[%.2f,%.2f,%.2f]", p.object_id,
                    p.kind == KJA_DOORBASH_DOOR ? 'd' : 'p', p.source == KJA_BASHPROXY_MODEL ? "model" : "fallback",
                    double(p.distance), double(p.half.x * 2), double(p.half.y * 2), double(p.half.z * 2)));
            }
            BASH02_LOG("BASH02 proxies gen=%u n=%u considered=%u dropped=%u area=%08x combat=%d selected=%08x%s",
                       generation, out.count, out.considered, out.dropped, out.area_id, int(f.in_combat), f.selected,
                       list);
        }
        for (unsigned i = 0; i < out.count; ++i)
            ++(out.proxies[i].source == KJA_BASHPROXY_MODEL ? stats.model : stats.fallback);
    }
    out.generation = generation;
    if (channel.write(out)) ++stats.publishes;
    last = out;
}
inline void status() {
    BASH02_LOG(
        "BASH02 status enabled=%d range=%.1fm max=%u publishes=%u generations=%u scans=%u faults=%u model=%u fallback=%u dropped=%u combat_withheld=%u rebounds=%u mapping=%d",
        int(cfg.enabled), double(cfg.range_m), cap(cfg), stats.publishes, stats.generations, stats.scans, stats.faults,
        stats.model, stats.fallback, stats.dropped, stats.combat, stats.rebounds, int(channel.data != nullptr));
}
}

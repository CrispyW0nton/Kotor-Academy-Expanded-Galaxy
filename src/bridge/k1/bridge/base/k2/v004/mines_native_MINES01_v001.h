// Native adapter for the blaster-bolt mine detonation, the mine-hold rules and the INT03/INT04 mine hooks'
// configuration. Policy: mines_core_MINES01_v001.h. Game thread only; every native entry is SEH guarded; no engine
// pointer is kept across frames.
//
// Seams (read-only disassembly of the pristine image sha256 6a522e71..., re/seams_v001.txt, seams_v001b.txt,
// seams_v001c.txt; INT04/INTERACT01 record that code VAs equal the installed KPM image 306f3cf9...; every prologue is
// re-checked at configure).
//  - CServerExoApp::GetAreaByGameObjectID 0x51C120 / GetTriggerByGameObjectID 0x51C140: __thiscall(srv, id), RET 4 [M].
//  - CSWSArea trigger ids +0x130 (uint32*), count +0x134 (CSWSArea::CountPartyPlacedTraps 0x52E1C0) [M decomp].
//  - CSWSTrigger: +0x90 area, +0x94 position, +0x2E8/+0x2EC detected-by list, +0x2F4 IsTransition, +0x2F8 Faction,
//    +0x2FC IsTrap, +0x308 TrapDetected, +0x354 SetByPlayerParty (LoadTrigger 0x620250, matched struct
//    decomp/src/CSWSTrigger/K2-M-W291.cpp, cards/K2-P3-R036/struct_fields.tsv) [M].
//  - Player faction: creature +0x1198 stats -> +0x78 (IsObjectRelevantToViewer 0x63DD30, IsFocusCandidate 0x57BB90)
//    [M].
//  - CSWSObject::GetReputation 0x5E13C0: __thiscall(object, other_id, 0), RET 8 [M].
//  - The fire request, byte for byte AIActionDisarmMine's severe-failure tail 0x5B501B..0x5B50E4 [M disasm]: ev =
//    operator_new(0x34) 0x919723; CScriptEvent::CScriptEvent 0x5E1A60; *(uint16*)ev = 0xC;
//    CSWCCMessageData::SetObjectID 0x5E1C70 __thiscall(ev, 0, shooter) RET 8; aim = GetServerAIMaster 0x51C280;
//    AddEventDeltaTime 0x51E170 (aim, 0, 0, caller=shooter, object=mine, [0x99241C]=10, ev). Optional
//    (mines01_shoot_party=1 on a party-set mine): SetInteger 0x5E1BD0 __thiscall(ev, 0, 1) RET 8 -> FireOrDisarmTrap's
//    param_2 != 0 -> CanCreatureTriggerTrap skips its faction/reputation refusal (immunity and feats still apply).
#pragma once
#include "mines_core_MINES01_v001.h"
#include "interact_native_INT03_v001.h"
#include "../../protocol/kja_vfx_VFX01_v002.h"
#include <windows.h>
#include <cstring>

namespace kja_mines01 {
inline Config cfg;
inline void (*report)(const char*, ...) = nullptr;
#define MINES01_LOG(...)                                                                                               \
    do {                                                                                                               \
        if (::kja_mines01::report) ::kja_mines01::report(__VA_ARGS__);                                                 \
    } while (0)
inline DWORD game_thread = 0; // 0 = tests (no thread test)
inline bool on_game_thread() {
    return !game_thread || GetCurrentThreadId() == game_thread;
}

struct Api {
    using Lookup = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
    using EventCtor = uintptr_t(__thiscall*)(uintptr_t);
    using SetValue = void(__thiscall*)(uintptr_t, int, uint32_t);
    using AiMaster = uintptr_t(__thiscall*)(uintptr_t);
    using AddEvent = int(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uintptr_t);
    using New = uintptr_t(__cdecl*)(size_t);
    using Reputation = int(__thiscall*)(uintptr_t, uint32_t, int);
    Lookup area = reinterpret_cast<Lookup>(0x51c120);
    Lookup trigger = reinterpret_cast<Lookup>(0x51c140);
    EventCtor event_ctor = reinterpret_cast<EventCtor>(0x5e1a60);
    SetValue set_object = reinterpret_cast<SetValue>(0x5e1c70);
    SetValue set_integer = reinterpret_cast<SetValue>(0x5e1bd0);
    AiMaster ai_master = reinterpret_cast<AiMaster>(0x51c280);
    AddEvent add_event = reinterpret_cast<AddEvent>(0x51e170);
    New op_new = reinterpret_cast<New>(0x919723);
    Reputation reputation = reinterpret_cast<Reputation>(0x5e13c0);
    uintptr_t vm_global = 0xa1b4a8;
    uint32_t script_event = 10; // [0x99241C] = 10 [M]
    uint16_t fire_type =
        0xc; // the trigger's "entered" script event (EventHandler 0x61F170 case 0xC -> FireOrDisarmTrap)
};
inline Api api;
constexpr unsigned ar_triggers = 0x130, ar_trigger_count = 0x134;
constexpr unsigned tr_area = 0x90, tr_pos = 0x94, tr_detected_by = 0x2e8, tr_detected_count = 0x2ec,
                   tr_transition = 0x2f4, tr_faction = 0x2f8, tr_is_trap = 0x2fc, tr_detected = 0x308, tr_party = 0x354;
constexpr unsigned cr_stats = 0x1198, st_faction = 0x78;

// AddEventDeltaTime may carry THROWNATIVE02's JMP.
struct Sig {
    uintptr_t at;
    uint8_t n;
    uint8_t b[10];
};
constexpr Sig sigs[] = {
    {0x51c120, 10, {0x55, 0x8b, 0xec, 0x51, 0x89, 0x4d, 0xfc, 0x8b, 0x45, 0x08}}, // GetAreaByGameObjectID
    {0x51c140, 10, {0x55, 0x8b, 0xec, 0x51, 0x89, 0x4d, 0xfc, 0x8b, 0x45, 0x08}}, // GetTriggerByGameObjectID
    {0x5e1a60, 10, {0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x91, 0x3c, 0x95, 0x00}}, // CScriptEvent::CScriptEvent
    {0x5e1c70, 10, {0x55, 0x8b, 0xec, 0x51, 0x89, 0x4d, 0xfc, 0x8b, 0x45, 0xfc}}, // SetObjectID
    {0x5e1bd0, 10, {0x55, 0x8b, 0xec, 0x51, 0x89, 0x4d, 0xfc, 0x8b, 0x45, 0xfc}}, // SetInteger
    {0x51c280, 8, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x08, 0x89, 0x4d}},              // GetServerAIMaster
    {0x51e170, 6, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x24}},                          // AddEventDeltaTime
    {0x919723, 8, {0x8b, 0xff, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x0c}},              // operator_new
    {0x5e13c0, 9, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x4c, 0x89, 0x4d, 0xb4}},        // CSWSObject::GetReputation
    {0x87f2d0,
     9,
     {0x55, 0x8b, 0xec, 0x83, 0xec, 0x1c, 0x89, 0x4d,
      0xe4}}, // CSWCTrigger::OnDisableMineAction (classified by address)
    {0x87f330, 9, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x08, 0x89, 0x4d, 0xf8}}, // CSWCTrigger::OnRecoverMineAction
};
struct SigState {
    bool checked = false, ok = false;
    uintptr_t bad = 0;
};
inline SigState sig;
inline bool check_signatures(bool detour_ok) {
    sig = SigState{};
    sig.checked = true;
    __try {
        for (const auto& s : sigs) {
            const auto* p = reinterpret_cast<const uint8_t*>(s.at);
            if (!memcmp(p, s.b, s.n)) continue;
            if (s.at == 0x51e170 && detour_ok && p[0] == 0xe9) continue;
            sig.bad = s.at;
            return false;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        sig.bad = 1;
        return false;
    }
    sig.ok = true;
    return true;
}
inline bool vm_idle() {
    __try {
        const auto vm = *reinterpret_cast<uintptr_t*>(api.vm_global);
        if (!vm) return false;
        const auto in = *reinterpret_cast<uintptr_t*>(vm + 0x1c);
        if (!in) return false;
        return *reinterpret_cast<int*>(in + 0x28) == -1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
template <class T> inline T rd(uintptr_t p, unsigned o) {
    return *reinterpret_cast<T*>(p + o);
}

// state ----
struct Stats {
    unsigned events = 0, segments = 0, rejected[9]{}, skips[9]{}, hits = 0, posted = 0, post_faults = 0, expired = 0,
             rate_limited = 0, scans = 0, scan_faults = 0, gated = 0, sessions = 0, mines_seen = 0;
};
inline Stats stats;
inline Tracks tracks;
inline Queue queue;
inline Ledger ledger;
inline Pending pending;
inline Rate rate;
inline bool faulted = false;
inline unsigned faults = 0;
constexpr unsigned max_faults = 3;
inline bool bolts_on() {
    return cfg.enabled && cfg.bolts && sig.ok && !faulted;
}

// the VFX observer (inside VFX01's tick) ----
// Pure bookkeeping on our own arrays (no native reads): VFX01's tick SEH must never see a MINES01 fault.
inline void observe_inner(const kja_vfx_event& v, uint32_t player) {
    Event e;
    e.kind = v.kind;
    e.projectile = v.projectile;
    e.owner = v.owner;
    e.weapon_class = v.weapon_class;
    e.flags = v.flags;
    e.epoch = v.epoch;
    e.reserved2 = v.reserved2;
    e.pos[0] = v.position.x;
    e.pos[1] = v.position.y;
    e.pos[2] = v.position.z;
    e.end[0] = v.endpoint.x;
    e.end[1] = v.endpoint.y;
    e.end[2] = v.endpoint.z;
    ++stats.events;
    Segment s;
    Reject why;
    if (tracks.feed(e, player, s, why)) {
        if (queue.push(s))
            ++stats.segments;
        else
            ++stats.rejected[unsigned(Reject::full)];
    } else if (why != Reject::ok)
        ++stats.rejected[unsigned(why)];
}
inline void observe(const kja_vfx_event& v, uint32_t player, uint32_t /*epoch*/) {
    if (!bolts_on()) return;
    __try {
        observe_inner(v, player);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        queue.clear();
        ++faults;
        if (faults >= max_faults) faulted = true;
    }
}

// native reads ----
struct Scan {
    Facts f[64];
    int n = 0;
    unsigned total = 0;
};
inline uint32_t player_faction(uintptr_t player) {
    const auto st = rd<uintptr_t>(player, cr_stats);
    return st ? rd<uint32_t>(st, st_faction) : 0xffffffffu;
}
inline bool listed_in(uintptr_t trg, uint32_t pid) {
    const auto list = rd<uintptr_t>(trg, tr_detected_by);
    const int n = rd<int>(trg, tr_detected_count);
    if (n <= 0 || n > 256 || !list) return false;
    for (int i = 0; i < n; ++i)
        if (rd<uint32_t>(list, 4u * unsigned(i)) == pid) return true;
    return false;
}
// Every trap trigger of the player's area within range, with its detection facts (AIUpdate's rule). Bounded: 4096 ids,
// 64 facts. The reputation call runs only when the cheaper terms did not already decide.
inline bool scan_inner(const kja_int03::Native& n, Scan& s) {
    s.n = 0;
    s.total = 0;
    const auto area = api.area(n.srv, n.area);
    if (!area) return false;
    const auto ids = rd<uintptr_t>(area, ar_triggers);
    const int count = rd<int>(area, ar_trigger_count);
    if (count < 0 || count > 4096 || (!ids && count)) return false;
    float feet[3];
    for (unsigned k = 0; k < 3; ++k) feet[k] = rd<float>(n.player, 0x94 + 4 * k);
    const uint32_t faction = player_faction(n.player);
    for (int i = 0; i < count && s.n < 64; ++i) {
        const uint32_t id = rd<uint32_t>(ids, 4u * unsigned(i));
        const auto trg = api.trigger(n.srv, id);
        if (!trg) continue;
        ++s.total;
        Facts f;
        f.id = id;
        f.trap = rd<int>(trg, tr_is_trap) != 0;
        f.transition = rd<int>(trg, tr_transition) != 0;
        if (!f.trap || f.transition) continue;
        f.same_area = rd<uint32_t>(trg, tr_area) == n.area;
        for (unsigned k = 0; k < 3; ++k) f.pos[k] = rd<float>(trg, tr_pos + 4 * k);
        if (!finite3(f.pos)) continue;
        const float dx = f.pos[0] - feet[0], dy = f.pos[1] - feet[1], dz = f.pos[2] - feet[2];
        f.dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (!(f.dist <= cfg.range_m)) continue;
        f.detected_flag = rd<int>(trg, tr_detected) != 0;
        f.same_faction = rd<uint32_t>(trg, tr_faction) == faction;
        f.listed = listed_in(trg, n.pid);
        f.party = rd<int>(trg, tr_party) != 0;
        if (!f.detected_flag && !f.same_faction && !f.listed) {
            f.reputation = api.reputation(trg, n.pid, 0);
            f.rep_known = true;
        }
        s.f[s.n++] = f;
    }
    return true;
}
inline bool los_inner(const kja_int03::Native& n, uint32_t id) {
    const auto obj = kja_int03::client_object(n, id); // replicated only when detected (IsObjectRelevantToViewer)
    return obj && kja_int03::visible(n, obj);
}
inline bool los_safe(const kja_int03::Native& n, uint32_t id) {
    __try {
        return los_inner(n, id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct Posted {
    bool ok = false;
    int add = 0;
    bool waived = false;
};
// The fire request. Returns false on a fault (the caller counts it); a null AI master leaks 0x34 bytes, never
// double-frees.
inline bool post(const kja_int03::Native& n, uint32_t mine, bool waive, Posted& p) {
    p = Posted{};
    __try {
        const uintptr_t ev = api.op_new(0x34);
        if (!ev) return true;
        const uintptr_t e0 = api.event_ctor(ev), e = e0 ? e0 : ev;
        *reinterpret_cast<uint16_t*>(e) = api.fire_type;
        api.set_object(e, 0, n.pid);
        if (waive) {
            api.set_integer(e, 0, 1);
            p.waived = true;
        }
        const uintptr_t aim = api.ai_master(n.srv);
        if (!aim) return true;
        p.add = api.add_event(aim, 0, 0, n.pid, mine & 0x7fffffffu, api.script_event, e);
        p.ok = true;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// per-frame driver ----
struct Frame {
    bool live = false; // VFX01 active this frame (Live, Action, JA owns, no script block): bolts can fly
    bool paused = false, scene = false;
    uint32_t epoch = 0; // VFX01 request epoch
    uint64_t now = 0;   // GetTickCount64
};
inline Scan scan_scratch;
inline void fault(const char* where) {
    ++faults;
    queue.clear();
    pending.clear();
    MINES01_LOG("MINES01 fault where=%s count=%u max=%u%s", where, faults, max_faults,
                faults >= max_faults ? " -> MINES01 bolts off (Disarm/Recover unaffected)" : "");
    if (faults >= max_faults) faulted = true;
}
inline void qualify(const kja_int03::Native& n, const Frame& f) {
    if (!queue.n) return;
    Scan& S = scan_scratch;
    ++stats.scans;
    if (!scan_inner(n, S)) {
        ++stats.scan_faults;
        queue.clear();
        return;
    }
    stats.mines_seen = unsigned(S.n);
    uint32_t spent[Queue::capacity];
    int ns = 0;
    for (int qi = 0; qi < queue.n; ++qi) {
        const Segment& s = queue.s[qi];
        bool skip = false;
        for (int k = 0; k < ns; ++k) skip = skip || spent[k] == s.projectile;
        if (skip) continue;
        const Hit h = first_hit(s, S.f, S.n, ledger, cfg, [&](int i) { return los_safe(n, S.f[i].id); }, stats.skips);
        if (h.index < 0) continue;
        const Facts& m = S.f[h.index];
        ledger.add(m.id);
        tracks.spend(s.projectile);
        spent[ns++] = s.projectile;
        ++stats.hits;
        Request q;
        q.mine = m.id;
        q.projectile = s.projectile;
        q.since = f.now;
        q.party = m.party;
        q.t = h.t;
        if (!pending.push(q)) MINES01_LOG("MINES01 refuse reason=pending_full mine=%08x bolt=%u", m.id, s.projectile);
        MINES01_LOG(
            "MINES01 hit mine=%08x bolt=%u t=%.2f dist=%.2f party=%d listed=%d flag=%d faction=%d rep=%d last=%d", m.id,
            s.projectile, double(h.t), double(m.dist), int(m.party), int(m.listed), int(m.detected_flag),
            int(m.same_faction), m.rep_known ? m.reputation : -1, int(s.last));
    }
    queue.clear();
}
inline void flush(const kja_int03::Native& n, const Frame& f) {
    const unsigned before = pending.expired;
    pending.expire(f.now, cfg.pending_ms);
    if (pending.expired != before) {
        stats.expired += pending.expired - before;
        MINES01_LOG("MINES01 refuse reason=expired count=%u", pending.expired - before);
    }
    while (pending.n) {
        if (!vm_idle()) return; // retried next frame (bounded by pending_ms)
        if (!rate.take(f.now, cfg.rate_per_s)) {
            ++stats.rate_limited;
            return;
        }
        const Request q = pending.r[0];
        pending.pop_front();
        Posted p;
        const bool ok = post(n, q.mine, q.party && cfg.shoot_party, p);
        if (!ok) {
            ++stats.post_faults;
            fault("post");
            return;
        }
        if (p.ok) ++stats.posted;
        MINES01_LOG(
            "MINES01 detonate mine=%08x bolt=%u by=%08x event=0x%x/%u waived=%d posted=%d add=%d (K2 decides: CanCreatureTriggerTrap, "
            "key, OnTrapTriggered + trap script)",
            q.mine, q.projectile, n.pid, unsigned(api.fire_type), api.script_event, int(p.waived), int(p.ok), p.add);
    }
}
inline void frame_inner(const Frame& f) {
    kja_int03::Native n;
    if (!kja_int03::native(n)) {
        queue.clear();
        return;
    }
    if (ledger.session(f.epoch, n.area)) {
        ++stats.sessions;
        pending.clear();
    }
    qualify(n, f);
    flush(n, f);
}
inline void frame(const Frame& f) {
    if (!bolts_on()) {
        queue.clear();
        pending.clear();
        return;
    }
    if (!f.live || f.paused || f.scene || !on_game_thread()) {
        if (queue.n || pending.n) ++stats.gated;
        queue.clear();
        if (!f.live)
            pending.clear();
        else
            pending.expire(f.now, cfg.pending_ms);
        return;
    }
    __try {
        frame_inner(f);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault("frame");
    }
}

// the INT04 hold hook ----
inline kja_int04::HoldConfig mine_hold;
inline const kja_int04::HoldConfig* hold_for(kja_int04::Cls c, const kja_int04::HoldConfig& base) {
    if (!cfg.enabled || !cfg.interact || c != kja_int04::Cls::mine) return nullptr;
    mine_hold = hold_for_mine(base, cfg);
    return &mine_hold;
}

inline void status() {
    MINES01_LOG(
        "MINES01 status enabled=%d interact=%d bolts=%d sig=%s faulted=%d events=%u segments=%u hits=%u posted=%u expired=%u "
        "rate_limited=%u gated=%u scans=%u mines=%u sessions=%u ledger=%d rej[owner=%u npc=%u weapon=%u untracked=%u spent=%u full=%u] "
        "skip[undetected=%u party=%u done=%u los=%u range=%u] evicted=%u queue_dropped=%u pending_dropped=%u",
        int(cfg.enabled), int(cfg.interact), int(cfg.bolts),
        sig.ok        ? "ok"
        : sig.checked ? "mismatch"
                      : "unchecked",
        int(faulted), stats.events, stats.segments, stats.hits, stats.posted, stats.expired, stats.rate_limited,
        stats.gated, stats.scans, stats.mines_seen, stats.sessions, ledger.n, stats.rejected[1], stats.rejected[2],
        stats.rejected[3], stats.rejected[5], stats.rejected[6], stats.rejected[8],
        stats.skips[unsigned(Skip::undetected)], stats.skips[unsigned(Skip::party)], stats.skips[unsigned(Skip::done)],
        stats.skips[unsigned(Skip::los)], stats.skips[unsigned(Skip::range)], tracks.evicted, queue.dropped,
        pending.dropped);
}
}

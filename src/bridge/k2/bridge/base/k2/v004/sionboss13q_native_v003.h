#pragma once
#include "sionboss13q_policy_v002.h"
#include "enemy_scale_native_SCALEALL01_v001.h"
#include <algorithm>
// Included after SCALEALL01 in the exact-EXE-gated bridge root; game thread only.
namespace kja_sion13q_native {
namespace q = kja_sion13q;
namespace tn = kja_testkit_native;
namespace en = kja_enemy_native;
struct Entry {
    uint32_t id = 0, area = 0, generation = 0;
    uintptr_t identity = 0;
    bool powers = false;
    q::Observation observation{};
    uint64_t busy_ms = 0;
};
inline Entry entries[32]{};
inline uint32_t host_epoch = 0, area = 0;
inline uint64_t last_ms = 0;
inline bool faulted = false, capacity_logged = false;
inline bool get(uint32_t id, int index, int& value, bool boolean = true) {
    tn::Vm v{};
    if (tn::open(v) != tn::Open::ok) return false;
    const int depth = tn::depth(v);
    bool ok = false;
    __try {
        ok = tn::push_int(v, index) && tn::push_object(v, id) && tn::run(v, boolean ? 679 : 681, 2) >= 0 &&
             reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &value) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        faulted = true;
    }
    tn::restore(v, depth);
    return ok;
}
inline bool set(uint32_t id, int index, int value, bool boolean = true) {
    tn::Vm v{};
    if (tn::open(v) != tn::Open::ok) return false;
    const int depth = tn::depth(v);
    bool ok = false;
    __try {
        ok = tn::push_int(v, value) && tn::push_int(v, index) && tn::push_object(v, id) &&
             tn::run(v, boolean ? 680 : 682, 3) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        faulted = true;
    }
    tn::restore(v, depth);
    int actual = -1;
    return ok && get(id, index, actual, boolean) && (boolean ? (actual != 0) == (value != 0) : actual == value);
}
inline bool script(uint32_t id, const char* name) {
    tn::Vm v{};
    if (tn::open(v) != tn::Open::ok) return false;
    const int depth = tn::depth(v);
    bool ok = false;
    tn::ExoStr ref{const_cast<char*>(name), uint32_t(std::strlen(name))};
    __try {
        reinterpret_cast<int(__thiscall*)(uintptr_t, tn::ExoStr*, unsigned, int)>(0x6fd8d0)(v.vm, &ref, id, 1);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
    tn::restore(v, depth);
    return ok;
}
inline bool body(uint32_t id, uintptr_t c) {
    char model[33]{};
    return c && kja_dm01_k2::appearance_row(c) == 458 && kja_dm01_k2::model_of(c, model) &&
           !_stricmp(model, "n_darthsion");
}
inline Entry* find(uint32_t id) {
    for (auto& e : entries)
        if (e.id == id) return &e;
    return nullptr;
}
inline bool scoped(uint32_t id) {
    if (faulted || !q::cfg.enabled) return false;
    const auto* e = find(id);
    const auto c = en::creature(id);
    en::Facts f{};
    return e && c == e->identity && body(id, c) && en::facts(id, f, false) && f.area == e->area;
}
inline void health(Entry& e, uint32_t player) {
    if (!q::cfg.health || !kja_scaleall::native_ok || kja_scaleall::faulted) return;
    int done = 0;
    if (!get(e.id, q::hp_num, done, false) || done) return;
    kja_scaleall::Raw r{};
    if (!kja_scaleall::read_raw(e.identity, e.id, r) || r.cur <= 0 || r.max <= 0 || r.max > 32767) return;
    const int level = std::max(1, en::level_of(player));
    const unsigned lives = q::cfg.revival ? q::cfg.rises + 1 : 1;
    const int budget = kja_scaleall::cap(kja_scaleall::Boss, level);
    const int target = std::max((budget + int(lives) - 1) / int(lives), r.max - r.e4 + 1);
    if (target < 1 || target > 32767) return;
    kja_scaleall::Plan p{};
    p.e4 = target - (r.max - r.e4);
    p.max = target;
    p.cur = std::max(1, int((static_cast<long long>(r.cur) * target + r.max - 1) / r.max));
    p.cur = std::min(p.cur, target);
    // Preserve a reached plot floor: a low-HP adoption must still start revival.
    if (r.cur == 1) p.cur = 1;
    const int result = kja_scaleall::write_raw(e.identity, r, p);
    if (result) {
        faulted = true;
        if (q::diag) q::diag("SIONBOSS13Q hp_fault id=%08x result=%d latched=1", e.id, result);
        return;
    }
    if (!set(e.id, q::hp_num, 1, false)) return;
    if (q::diag)
        q::diag(
            "SIONBOSS13Q hp id=%08x hp=%d/%d->%d/%d level=%d budget=%d lives=%u rule=SCALEALL01_boss_budget con_floor=%d",
            e.id, r.cur, r.max, p.cur, p.max, level, budget, lives, r.max - r.e4 + 1);
}
inline bool enroll(uint32_t id, uint32_t generation, bool explicit_spawn, const char* module, uint32_t player) {
    if (!q::cfg.enabled || faulted) return false;
    const auto c = en::creature(id);
    en::Facts f{};
    if (!body(id, c) || !en::facts(id, f, false) || f.hp <= 0) return false;
    if (auto* old = find(id)) {
        if (old->identity == c && old->area == f.area &&
            (!generation || !old->generation || old->generation == generation)) {
            if (generation) old->generation = generation;
            health(*old, player);
            return true;
        }
        *old = {};
    }
    int opted = 0, marked = 0, signature = 0;
    if (!get(id, 62, opted) || !get(id, q::test_flag, marked) || !get(id, 23, signature, false)) return false;
    char tag[32]{};
    kja_companion_native::tag(id, tag);
    const bool arena = module && (!_stricmp(module, "plcaa") || !_stricmp(module, "kja_foundry")) &&
                       !_stricmp(tag, "KJA_AT_OWNED") && opted;
    // Saved marker is issued only by this bridge after an exact test enrollment.
    const bool saved = marked && signature == 101;
    if (!explicit_spawn && !arena && !saved) return false;
    Entry* use = nullptr;
    for (auto& e : entries)
        if (!e.id) {
            use = &e;
            break;
        }
    if (!use) {
        if (!capacity_logged && q::diag) q::diag("SIONBOSS13Q enroll_refused reason=ledger_full capacity=32");
        capacity_logged = true;
        return false;
    }
    if (!set(id, q::test_flag, 1)) return false;
    if (q::cfg.revival) {
        if (!saved) {
            int faction = 1;
            tn::Vm v{};
            if (tn::open(v) != tn::Open::ok) return false;
            // GetStandardFaction 713, reused by CONSOLEFIX3, preserves the spawn's side.
            const int depth = tn::depth(v);
            bool ok = false;
            __try {
                ok = tn::push_object(v, id) && tn::run(v, 713, 1) >= 0 &&
                     reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &faction) != 0;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                faulted = true;
            }
            tn::restore(v, depth);
            if (!ok || faction < 0 || faction > 23) return false;
            if (!set(id, q::count_num, 0, false) || !set(id, q::token_num, 0, false) ||
                !set(id, q::limit_num, int(q::cfg.rises), false) || !set(id, q::faction_num, faction, false))
                return false;
        }
        if (!set(id, q::revival_flag, 1) || !script(id, "kjsq_arm01")) return false;
    }
    if (!set(id, 23, 101, false)) return false;
    *use = {};
    use->id = id;
    use->identity = c;
    use->area = f.area;
    use->generation = generation;
    health(*use, player);
    if (q::diag)
        q::diag(
            "SIONBOSS13Q enroll id=%08x gen=%u area=%08x scope=%s model=n_darthsion binding=WOOKIEE01_sion saber=%d revival=%d",
            id, generation, f.area,
            explicit_spawn ? "console_spawn"
            : saved        ? "saved_test_marker"
                           : "arena_opted",
            int(q::cfg.saber), int(q::cfg.revival));
    return true;
}
inline kja_sion01::Floor inspect(uint32_t id, int hp, const char*, bool& handled) {
    handled = q::cfg.revival && scoped(id);
    if (!handled || hp <= 0) return kja_sion01::Floor::none;
    int enabled = 0, busy = 0, count = 0, limit = 0;
    if (!get(id, q::revival_flag, enabled) || !enabled || !get(id, 63, busy) || !get(id, q::count_num, count, false) ||
        !get(id, q::limit_num, limit, false))
        return kja_sion01::Floor::reviving;
    if (busy) return kja_sion01::Floor::reviving;
    return hp == 1 && count < limit ? kja_sion01::Floor::start : kja_sion01::Floor::none;
}
inline bool revive(uint32_t id) {
    if (!scoped(id) || !q::cfg.revival) return false;
    const bool sent = script(id, "kjsq_rev01");
    int busy = 0;
    const bool begun = sent && get(id, 63, busy) && busy;
    if (begun)
        kja_rageanim::watch_npc(id);
    else if (q::diag)
        q::diag("SIONBOSS13Q dispatch_failed id=%08x script=kjsq_rev01 busy=%d", id, busy);
    return begun;
}
inline void configure(const wchar_t* ini, void (*log)(const char*, ...)) {
    q::diag = log;
    q::cfg.enabled = GetPrivateProfileIntW(L"kja", L"sionboss13q", 1, ini) != 0;
    q::cfg.saber = GetPrivateProfileIntW(L"kja", L"sionboss13q_saber", 1, ini) != 0;
    q::cfg.revival = GetPrivateProfileIntW(L"kja", L"sionboss13q_revival", 1, ini) != 0;
    q::cfg.health = GetPrivateProfileIntW(L"kja", L"sionboss13q_health", 1, ini) != 0;
    q::cfg.rises = std::clamp(GetPrivateProfileIntW(L"kja", L"sionboss13q_revivals", 2, ini), 1u, 5u);
    q::scope = scoped;
    q::floor_hook = inspect;
    q::revive_hook = revive;
    if (log)
        log("SIONBOSS13Q config enabled=%d saber=%d revival=%d health=%d revivals=%u campaign=unchanged rolls=K2",
            int(q::cfg.enabled), int(q::cfg.saber), int(q::cfg.revival), int(q::cfg.health), q::cfg.rises);
}
inline void frame(const kja_enemy::FrameIn& in, const kja_cb_k2& cb, const char* module) {
    const uint64_t now = GetTickCount64();
    const uint64_t dt = last_ms && now >= last_ms ? std::min<uint64_t>(now - last_ms, 250) : 0;
    last_ms = now;
    if (in.loading || area != cb.area_id || host_epoch != cb.host_epoch) {
        for (auto& e : entries) e = {};
        area = cb.area_id;
        host_epoch = cb.host_epoch;
    }
    if (!q::cfg.enabled || faulted || !kja_enemy::runtime.live() || in.loading || in.paused || in.gui || in.scripted ||
        !in.focus || !in.requested || !in.action)
        return;
    for (uint32_t k = 0; k < std::min(cb.entity_count, uint32_t(KJA_CB_ENTITIES)); ++k) {
        const auto& e = cb.entities[k];
        if (e.object_id != cb.player_id && e.hp > 0) enroll(e.object_id, e.generation, false, module, cb.player_id);
    }
    for (auto& e : entries) {
        if (!e.id) continue;
        const auto c = en::creature(e.id);
        en::Facts f{};
        if (!c || c != e.identity || !en::facts(e.id, f, false) || f.area != e.area) {
            e = {};
            continue;
        }
        if (q::cfg.saber && !e.powers) {
            static const uint32_t powers[] = {4, 8, 15, 159, 160, 32, 161, 49};
            bool ready = true;
            for (auto p : powers) ready = ready && en::knows_spell(e.id, p);
            if (!ready) script(e.id, "kjsq_pow01");
            ready = true;
            for (auto p : powers) ready = ready && en::knows_spell(e.id, p);
            e.powers = ready;
            if (ready && q::diag)
                q::diag(
                    "SIONBOSS13Q powers id=%08x donor=903mal_n_darthsion002 known=4,8,15,159,160,32,161,49 effects=K2",
                    e.id);
        }
        int busy = 0, count = 0, limit = 0;
        if (!q::cfg.revival || !get(e.id, 63, busy) || !get(e.id, q::count_num, count, false) ||
            !get(e.id, q::limit_num, limit, false))
            continue;
        const auto event = e.observation.step(busy != 0, f.hp, f.max_hp, count);
        if (event != q::Event::none && q::diag) {
            const char* what = event == q::Event::start    ? "revival_start"
                               : event == q::Event::heal   ? "revival_heal"
                               : event == q::Event::resume ? "revival_resume"
                                                           : "defeat";
            q::diag("SIONBOSS13Q %s id=%08x rise=%d/%d hp=%d/%d busy=%d final_life=%d", what, e.id, count, limit, f.hp,
                    f.max_hp, busy, int(count >= limit && !busy));
        }
        if (busy) {
            e.busy_ms += dt;
            if (e.busy_ms >= 8000) {
                const bool sent = script(e.id, "kjsq_rec01");
                e.busy_ms = 0;
                if (q::diag)
                    q::diag("SIONBOSS13Q revival_recover id=%08x sent=%d reason=8s_active_watchdog", e.id, int(sent));
            }
            // OnDamaged may have dispatched the queue before the native floor hook ran.
            if (event == q::Event::start) kja_rageanim::watch_npc(e.id);
        } else
            e.busy_ms = 0;
    }
}
inline void track_spawn(uint32_t id, uint32_t player, const char* module) {
    enroll(id, 0, true, module, player);
}
}

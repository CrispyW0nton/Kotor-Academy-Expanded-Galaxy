#pragma once
// One enemy-scaling rule for the whole game in JKA mode.
//
// Cause. K2's autobalance multiplies a creature's base HP by an INTEGER step of the player's level when it first
// spawns: E4 = base * (1 + int(VPMult * (max(PCL-1,1) - 1))) CSWSCreature::ScaleVitalityToPlayerLevel 0x0058bce0
// (Set_1-3 VPMult 0.65: x9 at level 15, x19 at level 30). K2's own attack count grows with level so native K2 keeps
// pace; in JKA mode one landed swing = one K2 attack, and the landed saber hit stays 13-16 damage (13n: 16.1 at level
// 15, 58 hits). So every K2-scaled creature takes about k times more landed hits than its template does (13n arena: 120
// -> 1080 HP). Rule (JKA mode only: it runs on ENEMY01-owned hostiles, i.e. only while the JA takeover owns them). Band
// hits by player level L = the PCL K2 recorded at spawn (creature +0x251, saved as "PCLevelAtSpawn"): standard H(L) = 9
// at L1 -> 12 at L15 -> 15 at the level cap (50); player hit D(L) = 13.5 at L1 -> 16.1 at L15 and after. Cap = H(L) *
// D(L) * {minion 60, standard 100, elite 175, boss 300} %. Rank = ENEMYAI08B boss inventory (module/tag/appearance) ->
// boss; tag override list; else the band that holds the template's OWN level-1 HP (base <= minion cap(1) -> minion, <=
// standard cap(1) -> standard, <= elite cap(1) -> elite, else boss); a Jedi/Sith class lifts minion to standard. New
// max = max(min(K2 max, cap), template base, Con part + 1). Only lowers; never below the template's base HP. Scope.
// Only creatures K2 scaled: MultiplierSet (+0x250) != 0, k > 1 and E4 an exact multiple of k (a script or TOUGH01
// changed pool, or one this rule already clamped, is never touched again: the clamped E4 is made a non-multiple of k).
// MultiplierSet 0 (arena difficulty Gentle/Fixed/Hard, plot-fixed HP, SOULS) is never touched. ECHANI01 duels and skip
// families are untouched. Min1HP stays set (the plot floor and its scripts keep working; they are reached in fewer
// hits). Current HP keeps its fraction. K2 still rolls every attack, save and damage; only the HP pool (and nothing
// else) is written, once per creature. Natives (all retail MATCH, pinned below): +0x250 MultiplierSet byte
// (ScaleVitality 0x58bd0b movzx ecx,[eax+250h]), +0x251 PCL at spawn (0x58bda5 mov [edx+251h],al; saved
// "PCLevelAtSpawn" decompiled_0005.c:74233), +0xE4 base HP, vtable+0x98 GetMaxHitPoints 0x57e8c0 (= E4 + (Con + feat) *
// level), 0x54a610 SetCurrentHitPoints (Min1HP-aware, as TOUGH01). Included after ENEMYAI08B by the x86 native root;
// game thread only; no detour, no retained pointer.
#include <cstdlib>
#include <cstring>
#include <cmath>
namespace kja_scaleall {
enum Rank { Minion, Standard, Elite, Boss };
inline const char* rank_name(int r) {
    static const char* n[] = {"minion", "standard", "elite", "boss"};
    return r >= 0 && r < 4 ? n[r] : "?";
}
struct RankTag {
    char tag[32]{};
    int rank = Standard;
};
struct Config {
    bool enabled = true, min1hp = true;
    int dmg_l1 = 135, dmg_l15 = 161;                                  // x10: the player's landed saber hit in JKA mode
    int hits_l1 = 90, hits_l15 = 120, hits_cap = 150, cap_level = 50; // x10: standard band hits
    int pct[4]{60, 100, 175, 300};
    float vp[10]{0.f,  .65f, .65f, .65f, .70f,
                 .80f, .65f, .65f, .65f, .70f}; // Override autobalance.2da VPMult rows 0-9 (Set_1-5, Ally_Set_1-4)
    char skip_families[128]{"echani"};
    RankTag tags[16]{};
    int ntags = 0;
};
inline Config cfg{};
inline void (*slog)(const char*, ...) = nullptr;
inline bool native_ok = false, faulted = false;
inline uint32_t area = 0xffffffffu, host = 0;
struct Seen {
    uint32_t id = 0, epoch = 0;
};
inline Seen seen[128]{};
inline int seen_next = 0;
inline uint32_t wait[16]{};
inline int wait_next = 0;
inline uint32_t applied = 0, kept = 0, skipped = 0;
inline bool qualify() {
    __try {
        return !memcmp(reinterpret_cast<const void*>(0x58bd0b), "\x0f\xb6\x88\x50\x02\x00\x00", 7) &&
               !memcmp(reinterpret_cast<const void*>(0x58bda5), "\x88\x82\x51\x02\x00\x00", 6) &&
               !memcmp(reinterpret_cast<const void*>(0x5413c0), "\x55\x8b\xec\x51\x89\x4d\xfc\x83", 8) &&
               !memcmp(reinterpret_cast<const void*>(0x57e8c0), "\x55\x8b\xec\x81\xec\x94\x00\x00", 8) &&
               !memcmp(reinterpret_cast<const void*>(0x54a610), "\x55\x8b\xec\x83\xec\x08\x89\x4d", 8);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// the rule (pure; mirrored by tools/scale_table_v004.py in the feature folder) ----
inline double player_hit(int l) {
    const int s = l < 1 ? 0 : l - 1 > 14 ? 14 : l - 1;
    return (cfg.dmg_l1 + (cfg.dmg_l15 - cfg.dmg_l1) * s / 14.0) / 10.0;
}
inline double band_hits(int l) {
    const int a = l < 1 ? 0 : l - 1 > 14 ? 14 : l - 1;
    const int span = cfg.cap_level > 15 ? cfg.cap_level - 15 : 1;
    const int b = l <= 15 ? 0 : l - 15 > span ? span : l - 15;
    return (cfg.hits_l1 + (cfg.hits_l15 - cfg.hits_l1) * a / 14.0 + (cfg.hits_cap - cfg.hits_l15) * double(b) / span) /
           10.0;
}
inline int cap(int rank, int l) {
    return int(std::floor(band_hits(l) * player_hit(l) * cfg.pct[rank] / 100.0 + .5));
}
inline int
k_of(int set,
     int pcl) { // K2: 1 + _ftol(float VPMult * (max(PCL-1,1)-1)) (x87 product of a float and an int == double product)
    if (set <= 0 || set > 9) return 1;
    const int n = (pcl - 1 < 1 ? 1 : pcl - 1) - 1;
    return 1 + int(double(cfg.vp[set]) * double(n));
}
inline int base_rank(int base, bool jedi) {
    int r = base <= cap(Minion, 1)     ? Minion
            : base <= cap(Standard, 1) ? Standard
            : base <= cap(Elite, 1)    ? Elite
                                       : Boss;
    if (r == Minion && jedi) r = Standard;
    return r;
}
struct Plan {
    bool change = false;
    int e4 = 0, max = 0, cur = 0;
};
// e4/max/cur live; base = template HP (e4/k); returns the clamped pool or change=false.
inline Plan plan(int rank, int pcl, int k, int e4, int base, int max, int cur) {
    Plan p{};
    if (k <= 1 || e4 <= 0 || max <= 0 || cur < 0 || max > 32767) return p;
    const int con = max - e4;
    int target = cap(rank, pcl);
    if (target < base) target = base;
    if (target < con + 1) target = con + 1;
    if (target >= max) return p;
    int ne = target - con;
    if (ne < 1) ne = 1;
    if (ne % k == 0)
        ne = ne > 1 ? ne - 1 : ne; // a clamped pool is never an exact multiple again (no compounding across saves)
    p.e4 = ne;
    p.max = ne + con;
    if (p.max < 1) return Plan{};
    long long c = (long long)cur * p.max + max - 1;
    p.cur = int(c / max);
    if (p.cur > p.max) p.cur = p.max;
    if (cur > 0 && p.cur < 1) p.cur = 1;
    p.change = p.e4 != e4;
    return p;
}
// config ----
inline int ini_int(const wchar_t* ini, const wchar_t* key, int def, int lo, int hi) {
    const int n = int(GetPrivateProfileIntW(L"kja", key, def, ini));
    return n < lo || n > hi ? def : n;
}
inline bool family_skipped(const char* fam) {
    if (!fam || !*fam) return false;
    const char* s = cfg.skip_families;
    const size_t n = strlen(fam);
    while (*s) {
        while (*s == ',' || *s == ' ') ++s;
        const char* e = s;
        while (*e && *e != ',') ++e;
        if (size_t(e - s) == n && _strnicmp(s, fam, n) == 0) return true;
        s = e;
    }
    return false;
}
inline void configure(const wchar_t* ini, void (*log)(const char*, ...)) {
    slog = log;
    cfg = Config{};
    faulted = false;
    applied = kept = skipped = 0;
    area = 0xffffffffu;
    host = 0;
    for (auto& s : seen) s = {};
    cfg.enabled = GetPrivateProfileIntW(L"kja", L"scaleall01", 1, ini) != 0;
    cfg.min1hp = GetPrivateProfileIntW(L"kja", L"scaleall01_min1hp", 1, ini) != 0;
    cfg.dmg_l1 = ini_int(ini, L"scaleall01_hit_l1_x10", 135, 50, 400);
    cfg.dmg_l15 = ini_int(ini, L"scaleall01_hit_l15_x10", 161, 50, 400);
    cfg.hits_l1 = ini_int(ini, L"scaleall01_hits_l1_x10", 90, 10, 400);
    cfg.hits_l15 = ini_int(ini, L"scaleall01_hits_l15_x10", 120, 10, 400);
    cfg.hits_cap = ini_int(ini, L"scaleall01_hits_cap_x10", 150, 10, 400);
    cfg.cap_level = ini_int(ini, L"scaleall01_cap_level", 50, 16, 99);
    cfg.pct[Minion] = ini_int(ini, L"scaleall01_minion_pct", 60, 10, 1000);
    cfg.pct[Standard] = ini_int(ini, L"scaleall01_standard_pct", 100, 10, 1000);
    cfg.pct[Elite] = ini_int(ini, L"scaleall01_elite_pct", 175, 10, 1000);
    cfg.pct[Boss] = ini_int(ini, L"scaleall01_boss_pct", 300, 10, 1000);
    wchar_t w[512]{};
    char a[512]{};
    if (GetPrivateProfileStringW(L"kja", L"scaleall01_vpmult", L"", w, 512, ini) && w[0]) {
        WideCharToMultiByte(CP_ACP, 0, w, -1, a, sizeof a, nullptr, nullptr);
        float v[10]{};
        int n = 0;
        char* s = a;
        while (*s && n < 10) {
            char* e = nullptr;
            const float f = strtof(s, &e);
            if (e == s) break;
            v[n++] = f;
            s = e;
            while (*s == ',' || *s == ' ') ++s;
        }
        if (n == 10) {
            bool ok = v[0] == 0.f;
            for (int i = 1; i < 10; ++i) ok &= v[i] >= 0.f && v[i] <= 4.f;
            if (ok)
                for (int i = 0; i < 10; ++i) cfg.vp[i] = v[i];
        }
    }
    w[0] = 0;
    GetPrivateProfileStringW(L"kja", L"scaleall01_skip_families", L"echani", w, 128, ini);
    WideCharToMultiByte(CP_ACP, 0, w, -1, cfg.skip_families, sizeof cfg.skip_families, nullptr, nullptr);
    w[0] = 0;
    GetPrivateProfileStringW(L"kja", L"scaleall01_rank_tags",
                             L"lightsaberfloat:minion,g_rancor01:elite,stormbeast:elite,stormbeastg:elite", w, 512,
                             ini);
    a[0] = 0;
    WideCharToMultiByte(CP_ACP, 0, w, -1, a, sizeof a, nullptr, nullptr);
    for (char* s = a; *s && cfg.ntags < 16;) {
        while (*s == ',' || *s == ' ') ++s;
        char* e = s;
        while (*e && *e != ',') ++e;
        char* c = s;
        while (c < e && *c != ':') ++c;
        if (c < e && c > s && size_t(c - s) < 32) {
            RankTag t{};
            memcpy(t.tag, s, size_t(c - s));
            const size_t rn = size_t(e - c - 1);
            int r = -1;
            for (int i = 0; i < 4; ++i)
                if (strlen(rank_name(i)) == rn && _strnicmp(c + 1, rank_name(i), rn) == 0) r = i;
            if (r >= 0) {
                t.rank = r;
                cfg.tags[cfg.ntags++] = t;
            }
        }
        s = *e ? e + 1 : e;
    }
    native_ok = qualify();
    if (log)
        log("SCALEALL01 config v001 enabled=%d native_ok=%d min1hp=%d hit_x10=%d..%d hits_x10=%d,%d,%d cap_level=%d pct=%d,%d,%d,%d vp=%.2f,%.2f,%.2f,%.2f,%.2f skip_families=%s rank_tags=%d caps_L1=%d,%d,%d,%d caps_L15=%d,%d,%d,%d scope=enemy01_owned_hostile set!=0 k>1 exact_multiple hp_only",
            int(cfg.enabled), int(native_ok), int(cfg.min1hp), cfg.dmg_l1, cfg.dmg_l15, cfg.hits_l1, cfg.hits_l15,
            cfg.hits_cap, cfg.cap_level, cfg.pct[0], cfg.pct[1], cfg.pct[2], cfg.pct[3], cfg.vp[1], cfg.vp[2],
            cfg.vp[3], cfg.vp[4], cfg.vp[5], cfg.skip_families, cfg.ntags, cap(0, 1), cap(1, 1), cap(2, 1), cap(3, 1),
            cap(0, 15), cap(1, 15), cap(2, 15), cap(3, 15));
}
// natives ----
struct Raw {
    bool ok = false;
    int set = 0, pcl = 0, e4 = 0, max = 0, cur = 0, min1 = 0;
};
inline bool read_raw(uintptr_t c, uint32_t id, Raw& r) {
    __try {
        if (!c) return false;
        if ((*reinterpret_cast<uint32_t*>(c + 4) & 0x7fffffffu) != (id & 0x7fffffffu)) return false;
        const uintptr_t vt = *reinterpret_cast<uintptr_t*>(c);
        if (*reinterpret_cast<uintptr_t*>(vt + 0x98) != 0x57e8c0 ||
            *reinterpret_cast<uintptr_t*>(vt + 0x9c) != 0x5413c0)
            return false;
        r.set = *reinterpret_cast<uint8_t*>(c + 0x250);
        r.pcl = *reinterpret_cast<uint8_t*>(c + 0x251);
        r.e4 = *reinterpret_cast<int*>(c + 0xe4);
        r.cur = *reinterpret_cast<int*>(c + 0xe0);
        r.min1 = *reinterpret_cast<int*>(c + 0x22c);
        r.max = int(reinterpret_cast<int16_t(__thiscall*)(uintptr_t, int)>(0x57e8c0)(c, 1));
        r.ok = true;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
// 0 applied, 1 readback restored, 2 exception
inline int write_raw(uintptr_t c, const Raw& r, const Plan& p) {
    __try {
        *reinterpret_cast<int*>(c + 0xe4) = p.e4;
        reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(0x54a610)(c, p.cur);
        const int m = int(reinterpret_cast<int16_t(__thiscall*)(uintptr_t, int)>(0x57e8c0)(c, 1));
        if (m != p.max || *reinterpret_cast<int*>(c + 0xe0) != p.cur) {
            *reinterpret_cast<int*>(c + 0xe4) = r.e4;
            reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(0x54a610)(c, r.cur);
            return 1;
        }
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 2;
    }
}
// One decision per creature per area visit (re-grants and new owner epochs do not repeat it; a save/load or area change
// starts a new visit, where an already clamped pool fails the exact-multiple test and is kept).
inline bool seen_id(uint32_t id) {
    for (const auto& s : seen)
        if (s.id == id) return true;
    return false;
}
inline void mark(uint32_t id, uint32_t epoch) {
    seen[seen_next] = {id, epoch};
    seen_next = (seen_next + 1) % 128;
}
inline void decide(uint32_t id, uint32_t epoch, uint32_t player, const char* module) {
    if (seen_id(id)) return;
    // Allies are not decided (and not marked): a party member or neutral that later turns hostile is decided then.
    if (!kja_enemy_native::is_enemy(id, player) && !kja_enemy_native::is_enemy(player, id)) return;
    const uintptr_t c = kja_enemy_native::creature(id);
    char tag[32]{};
    kja_companion_native::tag(id, tag);
    const unsigned app = unsigned(kja_dm01_k2::appearance_row(c));
    auto skip = [&](const char* why, const Raw* r) {
        ++skipped;
        if (slog)
            slog("SCALEALL01 keep id=%08x tag=%s module=%s app=%u set=%d pcl=%d hp=%d/%d reason=%s", id, tag,
                 module ? module : "", app, r ? r->set : -1, r ? r->pcl : -1, r ? r->cur : -1, r ? r->max : -1, why);
    };
    Raw r{};
    if (!read_raw(c, id, r)) {
        mark(id, epoch);
        skip(faulted ? "native_fault" : "identity", nullptr);
        return;
    }
    // K2 scales on the creature's first AI update (SpawnInHeartbeatPerception 0x56b8a0); a grant before it is retried
    // next frame.
    if (r.set != 0 && r.pcl <= 0) {
        bool noted = false;
        for (auto x : wait) noted |= x == id;
        if (!noted) {
            wait[wait_next] = id;
            wait_next = (wait_next + 1) % 16;
            skip("waiting_for_k2_spawn_scale", &r);
        }
        return;
    }
    mark(id, epoch);
    if (r.set == 0) {
        skip("set0_template_hp", &r);
        return;
    }
    const int k = k_of(r.set, r.pcl);
    if (k <= 1) {
        skip("k1_unscaled", &r);
        return;
    }
    if (r.e4 <= 0 || r.e4 % k) {
        skip("not_exact_multiple(script,TOUGH01 or already clamped)", &r);
        return;
    }
    if (r.min1 && !cfg.min1hp) {
        skip("min1hp_off", &r);
        return;
    }
    if (kja_echani_native::runtime.s.active && kja_echani_native::runtime.s.opponent == id) {
        skip("echani_duel", &r);
        return;
    }
    const int base = r.e4 / k;
    int rank = -1;
    const char* why = "base_band";
    for (int i = 0; i < cfg.ntags; ++i)
        if (_stricmp(cfg.tags[i].tag, tag) == 0) {
            rank = cfg.tags[i].rank;
            why = "rank_tags";
            break;
        }
    if (rank < 0 && module) {
        const int row = kja_e08b::match(kja_e08b_native::cfg, module, tag, app);
        if (row >= 0) {
            if (family_skipped(kja_e08b_native::cfg.bosses[row].family)) {
                skip("skip_family", &r);
                return;
            }
            rank = Boss;
            why = "boss_list";
        }
    }
    if (rank < 0) {
        uint32_t cls[8]{};
        const int n = kja_enemy_native::classes(id, cls, 8);
        bool jedi = false;
        for (int i = 0; i < n; ++i) jedi |= cls[i] == 3 || cls[i] == 4 || cls[i] == 5 || (cls[i] >= 11 && cls[i] <= 16);
        rank = base_rank(base, jedi);
        if (jedi && rank == Standard && base <= cap(Minion, 1)) why = "jedi_class";
    }
    const Plan p = plan(rank, r.pcl, k, r.e4, base, r.max, r.cur);
    const double hit = player_hit(r.pcl);
    if (!p.change) {
        ++kept;
        if (slog)
            slog(
                "SCALEALL01 keep id=%08x tag=%s module=%s app=%u set=%d pcl=%d k=%d base=%d rank=%s(%s) band_hits=%.1f cap=%d hp=%d/%d hits~%.1f reason=under_band",
                id, tag, module ? module : "", app, r.set, r.pcl, k, base, rank_name(rank), why,
                band_hits(r.pcl) * cfg.pct[rank] / 100.0, cap(rank, r.pcl), r.cur, r.max, r.max / hit);
        return;
    }
    const int w = write_raw(c, r, p);
    if (w) {
        faulted = true;
        if (slog)
            slog("SCALEALL01 fault id=%08x tag=%s result=%s (latched off)", id, tag,
                 w == 1 ? "readback_restored" : "exception");
        return;
    }
    ++applied;
    if (slog)
        slog(
            "SCALEALL01 apply id=%08x tag=%s module=%s app=%u set=%d pcl=%d k=%d base=%d rank=%s(%s) band_hits=%.1f hp=%d/%d->%d/%d e4=%d->%d hits~%.1f->%.1f min1=%d result=applied",
            id, tag, module ? module : "", app, r.set, r.pcl, k, base, rank_name(rank), why,
            band_hits(r.pcl) * cfg.pct[rank] / 100.0, r.cur, r.max, p.cur, p.max, r.e4, p.e4, r.max / hit, p.max / hit,
            r.min1);
}
// After kja_enemy::runtime.tick (same frame as a new grant), before CB01.
inline void frame(const kja_enemy::FrameIn& in, const kja_cb_k2& cb, const char* module) {
    auto& er = kja_enemy::runtime;
    if (!cfg.enabled || !native_ok || faulted || !er.live() || in.loading || !in.requested || !in.action) return;
    if (area != cb.area_id || host != cb.host_epoch) {
        area = cb.area_id;
        host = cb.host_epoch;
        for (auto& s : seen) s = {};
        for (auto& w : wait) w = 0;
    }
    for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) {
        const auto& s = er.owner.slot[i];
        if (!kja_npc_core::owning(s.state) || s.object_id == KJA_ITEM_NONE || s.object_id == cb.player_id) continue;
        decide(s.object_id, s.owner_epoch, cb.player_id, module);
        if (faulted) return;
    }
}
} // namespace kja_scaleall

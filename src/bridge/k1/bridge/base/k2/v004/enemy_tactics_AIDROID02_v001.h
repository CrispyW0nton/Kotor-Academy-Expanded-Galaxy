#pragma once
// Versioned successor of enemy_tactics_ENEMYAI04_v001.h (same namespace and call sites; enemy_runtime_ENEMY01_v002.h
// includes this file instead). Adds style=deliberate per [tactics.<profile>] (protocol/kja_enemyai_AIDROID02_v001.h):
// turn_dps (45..180, flag bits 13-15), stance_ms (250..10000, carried in the ENEMY02 interval field), move_mps
// (0.5..8.0, carried in the cover-radius field as cm/s); strafe_ms is forced to 0 for a deliberate profile. K2 bridge
// side. Included by enemy_runtime_ENEMY01_v002.h.
//  1. Module-readiness takeover: with [kja] npc_takeover_ready=1, ENEMY01/02/03/DROID01 may also own NPCs in the module
//     whose MODRT01 row is READY (or ENGAGED) for the current epoch, besides the npc_takeover_modules list (plcaa stays
//     the legacy exemption). A held/renewing/no_row module keeps K2 AI (MODRT01 holds also raise the scripted LOADING
//     reason, so no grant can happen there anyway).
//  2. Dynamic ranged tactics: [kja] enemy_tactics=<ini> (absent/empty = off) names a [tactics.<profile>] table. A
//     HOSTILE ranged grant whose kja_enemy_ai.ini profile has mode=dynamic gets the kja_eai04 flags (range keeping,
//     bursts with cooldowns, group spacing, hit reactions, LOS repositioning on the JA side) and its
//     strafe/cadence/cover overrides. Allies never.
// The shared 7-slot cap, allies-first ordering, eviction policy, d20, damage, death and loot are untouched.
#include "../../protocol/kja_enemyai_AIDROID02_v001.h"
#include "../../protocol/kja_enemy_config_ENEMY01_v002.h"
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#ifdef _WIN32
#include <windows.h>
#endif

namespace kja_enemyai04 {
struct Entry {
    char profile[24]{};
    bool dynamic = false;
    kja_eai04::Params params{};
    int strafe_ms = -1, tactics_ms = -1, cover = -1, cover_radius_cm = -1; // 1 = keep the kja_enemy_ai.ini value
    bool deliberate = false;
    float turn_dps = 90.f, move_mps = 1.5f;
    int stance_ms = 3500; // (style=deliberate)
};
struct Table {
    Entry e[12]{};
    int n = 0;
    unsigned bad = 0, unknown = 0;
    char diag[160]{};
    int deliberate() const {
        int c = 0;
        for (int k = 0; k < n; ++k) c += e[k].dynamic && e[k].deliberate;
        return c;
    }
};
inline void note(Table& t, const char* what, const char* key) {
    const size_t used = strlen(t.diag);
    if (used + strlen(what) + strlen(key) + 3 < sizeof(t.diag))
        snprintf(t.diag + used, sizeof(t.diag) - used, "%s%s%s", used ? "; " : "", what, key);
}
inline bool same_name(const char* a, const char* b) {
    if (!a || !b || !*a || !*b) return false;
    for (; *a && *b; ++a, ++b)
        if (std::tolower((unsigned char)*a) != std::tolower((unsigned char)*b)) return false;
    return !*a && !*b;
}
inline bool number(const char* v, double lo, double hi, double& out) {
    char* end = nullptr;
    const double x = strtod(v, &end);
    if (end == v) return false;
    while (*end == ' ' || *end == '\t') ++end;
    if (*end || !(x >= lo && x <= hi)) return false;
    out = x;
    return true;
}
// [tactics.<profile>] sections; keys below; ';' or '#' start a comment. A bad value keeps the default and counts.
inline bool parse(const char* text, Table& t) {
    t = Table{};
    Entry* cur = nullptr;
    for (const char* s = text; s && *s;) {
        const char* eol = strchr(s, '\n');
        const size_t len = eol ? size_t(eol - s) : strlen(s);
        char line[256]{};
        const size_t n = len < sizeof(line) - 1 ? len : sizeof(line) - 1;
        memcpy(line, s, n);
        s = eol ? eol + 1 : nullptr;
        for (char* c = line; *c; ++c)
            if (*c == ';' || *c == '#' || *c == '\r') {
                *c = 0;
                break;
            }
        char* a = line;
        while (*a == ' ' || *a == '\t') ++a;
        char* z = a + strlen(a);
        while (z > a && (z[-1] == ' ' || z[-1] == '\t')) *--z = 0;
        if (!*a) continue;
        if (*a == '[') {
            cur = nullptr;
            char* close = strchr(a, ']');
            if (!close || strncmp(a, "[tactics.", 9) || close - a - 9 < 1 || close - a - 9 >= 24) {
                ++t.bad;
                note(t, "bad section ", a);
                continue;
            }
            *close = 0;
            const char* name = a + 9;
            for (int k = 0; k < t.n; ++k)
                if (same_name(t.e[k].profile, name)) {
                    ++t.bad;
                    note(t, "duplicate ", name);
                    name = nullptr;
                    break;
                }
            if (!name) continue;
            if (t.n >= 12) {
                ++t.bad;
                note(t, "too many sections ", name);
                continue;
            }
            cur = &t.e[t.n++];
            strncpy(cur->profile, name, sizeof(cur->profile) - 1);
            continue;
        }
        char* eq = strchr(a, '=');
        if (!eq) {
            ++t.bad;
            note(t, "no '=' ", a);
            continue;
        }
        char* k = a;
        char* ke = eq;
        while (ke > k && (ke[-1] == ' ' || ke[-1] == '\t')) --ke;
        *ke = 0;
        char* v = eq + 1;
        while (*v == ' ' || *v == '\t') ++v;
        if (!cur) {
            ++t.bad;
            note(t, "key outside a section ", k);
            continue;
        }
        double x = 0;
        bool known = true, ok = true;
        if (!strcmp(k, "mode")) {
            if (!strcmp(v, "dynamic"))
                cur->dynamic = true;
            else if (!strcmp(v, "off"))
                cur->dynamic = false;
            else
                ok = false;
        } else if (!strcmp(k, "range_m")) {
            if ((ok = number(v, .5, 31.5, x))) cur->params.range_m = float(x);
        } else if (!strcmp(k, "band_m")) {
            if ((ok = number(v, 0, 7.5, x))) cur->params.band_m = float(x);
        } else if (!strcmp(k, "burst")) {
            if ((ok = number(v, 0, 15, x) && x == std::floor(x))) cur->params.burst = unsigned(x);
        } else if (!strcmp(k, "burst_cooldown_ms")) {
            if ((ok = number(v, 0, 3750, x))) cur->params.cooldown_ms = unsigned(x);
        } else if (!strcmp(k, "spacing_m")) {
            if ((ok = number(v, 0, 3.5, x))) cur->params.spacing_m = float(x);
        } else if (!strcmp(k, "react")) {
            if ((ok = number(v, 0, 1, x) && x == std::floor(x))) cur->params.react = x != 0;
        } else if (!strcmp(k, "strafe_ms")) {
            if ((ok = number(v, 0, 3000, x))) cur->strafe_ms = int(x);
        } else if (!strcmp(k, "tactics_ms")) {
            if ((ok = number(v, 250, 10000, x))) cur->tactics_ms = int(x);
        } else if (!strcmp(k, "cover")) {
            if ((ok = number(v, 0, 100, x))) cur->cover = int(x);
        } else if (!strcmp(k, "cover_radius_cm")) {
            if ((ok = number(v, 50, 800, x))) cur->cover_radius_cm = int(x);
        } else if (!strcmp(k, "style")) {
            if (!strcmp(v, "deliberate"))
                cur->deliberate = true;
            else if (!strcmp(v, "dynamic"))
                cur->deliberate = false;
            else
                ok = false;
        } else if (!strcmp(k, "turn_dps")) {
            if ((ok = number(v, 45, 180, x))) cur->turn_dps = float(x);
        } else if (!strcmp(k, "stance_ms")) {
            if ((ok = number(v, 250, 10000, x))) cur->stance_ms = int(x);
        } else if (!strcmp(k, "move_mps")) {
            if ((ok = number(v, .5, 8, x))) cur->move_mps = float(x);
        } else
            known = false;
        if (!known) {
            ++t.unknown;
            note(t, "unknown key ", k);
        } else if (!ok) {
            ++t.bad;
            note(t, "bad value ", k);
        }
    }
    return t.bad == 0;
}
// module gate -------------------------------------------------------------------------------------------------
// MODRT01 is READY (or ENGAGED: a sub-state of the READY epoch) for exactly this module.
inline bool module_ready(bool modrt_enabled, bool modrt_ready, const char* modrt_module, const char* module) {
    return modrt_enabled && modrt_ready && same_name(modrt_module, module);
}
struct Settings {
    bool takeover_ready = false, tactics = false;
    Table table{};
};
inline Settings settings{};
inline void (*log)(const char*, ...) = nullptr;
struct Memo {
    char module[33]{};
    int result = -1;
};
inline Memo memo{};
// The kja_enemy::Runtime::module_ready callback body: one log line per (module, decision) change.
inline bool gate(bool modrt_enabled, bool modrt_ready, const char* modrt_module, const char* module) {
    const bool r = settings.takeover_ready && module_ready(modrt_enabled, modrt_ready, modrt_module, module);
    if (memo.result != int(r) || strcmp(memo.module, module ? module : "")) {
        memo.result = int(r);
        strncpy(memo.module, module ? module : "", sizeof(memo.module) - 1);
        if (log)
            log("ENEMYAI04 admission module=%s modrt=%d modrt_module=%s modrt_ready=%d -> %s",
                module && *module ? module : "none", int(modrt_enabled),
                modrt_module && *modrt_module ? modrt_module : "none", int(modrt_ready),
                r ? "offer_allowed" : "native");
    }
    return r;
}
// grant -------------------------------------------------------------------------------------------------------
inline const Entry* find(const char* profile) {
    if (!settings.tactics) return nullptr;
    for (int k = 0; k < settings.table.n; ++k)
        if (same_name(settings.table.e[k].profile, profile)) return &settings.table.e[k];
    return nullptr;
}
// Applied to the grant's local profile copy and plan BEFORE kja_enemy02::pack. Returns the grant flag bits (0 = none).
inline uint32_t apply(bool ally, kja_enemy_cfg::Profile& p, uint8_t& plan_cover) {
    if (ally || !p.ranged) return 0;
    const Entry* e = find(p.name);
    if (!e || !e->dynamic) return 0;
    if (e->strafe_ms >= 0) p.strafe_ms = uint32_t(e->strafe_ms);
    if (e->tactics_ms >= 0) p.tactics_ms = uint32_t(e->tactics_ms);
    if (e->cover_radius_cm >= 0) p.cover_radius_cm = uint32_t(e->cover_radius_cm);
    if (e->cover >= 0) plan_cover = uint8_t(e->cover);
    if (e->deliberate) { // No strafing; stance_ms rides in the interval field, move speed (cm/s) in the radius field
        p.strafe_ms = 0;
        p.tactics_ms = uint32_t(e->stance_ms);
        const int cm = int(std::floor(e->move_mps * 100.f + .5f));
        p.cover_radius_cm = uint32_t(cm < 50 ? 50 : cm > 800 ? 800 : cm);
        return kja_eai04::pack(e->params) | kja_aid02::pack(e->turn_dps);
    }
    return kja_eai04::pack(e->params);
}
inline void describe(char* out, size_t n, uint32_t flags, const kja_enemy_cfg::Profile& p, unsigned cover) {
    const auto q = kja_eai04::unpack(flags);
    snprintf(
        out, n,
        "range=%.1f band=%.1f burst=%u cooldown_ms=%u spacing=%.1f react=%d strafe_ms=%u tactics_ms=%u cover=%u cover_radius_cm=%u",
        double(q.range_m), double(kja_eai04::band(q)), q.burst, q.cooldown_ms, double(q.spacing_m), int(q.react),
        unsigned(p.strafe_ms), unsigned(p.tactics_ms), cover, unsigned(p.cover_radius_cm));
    if (kja_aid02::active(flags)) {
        const size_t used = strlen(out);
        if (used < n)
            snprintf(out + used, n - used, " style=deliberate turn_dps=%.0f stance_ms=%u move_mps=%.2f",
                     double(kja_aid02::turn_dps(flags)), unsigned(p.tactics_ms), double(p.cover_radius_cm) * .01);
    }
}
#ifdef _WIN32
// [kja] npc_takeover_ready (0/1, default 0) and enemy_tactics (path; relative = beside kja_bridge.ini; default empty).
inline void configure(const wchar_t* ini, const wchar_t* dir, void (*logger)(const char*, ...)) {
    log = logger;
    settings = Settings{};
    memo = Memo{};
    settings.takeover_ready = GetPrivateProfileIntW(L"kja", L"npc_takeover_ready", 0, ini) != 0;
    wchar_t name[MAX_PATH]{}, path[MAX_PATH]{};
    GetPrivateProfileStringW(L"kja", L"enemy_tactics", L"", name, MAX_PATH, ini);
    const char* state = "off";
    if (name[0]) {
        const bool absolute = (name[0] && name[1] == L':') || (name[0] == L'\\' && name[1] == L'\\');
        if (absolute)
            wcsncpy_s(path, name, _TRUNCATE);
        else
            swprintf_s(path, L"%s\\%s", dir ? dir : L".", name);
        FILE* f = nullptr;
        if (_wfopen_s(&f, path, L"rb") || !f)
            state = "missing";
        else {
            static char text[32768];
            const size_t n = fread(text, 1, sizeof(text) - 1, f);
            fclose(f);
            text[n] = 0;
            const bool ok = parse(text, settings.table);
            settings.tactics = ok && settings.table.n > 0;
            state = ok ? "ok" : "bad";
        }
    }
    if (log)
        log("ENEMYAI04 config takeover_ready=%d tactics=%s entries=%d deliberate=%d bad=%u unknown=%u file=%ls%s%s",
            int(settings.takeover_ready), state, settings.table.n, settings.table.deliberate(), settings.table.bad,
            settings.table.unknown, path[0] ? path : L"none", settings.table.diag[0] ? " diag: " : "",
            settings.table.diag);
}
#endif
}

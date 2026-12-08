#pragma once
#include "../../protocol/kja_enemy_routes_ENEMYAI09_v001.h"
namespace kja_e09_k2 {
inline kja_e09::Config cfg;
inline void configure(const wchar_t* ini, const wchar_t* dir, void (*log)(const char*, ...), bool native_clock) {
    cfg = {};
    cfg.enabled = GetPrivateProfileIntW(L"kja", L"enemyai09", 1, ini) != 0;
    cfg.flyers = GetPrivateProfileIntW(L"kja", L"enemyai09_flyers", 1, ini) != 0 && native_clock;
    cfg.native = GetPrivateProfileIntW(L"kja", L"enemyai09_native_round", 1, ini) != 0;
    wchar_t name[MAX_PATH]{}, path[MAX_PATH]{};
    GetPrivateProfileStringW(L"kja", L"enemyai09_routes", L"kja_enemy_routes_ENEMYAI09_v001.ini", name, MAX_PATH, ini);
    if (name[0] && name[1] == L':')
        wcsncpy_s(path, name, _TRUNCATE);
    else
        swprintf_s(path, L"%s\\%s", dir ? dir : L".", name);
    FILE* f = nullptr;
    bool ok = false;
    if (!_wfopen_s(&f, path, L"rb") && f) {
        char text[16384];
        const size_t n = fread(text, 1, sizeof(text) - 1, f);
        const bool complete = feof(f) != 0;
        fclose(f);
        text[n] = 0;
        ok = complete && kja_e09::parse(text, cfg);
    }
    if (!ok) {
        cfg.enabled = false;
        cfg.rows.clear();
    }
    unsigned flyer_cap = 0;
    if (cfg.enabled && cfg.flyers && kja_dm01_k2::rt.on && cfg.flyer_rows.size() == 5) {
        wchar_t cp[MAX_PATH]{};
        swprintf_s(cp, L"%s\\kja_capability_ENEMYAI09_v001.ini", dir ? dir : L".");
        FILE* cf = nullptr;
        if (!_wfopen_s(&cf, cp, L"rb") && cf) {
            char text[4096];
            const size_t n = fread(text, 1, sizeof(text) - 1, cf);
            const bool complete = feof(cf) != 0;
            fclose(cf);
            text[n] = 0;
            kja_dm01::Config measured{};
            if (complete && kja_dm01::parse(text, measured)) {
                const auto* m = kja_dm01::lookup(measured, "c_verkaal");
                if (m && m->melee_ok && m->nstrike == 4 && !kja_dm01::lookup(kja_dm01_k2::rt.cfg, "c_verkaal")) {
                    if (auto* dst = kja_dm01::add(kja_dm01_k2::rt.cfg, "c_verkaal")) {
                        *dst = *m;
                        flyer_cap = 5;
                    }
                }
            }
        }
    }
    cfg.flyers = cfg.flyers && flyer_cap == 5;
    if (log)
        log("ENEMYAI09 config v001 rows=1875 uncovered=%u native_round=%u qualified=0 flyers=%u enabled=%d native=%d state=%s census=ENEMYAI08_plus_08B source_only=1",
            118u - flyer_cap, cfg.enabled && cfg.native ? unsigned(cfg.rows.size()) : 0u, flyer_cap, int(cfg.enabled),
            int(cfg.native), ok ? "ok" : "bad_or_missing");
}
// No native pointers are retained. Every poll re-resolves the current creature and round.
struct Pending {
    uint32_t id = 0, area = 0, host = 0, generation = 0;
    unsigned index = 0, serial = 0, target = 0;
    bool active = false;
};
inline Pending pending[64]{};
inline unsigned next = 0;
inline void reset() {
    for (auto& p : pending) p = {};
    next = 0;
}
} // namespace kja_e09_k2

#pragma once
#include "enemy_defaults_ENEMYAI06_v003.h"
namespace kja_eai06 {
inline void configure(const wchar_t* ini, const wchar_t* dir, void (*log)(const char*, ...)) {
    cfg = {};
    wchar_t name[MAX_PATH]{}, path[MAX_PATH]{};
    GetPrivateProfileStringW(L"kja", L"enemy_defaults", L"", name, MAX_PATH, ini);
    if (!name[0]) {
        if (log) log("ENEMYAI06 config v001 state=off");
        return;
    }
    if ((name[0] && name[1] == L':') || (name[0] == L'\\' && name[1] == L'\\'))
        wcsncpy_s(path, name, _TRUNCATE);
    else
        swprintf_s(path, L"%s\\%s", dir ? dir : L".", name);
    FILE* f = nullptr;
    std::string text;
    if (!_wfopen_s(&f, path, L"rb") && f) {
        char b[4096];
        size_t n = 0;
        while ((n = fread(b, 1, sizeof b, f)) != 0) text.append(b, n);
        fclose(f);
    }
    const bool ok = !text.empty() && parse(text.c_str(), cfg);
    // A row count is a mapping inventory, not proof of an attack route. Do not print an invented uncovered=0.
    if (log)
        log("ENEMYAI06 config v001 rows=%u archetypes=%u uncovered=unknown state=%s bad=%u", unsigned(cfg.rows.size()),
            unsigned(cfg.profiles.size()), ok && cfg.enabled ? "ok" : "bad", cfg.bad);
    if (log && cfg.enemyai07.enabled)
        log("ENEMYAI07 config v001 rows=%u archetypes=%u uncovered=%u state=%s bad=%u", unsigned(cfg.rows.size()),
            unsigned(cfg.profiles.size()), cfg.enemyai07.uncovered, ok && cfg.enabled ? "ok" : "bad", cfg.bad);
    if (log && cfg.enemyai08.enabled)
        log("ENEMYAI08 config v001 rows=%u archetypes=%u uncovered=%u state=%s bad=%u devices=%d self_destruct=0",
            unsigned(cfg.rows.size()), unsigned(cfg.profiles.size()), cfg.enemyai08.uncovered,
            ok && cfg.enabled ? "ok" : "bad", cfg.bad, int(cfg.enemyai08.devices));
}
inline uint32_t audit_area = KJA_ITEM_NONE;
inline std::set<uint32_t> audited;
inline void audit(uint32_t area, uint32_t id, unsigned row, const char* module, const char* tag,
                  const kja_eai05_cfg::Facts& f, const kja_eai05_cfg::Decision& d, void (*log)(const char*, ...)) {
    if (!cfg.enabled || !log) return;
    if (audit_area != area) {
        audit_area = area;
        audited.clear();
    }
    const bool blocked = (d.kind == kja_eai05_cfg::D_UNCHANGED && d.profile < 0) ||
                         d.kind == kja_eai05_cfg::D_KEEP_K2 ||
                         (d.kind == kja_eai05_cfg::D_BRAIN &&
                          (d.pick.brain == kja_eai05::B_STANDOFF || d.pick.brain == kja_eai05::B_NONCOMBATANT));
    if (!d.pick.fallback && !blocked) return;
    if (!audited.insert(id).second) return;
    const auto name = identity(module, row, tag);
    if (d.pick.fallback)
        log("ENEMYAI06 fallback template=%s appearance=%u archetype=%s id=%08x tag=%s template_source=census_identity",
            name.c_str(), row, archetype(row, f), id, tag ? tag : "");
    if (blocked)
        log(cfg.enemyai08.enabled   ? "ENEMYAI08 uncovered template=%s appearance=%u archetype=%s reason=%s id=%08x"
            : cfg.enemyai07.enabled ? "ENEMYAI07 uncovered template=%s appearance=%u archetype=%s reason=%s id=%08x"
                                    : "ENEMYAI06 uncovered template=%s appearance=%u archetype=%s reason=%s id=%08x",
            name.c_str(), row, archetype(row, f), d.reason, id);
}
} // namespace kja_eai06

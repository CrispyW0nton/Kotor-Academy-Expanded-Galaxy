#pragma once
#include <windows.h>
#include <cstring>
#include <filesystem>
#include <fstream>
#include "force_tiers_core_FORCETIER01_v001.h"

namespace kja_force_tiers_native {
using Report = void (*)(const char*);
struct Runtime {
    DWORD thread = 0;
    Report report = nullptr;
    bool ready = false, failed = false;
    std::vector<kja_force_tiers::Family> families;
    std::vector<kja_force_tiers::Row> rows;
};
inline Runtime runtime;
inline void note(const std::string& text) {
    if (runtime.report) runtime.report(text.c_str());
}
template <class T> inline T read(uintptr_t p, unsigned off = 0) {
    return *reinterpret_cast<const T*>(p + off);
}
struct Exo {
    char* p;
    uint32_t n;
};
// Same C2DA accessor/free ABI used by HB01. K2 has already resolved Override.
inline bool spell_cell(uintptr_t table, int row, const char* column, char (&out)[128]) {
    Exo key{const_cast<char*>(column), uint32_t(strlen(column))}, value{};
    bool ok = false;
    out[0] = 0;
    __try {
        if (reinterpret_cast<bool(__thiscall*)(uintptr_t, int, const Exo*, Exo*)>(0x71b1d0)(table, row, &key, &value) &&
            value.p) {
            const size_t n = strnlen(value.p, sizeof(out));
            if (n && n < sizeof(out) && strcmp(value.p, "****")) {
                memcpy(out, value.p, n);
                out[n] = 0;
                ok = true;
            }
        }
    } __finally {
        reinterpret_cast<void(__thiscall*)(Exo*)>(0x733780)(&value);
    }
    return ok;
}
inline bool label(uintptr_t table, int row, char (&out)[128]) {
    return spell_cell(table, row, "label", out);
}
inline bool uses_native_judgment(uint32_t row) {
    __try {
        const auto rules = read<uintptr_t>(0xa1b4d0);
        const auto arrays = rules ? read<uintptr_t>(rules, 0x130) : 0;
        const auto table = arrays ? read<uintptr_t>(arrays, 0xf8) : 0;
        char script[128]{};
        return table && spell_cell(table, int(row), "impactscript", script) &&
               _stricmp(script, row == 330 ? "m_imp_fpaligned" : "kj_judge146") == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline int read_rows_unsafe(std::vector<kja_force_tiers::Row>& rows) {
    const auto rules = read<uintptr_t>(0xa1b4d0);
    if (!rules) return 0;
    const auto spells = read<uintptr_t>(rules, 0x104), arrays = read<uintptr_t>(rules, 0x130);
    const auto table = arrays ? read<uintptr_t>(arrays, 0xf8) : 0;
    if (!spells || !table) return 0;
    const int count = read<int>(spells);
    if (!count) return 0;
    if (count < 0 || count > 65535 || !read<uintptr_t>(spells, 4)) return -1;
    rows.clear();
    rows.reserve(size_t(count));
    for (int i = 0; i < count; ++i) {
        const auto row = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x6c1450)(spells, i);
        if (!row) return -1;
        kja_force_tiers::Row r;
        r.id = uint32_t(i);
        char name[128]{};
        if (label(table, i, name)) r.label = name;
        r.form = read<uint8_t>(row, 0x14c) == 6; // loaded usertype, not stock form row IDs
        const unsigned n = read<uint8_t>(row, 0x13c);
        for (unsigned k = 0; k < n; ++k)
            r.menu.push_back(reinterpret_cast<int(__thiscall*)(uintptr_t, unsigned)>(0x6c11c0)(row, k));
        rows.push_back(std::move(r));
    }
    return 1;
}
inline int read_rows(std::vector<kja_force_tiers::Row>& rows) {
    __try {
        return read_rows_unsafe(rows);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
inline void configure(const wchar_t* bridge_ini, DWORD thread, Report report) {
    runtime.thread = thread;
    runtime.report = report;
    runtime.ready = runtime.failed = false;
    runtime.rows.clear();
    runtime.families.clear();
    const auto path = std::filesystem::path(bridge_ini).parent_path() / L"kja_force_tiers.ini";
    std::ifstream input(path);
    std::string error;
    if (!input) {
        note("FORCETIER01 config missing/unreadable; native highest-only selector");
        return;
    }
    if (!kja_force_tiers::parse(input, runtime.families, error))
        note("FORCETIER01 config refused: " + error + "; native highest-only selector");
}
// First eligible frame after startup waits for both native tables. No actor, rules, table, row or CExoString pointer
// survives the call. Cache values only.
inline bool prepare() {
    if (!runtime.thread || GetCurrentThreadId() != runtime.thread || runtime.failed) return false;
    if (runtime.ready) return true;
    const int status = read_rows(runtime.rows);
    if (status == 0) return false;
    if (status < 0) {
        runtime.failed = true;
        runtime.rows.clear();
        note("FORCETIER01 native table read fault; selector suppressed");
        return false;
    }
    kja_force_tiers::resolve(runtime.families, runtime.rows);
    for (const auto& f : runtime.families) {
        std::string ids;
        for (auto id : f.rows) {
            if (!ids.empty()) ids += ',';
            ids += std::to_string(id);
        }
        note("FORCETIER01 family=" + f.name + " rows=" + (ids.empty() ? "unresolved" : ids) +
             " enabled=" + (f.enabled ? "1" : "0") + " resolved=" + (f.valid ? "1" : "0") +
             (f.error.empty() ? "" : " reason=" + f.error));
    }
    runtime.ready = true;
    return true;
}
// F-only classification: a renumbered Push must never take stock row 49's throw route. Mouse2 THROWNATIVE retains its
// existing separate contract.
inline bool is_throw(uint32_t spell) {
    for (const auto& row : runtime.rows)
        if (row.id == spell) {
            const auto name = kja_force_tiers::lower(row.label);
            return name == "force_power_light_saber_throw" || name == "force_power_light_saber_throw_advanced";
        }
    return false;
}
inline unsigned throw_limit(uint32_t spell) {
    for (const auto& row : runtime.rows)
        if (row.id == spell) {
            const auto label = kja_force_tiers::lower(row.label);
            if (label == "force_power_light_saber_throw") return 1;
            if (label == "force_power_light_saber_throw_advanced" || label == "force_power_light_saber_throw_master")
                return 3;
            break;
        }
    return 0;
}
inline std::vector<uint32_t> compose(const std::vector<uint32_t>& learned) {
    return kja_force_tiers::compose(runtime.rows, runtime.families, learned);
}
}

#pragma once
#include "testkit_native_TESTKIT01_v001.h"
#include "racial_traits_RACEBUFF01_v001.h"
#include "racial_retro_RACEBUFF01_v001.h"
namespace kja_racial_native {
namespace tn = kja_testkit_native;
inline bool configured = false, faulted = false;
inline ULONGLONG next_pulse = 0;
inline bool retro_enabled = true;
using Log = void (*)(const char*);
inline Log report = nullptr;
// Loaded server stats have their feat list at +0, not the creator client +B8. Use native GrantFeat (786) so the server
// owns persistence and client refresh.
struct LoadedStore {
    const tn::Vm* vm = nullptr;
    uintptr_t stats = 0;
    uint32_t pc = tn::invalid_object;
    bool has(uint16_t feat, bool& found) {
        found = false;
        if (!stats) return false;
        const auto count = tn::at<int>(stats, 4), capacity = tn::at<int>(stats, 8);
        const auto list = tn::at<uintptr_t>(stats, 0);
        if (count < 0 || count > 4096 || capacity < count || capacity > 65536 || (!list && count)) return false;
        for (int i = 0; i < count; ++i)
            if (tn::at<uint16_t>(list, unsigned(i) * 2) == feat) found = true;
        return true;
    }
    bool add(uint16_t feat) {
        if (!vm || tn::depth(*vm) != 0) return false;
        const auto table = reinterpret_cast<const uintptr_t*>(vm->table);
        if (table[786] != 0x6884b0 ||
            memcmp(reinterpret_cast<const void*>(0x6884b0), "\x55\x8b\xec\x83\xec\x2c\x89\x4d", 8))
            return false;
        bool ok = tn::push_object(*vm, pc) && tn::push_int(*vm, int(feat)) && tn::run(*vm, 786, 2) >= 0;
        tn::restore(*vm, 0);
        bool present = false;
        return ok && tn::depth(*vm) == 0 && has(feat, present) && present;
    }
    bool remove(uint16_t) { return false; } // unreachable: retro gate requires all 20 absent
};
inline void retro_grant(const tn::Vm& vm, uint32_t pc) {
    if (!retro_enabled || !kja_chargen5::installed || kja_chargen5::faulted || !kja_chargen5::racial_catalog_ready)
        return;
    const bool creator = kja_chargen5::session.phase == kja_chargen5::Phase::previewing;
    if (creator) return;
    const auto app = tn::at<uintptr_t>(tn::app_global, 0), server = app ? tn::at<uintptr_t>(app, 8) : 0;
    if (!server) return;
    const auto c = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x51c100)(server, pc);
    if (!c || tn::at<uint8_t>(c, 8) != 5 || tn::at<uint32_t>(c, 0x14) != pc) return;
    const auto stats = tn::at<uintptr_t>(c, 0x1198);
    if (!stats) return;
    // Server GFF reader/GetAppearanceType: stats+194 and Gender+64. Creator/client +94/+31 are a different layout and must
    // never be used here.
    const unsigned row = tn::at<uint16_t>(stats, 0x194), drawn = tn::at<uint16_t>(c, 0x1184),
                   sex = tn::at<uint8_t>(stats, 0x64);
    const auto* b =
        kja_racial_retro::eligible(row, drawn, sex, creator, kja_chargen5::recipes.digest == kja_c4::catalog_sha);
    LoadedStore store{&vm, stats, pc};
    if (kja_racial_retro::apply(store, b) == kja_racial_retro::Result::granted && report) {
        char line[192];
        snprintf(line, sizeof(line), "RACEBUFF01 retro_grant species=%s feat=%u row=%u", b->species,
                 unsigned(kja_racial::find(b->species)->feat), row);
        report(line);
    }
}
// The parent bridge already exact-EXE-gates this game-thread, VM-idle callback.
inline void tick(DWORD thread, bool ready) {
    if (!configured || faulted || !ready || GetCurrentThreadId() != thread ||
        GetModuleHandleW(nullptr) != reinterpret_cast<HMODULE>(0x400000))
        return;
    const auto now = GetTickCount64();
    if (now < next_pulse) return;
    tn::Vm v{};
    if (tn::open(v) != tn::Open::ok || tn::depth(v) != 0) return;
    __try {
        uint32_t pc = tn::invalid_object;
        if (tn::run(v, 548, 0) >= 0 && tn::pop_object(v, &pc) && pc && pc != tn::invalid_object && tn::depth(v) == 0) {
            retro_grant(v, pc); // grant first; the unchanged normal pulse owns all trait effects
            char name[] = "kja_rb_pulse";
            tn::ExoStr script{name, 12};
            reinterpret_cast<int(__thiscall*)(uintptr_t, tn::ExoStr*, uint32_t, int)>(0x6fd8d0)(v.vm, &script, pc, 1);
            next_pulse = now + 1000;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
    tn::restore(v, 0);
}
}

// CONSOLEFIX2 source only. No hook, UI input, save operation or raw stat write.
#include "consolefix2_pins_v001.h"
namespace consolefix2_native {
namespace tn = kja_testkit_native;
bool faulted = false;
inline bool qualified(bool restoring = false) {
    if ((faulted && !restoring) || strcmp(measured_exe_sha, EXPECTED_SHA) || GetCurrentThreadId() != game_thread)
        return false;
    __try {
        for (const auto& p : pins)
            if (memcmp(reinterpret_cast<const void*>(p.at), p.bytes, p.size)) return false;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct Summary {
    uintptr_t owner = 0, panel = 0;
    int prior = 0;
    bool held = false;
};
inline uintptr_t owner() {
    const auto app = tn::at<uintptr_t>(0xa1b4a4, 0), cl = app ? tn::at<uintptr_t>(app, 4) : 0;
    const auto ci = cl ? tn::at<uintptr_t>(cl, 4) : 0;
    return ci ? tn::at<uintptr_t>(ci, 0x40) : 0;
}
inline bool summary_set(const tn::Vm& v, int value, bool restoring = false) {
    // NWScript SuppressStatusSummaryEntry -> 007cf470. It SETS, rather than adds.
    const int depth = tn::depth(v);
    bool ok = false;
    __try {
        ok = qualified(restoring) && reinterpret_cast<const uintptr_t*>(v.table)[763] == 0x699760 &&
             tn::at<int>(v.in, tn::in_level) == -1 && depth == 0 && tn::push_int(v, value) && tn::run(v, 763, 1) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
    tn::restore(v, depth);
    return ok && tn::depth(v) == depth;
}
inline bool summary_begin(const tn::Vm& v, Summary& s) {
    if (!qualified() || !devcon_native::idle()) return false;
    __try {
        s.owner = owner();
        s.panel = s.owner ? tn::at<uintptr_t>(s.owner, 0xb8) : 0;
        if (!s.panel) return false;
        s.prior = tn::at<int>(s.panel, 0x7c);
        if (s.prior < 0 || s.prior > 1000000) return false;
        // Mark the restore obligation BEFORE the native call, including a partial/faulting call.
        s.held = true;
        return summary_set(v, 1) && tn::at<int>(s.panel, 0x7c) == 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
inline bool summary_end(const tn::Vm& v, Summary& s) {
    if (!s.held) return true;
    bool ok = false;
    __try {
        // Never restore into a replacement GUI owner/panel. This lease never crosses a frame.
        if (qualified(true) && owner() == s.owner && tn::at<uintptr_t>(s.owner, 0xb8) == s.panel) {
            // Restore via the fully pinned native owner, even if VM push/dispatch faulted.
            reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(0x7cf470)(s.owner, s.prior);
            ok = tn::at<int>(s.panel, 0x7c) == s.prior;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    if (!ok) faulted = true;
    s.held = false;
    return ok;
}
inline void probe_dimensions(uint32_t actor, float& radius, float& height) {
    radius = height = 0;
    __try {
        const auto c = kja_vert_native::creature(kja_vert_native::server(), actor),
                   context = c ? tn::at<uintptr_t>(c, 0x380) : 0;
        if (context) {
            radius = tn::at<float>(context, 4);
            height = tn::at<float>(context, 0x14);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
inline bool quiet_xp(uint32_t target, int value) {
    // Native stats SetXP(newXP, update=0): skips saved-level replay, level-up event and k_level_dlg, while the owner still
    // enforces nondecreasing XP. The existing command retains its range/history and before/after level reads.
    if (!qualified() || !devcon_native::idle()) return false;
    __try {
        const auto creature = kja_vert_native::creature(kja_vert_native::server(), target);
        const auto stats = creature ? tn::at<uintptr_t>(creature, 0x1198) : 0;
        if (!stats || value < 0 || value > 50000000) return false;
        reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t, int)>(0x6b6bd0)(stats, uint32_t(value), 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
}

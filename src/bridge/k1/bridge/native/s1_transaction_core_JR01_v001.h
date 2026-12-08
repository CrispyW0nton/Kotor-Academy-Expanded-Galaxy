#pragma once
// Reuse the currently used HEADTEX batch algorithm. This class has no address or memory API.
#include "headtex_core_HEADTEX01_v010.h"
namespace kja_s1_transaction {
struct State {
    bool attempted = false, installed = false, poisoned = false;
    template <class FixedS1Memory> bool preflight(FixedS1Memory& io) const noexcept {
        return !attempted && !installed && !poisoned && io.matches(0, true);
    }
    template <class FixedS1Memory> bool apply(FixedS1Memory& io) noexcept {
        if (installed) return io.matches(0, false);
        if (!preflight(io)) return false;
        attempted = true;
        const auto result = kja_headtex::install_hook_batch(io, 1, true);
        installed = result.installed;
        poisoned = !result.rollback_complete;
        return installed;
    }
    template <class FixedS1Memory> bool restore(FixedS1Memory& io) noexcept {
        if (poisoned) return false;
        if (!installed) return io.matches(0, true);
        // Never restore through a foreign/partially unknown branch.
        if (!io.matches(0, false)) return false;
        const bool wrote = io.write(0, true), verified = io.matches(0, true);
        if (!wrote || !verified) {
            poisoned = true;
            return false;
        }
        installed = false;
        return true;
    }
};
}

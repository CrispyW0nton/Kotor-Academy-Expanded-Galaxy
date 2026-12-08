#pragma once
// The creature lease lifetime is separate from CB01's contact epoch. No wire layout or global contact-validation rule
// changes.
#include <cstdint>
#include <cstring>
namespace kja_epochkeep {
constexpr uint32_t Grant = 1u << 20;
struct Decision {
    bool release = false, keep = false;
    uint32_t epoch = 0;
    uint64_t paused_ms = 0;
    const char* why = "initial";
};
struct Scope {
    uint32_t epoch = 0, combat = 0, player = 0, area = 0;
    char module[33]{};
    bool valid = false, paused = false;
    uint64_t pause_at = 0;
    Decision sample(uint32_t raw, uint32_t p, uint32_t a, const char* m, bool hard, bool hold, uint64_t now) {
        Decision d;
        const bool same = valid && p == player && a == area && m && module[0] && !std::strncmp(module, m, 33);
        const bool changed = raw != combat;
        combat = raw;
        if (hard || !p || p == 0x7f000000u || a == 0x7f000000u || !m || !*m) {
            d.release = valid;
            d.why = "hard_boundary";
            if (valid) {
                if (++epoch == 0) ++epoch;
            }
            valid = false;
            paused = false;
            pause_at = 0;
            d.epoch = epoch ? epoch : raw;
            return d;
        }
        if (!same) {
            d.release = valid;
            d.why = !valid ? "new_scope" : p != player ? "player" : a != area ? "area" : "module";
            // A sampled reload can reuse both IDs and CB01's current integer.
            if (!epoch)
                epoch = raw ? raw : 1;
            else if (++epoch == 0)
                ++epoch;
            player = p;
            area = a;
            std::strncpy(module, m, 32);
            module[32] = 0;
            valid = true;
            paused = false;
            pause_at = 0;
        }
        if (same && (changed || hold != paused)) {
            d.keep = true;
            d.why = hold ? "suspend" : paused ? "resume" : "combat_epoch";
        }
        if (hold && !paused) pause_at = now;
        if ((hold || paused) && now >= pause_at) d.paused_ms = now - pause_at;
        paused = hold;
        d.epoch = epoch;
        return d;
    }
};
struct Pose {
    uint32_t id = 0, generation = 0, owner = 0;
    float x = 0, y = 0, z = 0, yaw = 0;
    bool matches(uint32_t i, uint32_t g, uint32_t e) const { return id == i && generation == g && owner == e; }
};
}

#pragma once
#include "kja_equipment_v001.h"
#include <cmath>
#include <cstring>
// Local policy only. No shared-memory layout or reserved-word changes.
namespace kja_blaster02 {
inline bool dual(const kja_loadout& e) {
    return kja_valid_loadout(&e) && e.right.weapon_class == KJA_W_PISTOL && e.left.weapon_class == KJA_W_PISTOL &&
           e.right.object_id != KJA_ITEM_NONE && e.left.object_id != KJA_ITEM_NONE;
}
// Called once from FireWeapon's accepted fire context, not per pellet/contact.
struct Hands {
    uint32_t actor = 0, revision = 0, epoch = 0;
    unsigned next = 0;
    bool initialized = false;
    unsigned take(const kja_loadout& e, uint32_t ep) {
        if (!initialized || actor != e.player_id || revision != e.revision || epoch != ep) {
            actor = e.player_id;
            revision = e.revision;
            epoch = ep;
            next = 0;
            initialized = true;
        }
        if (!dual(e)) {
            next = 0;
            return e.right.weapon_class == KJA_W_NONE ? 1u : 0u;
        }
        const unsigned hand = next;
        next ^= 1u;
        return hand;
    }
};
enum Phase { other = 0, impact = 1, fire = 2, switched = 3 };
inline const char* phase_name(Phase p) {
    return p == switched ? "switch" : p == fire ? "fire" : p == impact ? "impact" : "other";
}
struct Sample {
    double ms = 0;
    Phase phase = other;
    unsigned weapon = 0, suppressed = 0, over100 = 0;
};
// Frame start-to-start wall time, not CPU work time. A bounded 4-line/sec budget retains all >100ms failures in the
// cumulative count and worst pending frame. Pending records flush on a later fast frame; throttling cannot hide a
// failed acceptance interval. Clock rollback resets the interval safely.
struct Frames {
    double previous = 0, window = 0;
    bool have = false;
    unsigned emitted = 0, over100 = 0;
    Phase phase = other;
    unsigned weapon = 0;
    Sample pending{};
    void mark(Phase p, unsigned w) {
        if (p >= phase) {
            phase = p;
            weapon = w;
        }
    }
    bool step(double now, Sample& out) {
        if (!std::isfinite(now)) return false;
        if (!have || now < previous) {
            previous = window = now;
            have = true;
            emitted = 0;
            pending = {};
            phase = other;
            return false;
        }
        const double ms = (now - previous) * 1000;
        previous = now;
        if (ms > 50) {
            if (ms > 100) ++over100;
            const unsigned count = pending.suppressed + 1;
            if (ms >= pending.ms)
                pending = {ms, phase, weapon, count, over100};
            else {
                pending.suppressed = count;
                pending.over100 = over100;
            }
        }
        phase = other;
        if (now - window >= 1) {
            window = now;
            emitted = 0;
        }
        if (pending.ms && emitted < 4) {
            out = pending;
            out.over100 = over100;
            out.suppressed -= 1;
            pending = {};
            ++emitted;
            return true;
        }
        return false;
    }
};
// The first four are EVERY BLASTER01 simulation including arbitrary base-row overrides. Heavy's legacy fallback is also
// covered before policy arrives.
enum CacheClass { pistol, rifle, repeater, disruptor, legacy_rocket, grenade };
constexpr CacheClass precache[] = {pistol, rifle, repeater, disruptor, legacy_rocket, grenade};
inline char lower(char c) {
    return c >= 'A' && c <= 'Z' ? char(c + 32) : c;
}
inline bool eq(const char* a, const char* b) {
    for (; *a && *b; ++a, ++b)
        if (lower(*a) != lower(*b)) return false;
    return *a == *b;
}
inline bool prefix(const char* a, const char* b) {
    for (; *b; ++a, ++b)
        if (lower(*a) != lower(*b)) return false;
    return true;
}
// Explicit anatomical anchors; descendants are classified by walking parents in the measured map. Root-level
// skins/hooks do not accidentally gain a mask.
inline int anchor(const char* n) {
    if (eq(n, "torsoUpr_g")) return 3;
    if (eq(n, "rcollar_dum") || eq(n, "rcollar_g")) return 1;
    if (eq(n, "lcollar_dum") || eq(n, "lcollar_g")) return 2;
    return 0;
}
inline float approach(float w, bool on, double dt, double seconds) {
    if (!std::isfinite(dt) || dt <= 0) return w;
    float d = float(dt / (seconds > 0 ? seconds : .001));
    return on ? (w + d < 1 ? w + d : 1) : (w > d ? w - d : 0);
}
}

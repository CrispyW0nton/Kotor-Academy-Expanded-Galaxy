#pragma once
// Original KJA policy. MD documentation was behavior reference only.
#include <cstdint>
#include <cmath>
namespace kja_mdforce13s1 {
enum Feature : uint32_t { Knock = 1, Whirl = 2, Impact = 4, Fall = 8, AirDash = 16, Lightning = 32, Shockwave = 64 };
constexpr uint32_t Supported = Knock | Impact | Fall | AirDash;
constexpr int FlightLimitMs = 1800, DashMs = 180;
struct Flight {
    uint32_t actor = 0, epoch = 0, area = 0;
    int last = -1, lastGround = 0, dashUntil = 0;
    bool armed = false, spent = false, dashWas = false;
    void clear() { *this = Flight{}; }
    // Starting/resuming in the air never manufactures a fresh flight budget.
    bool step(uint32_t who, uint32_t world, uint32_t place, int now, bool eligible, bool grounded, bool key,
              bool& press) {
        press = false;
        if (actor != who || epoch != world || area != place || last > now) {
            clear();
            actor = who;
            epoch = world;
            area = place;
            dashWas = key;
        }
        const bool edge = key && !dashWas;
        dashWas = key;
        last = now;
        if (!eligible) {
            armed = false;
            dashUntil = 0;
            return false;
        }
        if (grounded) {
            armed = true;
            spent = false;
            lastGround = now;
            dashUntil = 0;
            return false;
        }
        if (!armed || now < lastGround || now - lastGround >= FlightLimitMs) {
            armed = false;
            dashUntil = 0;
            return false;
        }
        press = edge && !spent;
        return true;
    }
    int remaining(int now) const { return armed ? FlightLimitMs - (now - lastGround) : 0; }
};
// A13 contract only: this must receive the ACTUAL native save result, never a cast receipt, an HP delta, an equipment
// guess, or a new independent save.
struct SaveEvent {
    uint32_t actor = 0, caster = 0, spell = 0, epoch = 0, area = 0, sequence = 0;
    uint64_t qpc = 0;
    int result = -1;
    bool native = false, electrical = false, saber = false;
};
inline bool lightning_block(const SaveEvent& e, uint32_t actor, uint32_t epoch, uint32_t area, uint64_t now,
                            uint64_t freq) {
    return e.native && e.electrical && e.saber && e.result == 1 && e.sequence && e.caster && e.caster != e.actor &&
           e.actor == actor && e.epoch == epoch && e.area == area && freq && e.qpc && e.qpc <= now &&
           now - e.qpc <= freq / 4;
}
}

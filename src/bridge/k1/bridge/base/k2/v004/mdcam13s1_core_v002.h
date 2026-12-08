// Original camera presentation rules; no engine or combat writes.
#pragma once
#include <cmath>
#include <cstdint>
namespace mdcam13s1 {
inline float clamp(float v, float lo, float hi) {
    return std::isfinite(v) ? (v < lo ? lo : v > hi ? hi : v) : lo;
}
inline float smooth(float t) {
    t = clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
inline float fp_yaw(float offset) {
    return clamp(offset, -55.f, 55.f);
}
inline float fp_pitch(float pitch) {
    return clamp(pitch, -65.f, 35.f);
}
inline int next_height(int cm) {
    const int values[] = {-20, 0, 20, 40, 60};
    for (int x : values)
        if (x > cm) return x;
    return values[0];
}
inline int next_shoulder(int cm) {
    const int values[] = {-45, -25, 0, 25, 45};
    for (int x : values)
        if (x > cm) return x;
    return values[0];
}
enum class PhotoPhase { off, armed, waiting, active, draining };
// Pure state machine. The adapter alone requests K2's native pause key and reports actual delivery. It never sets pause
// bits. Uncertain/scene/focus exits preserve pause.
struct Photo {
    PhotoPhase phase = PhotoPhase::off;
    bool owned = false, delivered = false, prepaused = false, cancelled = false;
    uint64_t since = 0;
    int pulse = 0; // +1 enter, -1 resume; consumed once by adapter
    void arm(uint64_t now) {
        if (phase == PhotoPhase::off) {
            phase = PhotoPhase::armed;
            since = now;
        }
    }
    void stop() {
        if (phase == PhotoPhase::active)
            phase = PhotoPhase::draining;
        else if (phase == PhotoPhase::armed)
            clear();
        else if (phase == PhotoPhase::waiting)
            cancelled = true;
    }
    void clear() {
        phase = PhotoPhase::off;
        owned = delivered = prepaused = cancelled = false;
        pulse = 0;
    }
    bool running() const { return phase == PhotoPhase::active; }
    bool holding() const { return running() || phase == PhotoPhase::draining; }
    void step(uint64_t now, unsigned mask, bool safe, bool ready, bool controls_down) {
        pulse = 0;
        if (phase == PhotoPhase::off) return;
        if (!safe) {
            clear();
            return;
        } // never unpause a new context, focus loss or a scene
        if (phase == PhotoPhase::armed) {
            if (now < since || now - since > 10000) {
                clear();
                return;
            }
            if (!ready) return;
            if (mask == 2) {
                prepaused = true;
                phase = PhotoPhase::active;
                return;
            }
            if (mask != 0) return;
            phase = PhotoPhase::waiting;
            since = now;
            delivered = false;
            pulse = 1;
            return;
        }
        if (phase == PhotoPhase::waiting) {
            if (delivered && mask == 2) {
                owned = true;
                phase = cancelled ? PhotoPhase::draining : PhotoPhase::active;
                return;
            }
            if (mask != 0 && mask != 2) {
                clear();
                return;
            }
            if (now < since || now - since > 1500) {
                clear();
                return;
            }
            return;
        }
        if (mask != 2) {
            clear();
            return;
        } // external unpause or additional pause ownership: yield
        if (phase == PhotoPhase::draining && !controls_down) {
            const bool resume = owned && !prepaused;
            clear();
            if (resume) pulse = -1;
        }
    }
};
inline bool kill_verdict(uint32_t ordinal, uint32_t previous, unsigned status, unsigned flags, int damage, int hp,
                         bool player_attacker, bool same_epoch, bool fresh) {
    return ordinal > previous && status == 0 && (flags & 2u) && damage > 0 && hp <= 0 && player_attacker &&
           same_epoch && fresh;
}
inline float kill_weight(uint64_t now, uint64_t start) {
    if (now < start || now - start >= 600) return 0.f;
    const float t = float(now - start);
    return t < 150 ? smooth(t / 150.f) : t > 350 ? 1.f - smooth((t - 350.f) / 250.f) : 1.f;
}
}

#pragma once
#include "fp_muzzle_core_FPMUZZLE01_v001.h"
namespace kja_fp7 {
using V = kja_fpmuzzle::V;
using Camera = kja_fpmuzzle::Camera;
struct FlashQuad {
    double x = 0, y = 0, z = 0, rx = 0, ry = 0, alpha = 0;
    unsigned hand = 0;
    uint32_t projectile = 0;
};
// Camera-facing textured billboard in the private scene's clip space. The exact prepared camera is used, including
// FP6's contact-group transform.
inline bool flash_quad(V muzzle, const Camera& c, int width, int height, double age, FlashQuad& out) {
    using namespace kja_fpmuzzle;
    out = {};
    if (!valid(c) || !finite(muzzle) || width < 1 || height < 1 || !std::isfinite(age) || age < 0 || age >= .04)
        return false;
    const double d = dot(muzzle - c.eye, c.forward);
    V n{};
    if (d <= c.near_m || !divide(transform(c.clip, {muzzle.x, muzzle.y, muzzle.z, 1}), n) || n.z < -1 || n.z > 1 ||
        std::fabs(n.x) > 1 || std::fabs(n.y) > 1)
        return false;
    // 4 cm radius, at most 2% viewport width; square in pixels at any aspect.
    const double sx = std::sqrt(c.clip.m[0] * c.clip.m[0] + c.clip.m[4] * c.clip.m[4] + c.clip.m[8] * c.clip.m[8]);
    const double radius = std::min(.04, sx * .04 / d);
    if (!std::isfinite(radius) || radius <= 0) return false;
    out = {n.x, n.y, n.z, radius, radius * double(width) / height, 1 - age / .04, 0, 0};
    return true;
}
class Flashes {
    struct Slot {
        bool used = false;
        uint32_t projectile = 0, sequence = 0;
        unsigned hand = 0;
        double age = 0;
        V muzzle{};
    };
    Slot slots_[64]{};
    kja_fpmuzzle::Context context_{};
    uint64_t frame_ = 0, pass_ = 0, drawn_ = 0;
    uint32_t seen_[128]{};
    unsigned cursor_ = 0;
    static bool same_owner(kja_fpmuzzle::Context a, kja_fpmuzzle::Context b) {
        a.frame = b.frame = 1;
        a.paused = b.paused = false;
        a.active = b.active = true;
        return a.same(b);
    }

public:
    unsigned accepted = 0, duplicates = 0, discarded = 0, full = 0;
    bool live() const {
        for (const auto& s : slots_)
            if (s.used) return true;
        return false;
    }
    void clear() {
        for (auto& s : slots_)
            if (s.used) {
                s = {};
                ++discarded;
            }
        context_ = {};
        frame_ = pass_ = drawn_ = 0;
        for (auto& s : seen_) s = 0;
        cursor_ = 0;
    }
    void prepare(const kja_fpmuzzle::Context& c, uint64_t pass, double dt, bool paused) {
        if (!c.active || !pass || !c.frame) {
            clear();
            return;
        }
        if (context_.session && !same_owner(c, context_)) clear();
        context_ = c;
        context_.paused = c.paused || paused;
        pass_ = pass;
        if (frame_ == c.frame) return;
        if ((frame_ && (c.frame < frame_ || c.frame - frame_ > 1)) || !std::isfinite(dt) || dt < 0 || dt > .1) {
            clear();
            context_ = c;
            pass_ = pass;
            frame_ = c.frame;
            return;
        }
        frame_ = c.frame;
        if (context_.paused) return; // freeze existing glow; submit rejects paused events
        for (auto& s : slots_)
            if (s.used) {
                s.age += dt;
                if (s.age >= .04) s = {};
            }
    }
    bool submit(const kja_fpmuzzle::Pending& p, V muzzle, bool clear_path) {
        if (!clear_path || !context_.valid() || !same_owner(p.context, context_) || p.context.frame != frame_ ||
            !pass_ || !kja_fpmuzzle::finite(muzzle) || !p.fire.projectile)
            return false;
        for (auto id : seen_)
            if (id == p.fire.projectile) {
                ++duplicates;
                return false;
            }
        const unsigned hand = (p.fire.flags & KJA_VFX_LEFT) ? 1u : 0u;
        for (auto& s : slots_)
            if (!s.used) {
                s = {true, p.fire.projectile, p.fire.sequence, hand, 0, muzzle};
                seen_[cursor_++ % 128] = p.fire.projectile;
                ++accepted;
                return true;
            }
        ++full;
        return false;
    }
    template <class Muzzle, class Draw>
    unsigned draw(uint64_t frame, uint64_t pass, int w, int h, const Camera& camera, Muzzle&& muzzle, Draw&& draw) {
        if (!context_.active || frame != frame_ || pass != pass_ || drawn_ == frame) return 0;
        drawn_ = frame;
        unsigned count = 0;
        for (auto& s : slots_)
            if (s.used) {
                V current{};
                FlashQuad q{};
                if (muzzle(s.hand, current) && flash_quad(current, camera, w, h, s.age, q)) {
                    q.hand = s.hand;
                    q.projectile = s.projectile;
                    draw(q);
                    ++count;
                }
            }
        return count;
    }
};
}

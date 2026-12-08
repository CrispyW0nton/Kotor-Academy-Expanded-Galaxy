#pragma once
#include "muzzle_flash_FPMUZZLE01_v007.h"
#include "fp_muzzle_core_FPMUZZLE01_v001.h"
namespace kja_muzzle2 {
using V = kja_fpmuzzle::V;
using Camera = kja_fpmuzzle::Camera;
struct Quad {
    double x = 0, y = 0, z = 0, rx = 0, ry = 0, alpha = 0, rotation = 0;
    RGB colour{};
    unsigned style = 0, variant = 0, layer = 0, hand = 0;
};
class Flashes {
    struct Slot {
        bool used = false;
        uint32_t projectile = 0;
        unsigned hand = 0, variant = 0;
        Selection selection{};
        double age = 0;
        double spin = 0, jitter = 1;
    };
    Slot slots_[64]{};
    uint32_t seen_[128]{};
    unsigned cursor_ = 0;
    Variations variations_;
    kja_fpmuzzle::Context context_{};
    uint64_t frame_ = 0, pass_ = 0, drawn_ = 0;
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
        for (auto& s : seen_) s = 0;
        cursor_ = 0;
        context_ = {};
        frame_ = pass_ = drawn_ = 0;
        variations_.clear();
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
        if (context_.paused) return;
        for (auto& s : slots_)
            if (s.used) {
                s.age += dt;
                const auto& p = profiles[s.selection.style];
                if (s.age >= std::max(p.glow, p.smoke)) s = {};
            }
    }
    bool submit(const kja_fpmuzzle::Pending& p, V muzzle, bool clear_path, Selection selection) {
        if (!selection.eligible || selection.style >= style_count || selection.colour >= colour_count || !clear_path ||
            !context_.valid() || !same_owner(p.context, context_) || p.context.frame != frame_ || !pass_ ||
            !kja_fpmuzzle::finite(muzzle) || !p.fire.projectile)
            return false;
        for (auto id : seen_)
            if (id == p.fire.projectile) {
                ++duplicates;
                return false;
            }
        for (auto& s : slots_)
            if (!s.used) {
                const unsigned hand = (p.fire.flags & KJA_VFX_LEFT) ? 1u : 0u;
                s = {true, p.fire.projectile, hand, variations_.next(p.fire.owner, p.fire.item_id, hand), selection, 0};
                s.spin = double(mix(p.fire.projectile ^ p.fire.sequence) % 6283) / 1000.;
                s.jitter = .94 + double(mix(p.fire.sequence) % 1201) / 10000.;
                seen_[cursor_++ % 128] = p.fire.projectile;
                ++accepted;
                return true;
            }
        ++full;
        return false;
    }
    template <class Muzzle, class Draw>
    unsigned draw(uint64_t frame, uint64_t pass, int w, int h, const Camera& camera, Muzzle&& muzzle, Draw&& draw) {
        using namespace kja_fpmuzzle;
        if (!context_.active || frame != frame_ || pass != pass_ || drawn_ == frame || w < 1 || h < 1 || !valid(camera))
            return 0;
        drawn_ = frame;
        unsigned count = 0;
        for (const auto& s : slots_)
            if (s.used) {
                V current{}, n{};
                if (!muzzle(s.hand, current) || !finite(current)) continue;
                const double d = dot(current - camera.eye, camera.forward);
                if (d <= camera.near_m || !divide(transform(camera.clip, {current.x, current.y, current.z, 1}), n) ||
                    n.z < -1 || n.z > 1 || std::fabs(n.x) > 1 || std::fabs(n.y) > 1)
                    continue;
                const auto& p = profiles[s.selection.style];
                const double sx = std::sqrt(camera.clip.m[0] * camera.clip.m[0] + camera.clip.m[4] * camera.clip.m[4] +
                                            camera.clip.m[8] * camera.clip.m[8]);
                const double radius = std::min(.065, sx * p.fp_diameter * .5 * scales[s.variant] * s.jitter / d);
                const double lives[] = {p.core, p.flare, p.glow, p.smoke}, sizes[] = {.42, 1, 1.30, 1.45},
                             gains[] = {1, .95, .30, .075};
                for (unsigned layer = 0; layer < 4; ++layer) {
                    if (lives[layer] <= 0 || s.age >= lives[layer]) continue;
                    Quad q{};
                    q.x = n.x;
                    q.y = n.y;
                    q.z = n.z;
                    q.rx = radius * sizes[layer];
                    q.ry = q.rx * double(w) / h;
                    q.alpha = gains[layer] * std::max(0., 1 - s.age / lives[layer]);
                    q.rotation = rotations[s.variant] + s.spin;
                    q.colour = layer == 0 ? RGB{1, .96f, .88f} : colours[s.selection.colour];
                    q.style = s.selection.style;
                    q.variant = s.variant;
                    q.layer = layer;
                    q.hand = s.hand;
                    if (layer == 3) {
                        q.y += s.age * .07;
                        q.colour = {.45f, .48f, .52f};
                    }
                    draw(q);
                    ++count;
                }
            }
        return count;
    }
};
}

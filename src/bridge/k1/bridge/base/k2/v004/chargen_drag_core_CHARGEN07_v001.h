#pragma once
#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace kja_chargen07 {
struct Key {
    uintptr_t panel = 0, creature = 0, modal = 0;
    int axis = -1;
    bool operator==(const Key& b) const {
        return panel == b.panel && creature == b.creature && modal == b.modal && axis == b.axis;
    }
    bool operator!=(const Key& b) const { return !(*this == b); }
    bool valid() const { return panel && creature; }
};
struct Input {
    Key key{};
    int x = 0, y = 0, max_jump = 4096;
    bool down = false, foreground = true, eligible = false;
};
struct Step {
    bool swallow = false, changed = false, rotate = false, started = false, ended = false;
    float yaw = 0; // degrees relative to the panel's original facing
};
// A preview click has no native action. Reserve its entire press/release pair immediately, then begin rotating at 4 px.
// This prevents a release over a native button from activating it and never delays/replays a GUI event.
class Drag {
    Key key_{};
    bool was_down_ = true, armed_ = false, dragging_ = false, swallow_until_up_ = false;
    int origin_x_ = 0, origin_y_ = 0, last_x_ = 0, last_y_ = 0;
    float yaw_ = 0;

public:
    static constexpr int threshold = 4;
    static constexpr float degrees_per_pixel = .5f;
    const Key& key() const { return key_; }
    bool captured() const { return armed_ || swallow_until_up_; }
    float yaw() const { return yaw_; }
    Step step(const Input& in) {
        Step s;
        if (in.key != key_) {
            swallow_until_up_ = swallow_until_up_ || armed_;
            key_ = in.key;
            yaw_ = 0;
            armed_ = dragging_ = false;
            // A button held across panel/focus changes cannot start another drag.
            was_down_ = in.down;
            s.changed = true;
        }
        if (!in.foreground || !in.key.valid()) {
            swallow_until_up_ = swallow_until_up_ || armed_;
            armed_ = dragging_ = false;
            s.swallow = swallow_until_up_;
            if (!in.down) swallow_until_up_ = false;
            was_down_ = in.down;
            s.yaw = yaw_;
            return s;
        }
        if (swallow_until_up_) {
            s.swallow = true;
            if (!in.down) swallow_until_up_ = false;
            was_down_ = in.down;
            s.yaw = yaw_;
            return s;
        }
        if (!in.down) {
            s.swallow = armed_;
            s.ended = armed_;
            armed_ = dragging_ = false;
            was_down_ = false;
            s.yaw = yaw_;
            return s;
        }
        if (!was_down_ && in.eligible) {
            armed_ = true;
            origin_x_ = last_x_ = in.x;
            origin_y_ = last_y_ = in.y;
        }
        was_down_ = true;
        s.swallow = armed_;
        if (!armed_) {
            s.yaw = yaw_;
            return s;
        }
        const int64_t dx = int64_t(in.x) - last_x_, dy = int64_t(in.y) - last_y_;
        last_x_ = in.x;
        last_y_ = in.y;
        if (std::llabs(dx) > in.max_jump || std::llabs(dy) > in.max_jump) {
            origin_x_ = in.x;
            origin_y_ = in.y;
            s.yaw = yaw_;
            return s;
        }
        float amount = 0;
        if (!dragging_) {
            const int64_t total_x = int64_t(in.x) - origin_x_;
            if (std::llabs(total_x) >= threshold) {
                dragging_ = true;
                s.started = true;
                amount = float(total_x) * degrees_per_pixel;
            }
        } else
            amount = float(dx) * degrees_per_pixel;
        if (amount != 0) {
            yaw_ = std::fmod(yaw_ + amount, 360.f);
            s.rotate = true;
        }
        s.yaw = yaw_;
        return s;
    }
};

struct Frame {
    int x = 0, y = 0;
    uint32_t flags = 1;
    int render_w = 800, render_h = 600, manager_w = 800, manager_h = 600;
};
struct Point {
    int x, y;
};
// CSWGuiPanel::HitCheckMouse 0040EAE0 / GetAdjustedExtent 00410020.
inline Point panel_cursor(const Frame& f, int x, int y) {
    if (!(f.flags & 1u)) return {x - (f.render_w - 640) / 2 - f.x, y - (f.render_h - 480) / 2 - f.y};
    int ax = f.x, ay = f.y;
    if (!(f.flags & 8u)) {
        if (f.flags & 16u) ax += (f.manager_w - 640) / 2;
        if (f.flags & 32u) ay += (f.manager_h - 480) / 2;
    }
    return {x - ax, y - ay};
}
} // namespace kja_chargen07

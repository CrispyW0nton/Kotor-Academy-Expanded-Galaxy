#pragma once
#include <cstdint>
namespace kja_fp4_layers {
struct CameraRelative {
    float metres[3]{}, radians[3]{};
};
struct Context {
    uint64_t owner = 0, frame = 0, asset = 0, shot = 0;
    unsigned hand = 0;
    float dt = 0;
    bool paused = false, busy = false;
};
class Hook {
    uint64_t owner_ = 0, frame_ = 0, asset_ = 0;
    CameraRelative cached_{};

public:
    void reset() { *this = {}; }
    const CameraRelative& after_native_pose(const Context& c) {
        if (owner_ != c.owner || asset_ != c.asset) {
            reset();
            owner_ = c.owner;
            asset_ = c.asset;
        }
        if (frame_ != c.frame) {
            frame_ = c.frame;
            cached_ = {};
        }
        // No qualified private-camera setter yet. All layers deliberately zero. Never advance from underlay/draw; do not add
        // authored recoil twice.
        return cached_;
    }
};
}

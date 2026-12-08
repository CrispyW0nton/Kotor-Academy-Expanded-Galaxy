//  GPL-2.0-only. FREELOOK02 private camera rotation, restored before native evaluation.
#pragma once
#include "fp_feel_FP6_v001.h"
namespace kja_freelook_bridge02 {
inline bool enabled = true;
inline kja_fp6::Q relative{1, 0, 0, 0};
class Lease {
    kja_fp6::CameraBytes base{}, written{};
    bool active = false;

public:
    template <class API> bool restore(API& api) {
        if (!active) return true;
        if (!api.camera_exchange(written, base)) return false;
        active = false;
        return true;
    }
    template <class API> bool apply(API& api) {
        if (active || !api.camera_bytes(base)) return false;
        written = base;
        if (enabled) {
            const auto q = kja_fp6::mul({base.a[3], base.a[4], base.a[5], base.a[6]}, relative);
            written.a[3] = float(q.w);
            written.a[4] = float(q.x);
            written.a[5] = float(q.y);
            written.a[6] = float(q.z);
        }
        if (!api.camera_exchange(base, written)) return false;
        active = true;
        return true;
    }
};
}

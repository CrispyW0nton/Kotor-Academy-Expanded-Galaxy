// CAM03 interaction continuity. Camera-only; native scenes retain their own cameras.
#pragma once
#include "first_person_gui_FPV08_v002.h"
namespace kja_cam03_interaction {
// Reuse the existing panel classifier, return timeout and loss policy, independently of FPV08 state.
struct Keeper {
    kja_fpv08::Keeper lifetime;
    kja_fpv08::FrozenId identity;
    bool step(kja_fpv08::Input in, bool third, bool captured, kja_fpv08::FrozenId current) {
        kja_fpv08::Config cfg;
        cfg.approach_release = false; // 3P shows the native approach animation from the retained view.
        cfg.stale_ms = 500.f;
        in.fp_on = captured;
        in.ja_third_person = !third; // the same policy's mode-loss term, inverted for this independent 3P keeper.
        if (lifetime.keeping && !identity.same(current)) {
            lifetime.end(kja_fpv08::Release::fault, in);
            return false;
        }
        const auto edge = lifetime.step(in, cfg);
        if (edge == kja_fpv08::Edge::keep) identity = current;
        return lifetime.keeping;
    }
};
}

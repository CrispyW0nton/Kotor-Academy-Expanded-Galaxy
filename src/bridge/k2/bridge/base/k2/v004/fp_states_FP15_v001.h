#pragma once
#include <algorithm>
#include "fp_authored_actions_FPACTION03_v002.h"
#include "fp_states_FP10_v001.h"
namespace kja_fp15 {
using Family = kja_fprun::Family;
enum class Donor { other, wookiee_m, wookiee_f, trandoshan_f };
inline Donor donor(const char* skin) {
    if (kja_fprun::eq(skin, "kfp3t8b2b1f3a07") || kja_fprun::eq(skin, "kfp3tf35d8daee5") ||
        kja_fprun::eq(skin, "kfp3t3b29e38b2e") || kja_fprun::eq(skin, "kfp3t30d6923ef2") ||
        kja_fprun::eq(skin, "kfp3tcf9ad2fdaf") || kja_fprun::eq(skin, "kfp3tfc0b37ab2e"))
        return Donor::wookiee_m;
    if (kja_fprun::eq(skin, "kfp3t5c920c5307") || kja_fprun::eq(skin, "kfp3t85cc05da13") ||
        kja_fprun::eq(skin, "kfp3tf2dd524398") || kja_fprun::eq(skin, "kfp3t5d46968d68") ||
        kja_fprun::eq(skin, "kfp3te0e9e8af9a") || kja_fprun::eq(skin, "kfp3tb1af586d6e"))
        return Donor::wookiee_f;
    if (kja_fprun::eq(skin, "kfp3tfc4e8241d0")) return Donor::trandoshan_f;
    return Donor::other;
}
// Preserve scheduler action/cursor/episode and all native heat/event ownership. Only the selected private animation
// transport is replaced for broken donors.
inline kja_fpauthored::Command presentation(kja_fpauthored::Command c, Family f, Donor d) {
    if (c.action == kja_fpauthored::Action::overheat &&
        ((d == Donor::trandoshan_f && f == Family::rifle) ||
         (d == Donor::wookiee_m && (f == Family::single || f == Family::heavy)))) {
        c.clip = kja_fpauthored::name(f, kja_fpauthored::Action::idle);
        c.flags = kja_fpauthored::flags(kja_fpauthored::Action::idle);
    }
    return c;
}
// Keep both Wookiee grips in frame throughout the short cosmetic check. A smooth envelope preserves exact identity at
// the ready boundaries.
inline kja_fp9::Pose gesture(kja_fp9::Pose p, Family f, Donor d) {
    if (f == Family::dual && (d == Donor::wookiee_m || d == Donor::wookiee_f)) {
        const double envelope = std::min(1., std::max(0., p.y / .018));
        p.x *= .2;
        p.y = p.y * .2 + .060 * envelope;
        p.z *= .2;
        p.pitch *= .2;
        p.roll *= .2;
    }
    return p;
}
// Once-per-prepared-frame, common arm/weapon lift for the occluded heavy grip. Rate limited on entry/exit; pause and
// duplicate passes never advance it.
inline kja_fp9::Pose heat_framing(kja_fp9::Pose p, double& lift, Family f, Donor d, kja_fpauthored::Action a, double dt,
                                  bool paused) {
    const double target =
        f == Family::heavy && d == Donor::wookiee_m && a == kja_fpauthored::Action::overheat ? .10 : 0.;
    if (!paused && std::isfinite(dt) && dt > 0 && dt <= .1)
        lift += std::max(-.8 * dt, std::min(.8 * dt, target - lift));
    p.y += lift;
    return p;
}

}

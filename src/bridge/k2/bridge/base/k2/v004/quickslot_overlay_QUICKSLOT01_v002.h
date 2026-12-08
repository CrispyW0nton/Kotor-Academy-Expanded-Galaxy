#pragma once
// Digit-overlay arming on HUD02's bridge-owned main vtable copy. Included in bridge_v004.cpp right after
// hud_target_FPV01_v003.h (needs kja_hud02) and before the bridge's anonymous namespace; the offline glue test includes
// the same production headers. Policy: kja_qs01::overlay_arm in quickslot_core_QUICKSLOT01_v002.h. Only two writes,
// both bridge-owned and both undone by the existing restore at the top of every KjaFrame (peer05_overlay_restore ->
// kja_hud02::apply_at(mi,false)): the copy's Render slot 14 (never the retail vtable) and, when the policy says arm,
// the main interface's vtable pointer vt_main -> main_copy (exactly as VERT05/MODCOV01).
#include "quickslot_core_QUICKSLOT01_v002.h"
namespace kja_qs01_overlay {
struct Result {
    kja_qs01::Arm arm = kja_qs01::Arm::none;
    bool chained = false;
};
// mi: resolved main interface. Labels: the digits are wanted this frame. hud_hiding: kja_hud's current swap count > 0
// (KjaFrame applied it earlier this frame). Render: our Render (chains prev). Prev: in/out, the slot we chain to.
inline Result arm(uintptr_t mi, bool labels, bool hud_hiding, uintptr_t render, uintptr_t& prev) {
    Result r{};
    if (!mi || !render) return r;
    auto& vt = kja_hud02::field<uintptr_t>(mi, 0);
    const uintptr_t copy = kja_hud02::runtime.tables.main_copy();
    r.arm = kja_qs01::overlay_arm({labels, vt == kja_hud02::vt_main, vt == copy, hud_hiding});
    if (r.arm == kja_qs01::Arm::none) return r;
    auto& slot = kja_hud02::runtime.tables.main[14];
    if (slot != render) {
        prev = slot;
        slot = render;
        r.chained = true;
    }
    if (r.arm == kja_qs01::Arm::arm) vt = copy;
    return r;
}
} // namespace kja_qs01_overlay

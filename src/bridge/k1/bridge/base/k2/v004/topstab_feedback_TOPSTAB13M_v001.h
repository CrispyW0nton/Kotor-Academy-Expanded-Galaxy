#pragma once
// 2.0-only. K2 feedback of a stamped creature top-stab
//  larger creatures and stabbing them on the back still doesn't feel as smooth as it could be"). The combat runtime calls its one
//  dispatched-contact observer (combat_stream.held_saber_result, the RANCOR02 hand-cut slice) after every dispatched contact; this file
//  chains that observer (the slice runs first, unchanged) and, for a saber contact on a creature whose JA block carries the TOPSTAB01
//  stamp, plays one K2 area burst at the confirmed contact point (FX01's AreaVfx route, visualeffects row [kja] topstab13m_burst_vfx,
//  default 4003 VFX_COM_SPARKS_LARGE: K2's visualeffects.2da has no blood row) and logs the K2 result and damage (automatic critical,
//  combat_native_CB01: [kja] topstab13m_critical). The creature's hurt sound stays CRSOUND01's k2 Pain event on the HP drop; the stock JKA
//  stab layer is played by JA. Game thread only (same call site as the slice observer); every native call under SEH.
#include "combat_feedback_FX01_v001.h"
namespace kja_ts13_native {
using Observer = void (*)(uint32_t, const kja_cb_event&, int, bool, const kja_cb::NativeVerdict&);
inline Observer previous = nullptr;
inline bool enabled = true, faulted = false;
inline uint32_t burst_vfx = 4003, bursts = 0, stamped = 0;
inline void (*diag)(const char*, ...) = nullptr;
inline int burst(const kja_vec3& p, uint32_t target) {
    __try {
        const auto tc = kja_fb::ccreature(target);
        if (!tc) return 0;
        const auto area = kja_fb::at<uintptr_t>(tc, 0x20);
        if (!area) return 0;
        return reinterpret_cast<kja_fb::AreaVfx>(0x7a7ac0)(area, burst_vfx, p.x, p.y, p.z) != 0 ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return -1;
    }
}
inline void observe(uint32_t session, const kja_cb_event& e, int result, bool fault, const kja_cb::NativeVerdict& v) {
    if (previous) previous(session, e, result, fault, v);
    if (!enabled || faulted || fault || e.kind != KJA_CB_SABER || !kja_cb_native::top_stab_cfg ||
        !kja_cb_native::creature_top_stab)
        return;
    if (!kja_cb_native::creature_top_stab(e.target))
        return; // the JA stamp is still on the slot right after its dispatch
    if (v.result < 1 || v.result > 3) return;
    ++stamped;
    const int fx = burst(e.point, e.target);
    if (fx > 0) ++bursts;
    if (diag)
        diag(
            "TOPSTAB13M k2_feedback target=%08x result=%u damage=%d critical=%d burst_vfx=%u visual=%d point=(%.3f,%.3f,%.3f) stamped=%u%s",
            e.target, unsigned(v.result), int(v.damage), int(v.result == 2), burst_vfx, fx, e.point.x, e.point.y,
            e.point.z, stamped, faulted ? " faulted=1 burst_off=1" : "");
}
inline void install(Observer& slot, bool on, uint32_t vfx, void (*log)(const char*, ...)) {
    enabled = on;
    burst_vfx = vfx ? vfx : 4003;
    diag = log;
    if (slot != &observe) {
        previous = slot;
        slot = &observe;
    }
}
}

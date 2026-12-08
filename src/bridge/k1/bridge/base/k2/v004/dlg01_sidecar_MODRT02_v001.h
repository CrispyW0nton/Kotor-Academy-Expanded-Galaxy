#pragma once
// Defect D2, the sidecar half. 2.0-only.
//  Include after handoff_runtime_VERT02_v001.h (kja_handoff::Runtime). Game thread only, no native calls.
//
//  Once a plain-mode VERT05 live-on has run its reverse probe, K2 publishes the VERT02 sidecar with enabled=1 for the
//  rest of the session and JA's kja_handoff_ja::safe() stays latched. In that state JA proves RESUME_SAFE only on an
//  exactly clear box, and lifts the followed pose by SP's one-unit brush-plane clearance (floor_clearance) only while the
//  sidecar request is mode=resume. While the DL13 Authority waits for its final-pose acknowledgement (resume_wait, or the
//  CM01 classic release), SidecarResume holds the request in mode=resume at K2's current feet, so JA applies exactly that
//  proven clearance (the one every VERT05 follow-ack used) and can publish RESUME_SAFE. The Authority accepts the lift
//  through resume_floor_epsilon (authority_MODRT02_v001.h).
//   - plain mode only (handoff.enabled==0): with safe_handoff=1 the VERT transaction owns the request;
//   - only after the sidecar was negotiated (handoff.reverse_probe): an un-negotiated JA keeps its own +1 unit test;
//   - never while a VERT05 live-on probe is pending (the caller passes resuming=false then): the probe owns the request;
//   - on release the request returns to idle (the probe's own convention) and is re-published the same frame.
#include <cmath>
namespace kja_dlg02 {
constexpr float lag_m_default = .30f; // Authority::resume_lag_m set by the bridge (bounded hand-over correction)
struct SidecarResume {
    bool owned = false;
    uint32_t holds = 0, last_frame = 0, token = 0; // token: the request this hold began (never cancel another's)
    template <class Runtime> bool eligible(const Runtime& h, kja_vec3 feet, float yaw) const {
        return !h.enabled && h.reverse_probe && h.shared && h.actor.valid && std::isfinite(feet.x) &&
               std::isfinite(feet.y) && std::isfinite(feet.z) && std::isfinite(yaw);
    }
    // Call once per bridge frame AFTER the Authority stepped (peer05_step), so `resuming` is this frame's state.
    template <class Runtime>
    void update(Runtime& h, bool resuming, uint32_t frame, kja_vec3 feet, float yaw, uint64_t ticks) {
        using kja_handoff::Mode;
        using kja_handoff::Reason;
        auto& r = h.tx.request;
        if (resuming && eligible(h, feet, yaw)) {
            if (!owned || r.token != token || r.mode != Mode::resume || r.reason != Reason::reverse ||
                r.epoch != h.epoch || r.actor != h.actor.id || r.area != h.actor.area) {
                h.tx.begin(Reason::reverse, h.epoch, h.actor.id, h.actor.area, ticks);
                h.tx.pending = false;
                r.mode = Mode::resume;
                r.host_frame = frame;
                owned = true;
                token = r.token;
                ++holds;
            }
            r.target = feet;
            r.yaw = yaw;
            last_frame = frame;
            h.publish(frame, yaw);
            return;
        }
        if (!owned) return;
        owned = false;
        // A VERT05 probe that began its own token this frame keeps it: release only the request this hold began.
        if (r.token == token && r.mode == Mode::resume && r.reason == Reason::reverse) {
            h.tx.cancel();
            r.reason = Reason::none;
            if (h.shared) h.publish(frame, yaw);
        }
    }
};
}

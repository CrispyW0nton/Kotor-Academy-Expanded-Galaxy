//  CAMINT13R: camera-only interaction policy. GPL-2.0-only.
//  Authority, body, input and acknowledgement remain owned by DLG01/INT04/LIVEKEEP01.
#pragma once
#include "camera_stability_core_CAMFIX13P_v001.h"
#include "first_person_gui_FPV08_v002.h"
namespace kja_ci13r {
using namespace kja_cs13n;
struct Config {
    bool on = true, gui_hold = true, dialogue_cuts = true, resume_gate = true;
    float settle_s = .10f, return_s = 2.f;
};
struct Frame {
    bool safe = false;  // all native context/freshness/liveness/refusal/panel guards passed
    bool scene = false; // actual dialogue panel / cinematic / placed computer camera
    bool gui = false, pending_dialogue = false, interacting = false;
    bool live_ready = false; // actual authority ack, not merely an INT04 ring or Live preference
    const char* kind = "none";
};
enum Phase { Idle, Gui, Scene };
struct State {
    Phase phase = Idle;
    Pose frozen{};
    float steady = 0.f, waiting = 0.f;
    unsigned ready_frames = 0;
    bool had_reason = false;
    void reset() { *this = State{}; }
};
struct Result {
    bool handled = false, hold = false, hold_edge = false, cut = false;
    Src from = None;
    const char* reason = "";
    Output out;
};
// Keep the legacy history in lockstep. No offset survives a frozen interval or a cut.
inline Result show(State&, kja_cs13n::State& st, const Input& in, Pose pose, Src owner, const char* reason, bool hold,
                   bool edge) {
    Result r;
    r.handled = true;
    r.hold = hold;
    r.hold_edge = edge;
    r.from = st.owner;
    r.cut = r.from != None && r.from != owner;
    r.reason = reason;
    r.out.owner = owner;
    r.out.pose = pose;
    const Pose raw = in.src == JA ? in.ja : in.k2;
    r.out.write = !same(pose, raw);
    r.out.held = hold;
    ++st.st.frames;
    if (st.last_raw != None && st.last_raw != in.src) ++st.st.raw_switches;
    if (st.cand_valid) jump_stats(st.st, st.last_cand, raw, true);
    if (st.last_valid) jump_stats(st.st, st.last_out, pose, false);
    if (r.cut) ++st.st.owner_switches;
    if (hold) ++st.st.held;
    st.owner = owner;
    st.pend = 0.f;
    st.off = Offset{};
    st.last_raw = in.src;
    st.last_out = pose;
    st.last_valid = true;
    st.last_cand = raw;
    st.cand_valid = true;
    st.last_focus = in.focus;
    st.last_focus_ok = in.focus_ok;
    return r;
}
inline void ready_tick(State& s, bool ready, float dt) {
    if (!ready) {
        s.steady = 0.f;
        s.ready_frames = 0;
    } else {
        s.steady += dt;
        ++s.ready_frames;
    }
}
inline Result step(State& s, kja_cs13n::State& st, const Input& in, const Frame& f, const Config& c) {
    Result pass;
    if (!c.on) {
        s.reset();
        return pass;
    } // caller runs byte-unchanged 13q algorithm
    if (!in.valid) {
        s.reset();
        return pass;
    }
    if (!f.safe || !in.k2_ok || !finite(in.k2)) {
        if (s.phase != Idle) st.reset();
        // Keep only the fact of a native scene, never a pose, across a transient loss. The caller shows its unchanged
        // safety fallback until ALL guards pass again.
        if (s.phase != Scene)
            s.reset();
        else {
            s.steady = 0.f;
            s.ready_frames = 0;
        }
        return pass;
    }
    const float dt = std::isfinite(in.dt) ? std::clamp(in.dt, 0.f, .1f) : 0.f;
    if (c.dialogue_cuts && (f.scene || s.phase == Scene)) {
        s.phase = Scene;
        const bool ready = !f.scene && !f.gui && !f.pending_dialogue && !f.interacting && f.live_ready &&
                           in.src == JA && in.ja_ok && finite(in.ja);
        ready_tick(s, ready, dt);
        if (ready && (!c.resume_gate || (s.ready_frames >= 2 && s.steady >= c.settle_s))) {
            s.reset();
            return show(s, st, in, in.ja, JA, "dialogue_exit", false, false);
        }
        // Every native shot is exact, including small shot changes and consecutive cuts.
        return show(s, st, in, in.k2, K2, f.scene ? "dialogue_entry" : "dialogue_resume", false, false);
    }
    if (f.scene) {
        s.reset();
        return pass;
    } // per-feature off: original scene path
    const bool reason = f.gui || f.pending_dialogue || f.interacting;
    if (c.gui_hold && (s.phase == Gui || reason)) {
        const bool begin = s.phase != Gui;
        if (begin) {
            if (st.owner != JA || !st.last_valid || !finite(st.last_out)) return pass;
            s.reset();
            s.phase = Gui;
            s.frozen = st.last_out;
        }
        const bool ready = !reason && f.live_ready && in.src == JA && in.ja_ok && finite(in.ja);
        ready_tick(s, ready, dt);
        if (reason)
            s.waiting = 0.f;
        else
            s.waiting += dt;
        if (ready && (!c.resume_gate || (s.ready_frames >= 2 && s.steady >= c.settle_s))) {
            const Pose p = s.frozen;
            s.reset();
            // The closing frame is identical too. Normal orbit/follow begins on the NEXT frame.
            return show(s, st, in, p, JA, "gui_close", true, true);
        }
        if (!reason && s.waiting > c.return_s) {
            s.reset();
            st.reset();
            return pass; // preserve FPV08's bounded return-loss policy
        }
        const bool edge = begin || reason != s.had_reason;
        s.had_reason = reason;
        return show(s, st, in, s.frozen, JA, reason ? "gui" : "gui_resume", true, edge);
    }
    return pass;
}
} // namespace kja_ci13r

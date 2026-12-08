#pragma once
#include <cstdint>
#include "native_cast_observer_CASTOBS01_v001.h"
namespace kja_cast_trace {
enum Reason {
    None,
    NativeDisabled,
    ControlInactive,
    NotAction,
    Paused,
    Gui,
    ClassicCursor,
    Held,
    Scripted,
    NotJaOwner,
    PoseDisabled,
    PoseFaulted,
    NoLastPose,
    StalePose,
    NoCreature,
    InvalidActor,
    ClientIdMismatch,
    NativeSeh,
    ZeroActor,
    ZeroEpoch,
    MissingGob,
    ZeroGeneration,
    IdentityChanged,
    SnapshotFault,
    ForceWindowEnded,
    ThrowYield,
    Flourish,
    NotCaptured
};
inline const char* name(Reason r) {
    static const char* names[] = {"ok",
                                  "native_disabled",
                                  "control_inactive",
                                  "not_action",
                                  "paused",
                                  "gui",
                                  "classic_cursor",
                                  "held",
                                  "scripted",
                                  "not_JA_owner",
                                  "pose_disabled",
                                  "pose_faulted",
                                  "no_last_pose",
                                  "stale_pose",
                                  "no_creature",
                                  "invalid_actor",
                                  "client_id_mismatch",
                                  "native_SEH",
                                  "zero_actor",
                                  "zero_epoch",
                                  "missing_Gob_cache",
                                  "zero_generation",
                                  "identity_changed",
                                  "snapshot_fault",
                                  "force_window_ended",
                                  "throw_yield",
                                  "flourish",
                                  "not_captured"};
    return names[unsigned(r)];
}
struct Trace {
    kja_cast_observer::Context context{};
    Reason reason = NotCaptured;
    uint32_t evaluated = 0, raw_id = 0;
    double age = -1;
    unsigned native_step = 0;
    bool raw_read = false, app_present = false, client_present = false, captured = false;
    bool check(Reason r, bool pass) {
        evaluated |= 1u << unsigned(r);
        if (!pass && reason == None) reason = r;
        return pass;
    }
    void begin() {
        *this = {};
        reason = None;
        captured = true;
    }
    void finish(const kja_cast_observer::Context& c) {
        context = c;
        if (reason != None) return;
        if (!c.actor)
            reason = ZeroActor;
        else if (c.actor == 0x7f000000u)
            reason = InvalidActor;
        else if (!c.epoch)
            reason = ZeroEpoch;
        else if (!c.gob)
            reason = MissingGob;
        else if (!c.generation)
            reason = ZeroGeneration;
    }
};
struct Gate {
    uint64_t serial = 0;
    bool sample_failure = false;
    void accepted(uint64_t s) {
        serial = s;
        sample_failure = false;
    }
    bool first_failure(uint64_t s, Reason reason) {
        if (s != serial || !s || reason == None || sample_failure) return false;
        sample_failure = true;
        return true;
    }
};
}

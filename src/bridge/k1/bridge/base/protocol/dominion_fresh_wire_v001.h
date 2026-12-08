#pragma once
#include "dominion_return_wire_v001.h"

namespace kja_dominion_return_fresh262 {
// GRIP04 Values.reserved[0], bit 3. Only controlled row 32 can set it. The bridge has already published the original
// edge on this exact grant.
constexpr uint32_t PendingOriginal = 1u << 3;
constexpr uint64_t WaitMs = 150;

enum class ProofReason {
    original,
    unbound,
    route_pending,
    queue_pending,
    native_level_pending,
    window_edge_changed,
    focus,
    captured,
    physical_up,
    press_changed,
    native_read,
    native_missing,
    native_ambiguous,
    native_identity,
    native_status,
    actor_identity,
    actor_effect_revision,
    caster,
    revoked,
    terminal
};

inline const char* name(ProofReason reason) {
    switch (reason) {
        case ProofReason::original: return "original";
        case ProofReason::unbound: return "unbound";
        case ProofReason::route_pending: return "route_pending";
        case ProofReason::queue_pending: return "keyboard_transitions_pending";
        case ProofReason::native_level_pending: return "native_level_pending";
        case ProofReason::window_edge_changed: return "window_edge_changed";
        case ProofReason::focus: return "focus_lost";
        case ProofReason::captured: return "input_captured";
        case ProofReason::physical_up: return "physical_f_up";
        case ProofReason::press_changed: return "routed_press_changed";
        case ProofReason::native_read: return "effect_read_unavailable";
        case ProofReason::native_missing: return "effect_missing";
        case ProofReason::native_ambiguous: return "effect_ambiguous";
        case ProofReason::native_identity: return "effect_identity_changed";
        case ProofReason::native_status: return "effect_status_changed";
        case ProofReason::actor_identity: return "actor_identity_changed";
        case ProofReason::actor_effect_revision: return "actor_effect_revision_changed";
        case ProofReason::caster: return "caster_changed";
        case ProofReason::revoked: return "grant_revoked";
        case ProofReason::terminal: return "prior_break";
    }
    return "invalid";
}

struct Witness {
    uint32_t edge = 0;
    ProofReason why = ProofReason::unbound;
    bool transient() const {
        return why == ProofReason::route_pending || why == ProofReason::queue_pending ||
               why == ProofReason::native_level_pending;
    }
};

struct QueueSample {
    bool qsBefore = false, qsAfter = false, nativeDown = false, physicalDown = false;
    uint32_t keyMessage = 0, key = 0;
};

struct Publication {
    uint32_t word;
    bool pending;
    ProofReason why;
};

inline Publication publish(uint32_t& original, Witness input, ProofReason native, bool samePress) {
    using namespace kja_dominion_return;
    if (!samePress || (original && input.edge != original && input.why == ProofReason::original))
        input.why = ProofReason::press_changed;
    if (original == Broken) return {Broken, false, ProofReason::terminal};
    // A published Broken word is sticky for this grant even if a later sample looks valid.
    if (original && (!token(input.edge) || input.edge != original ||
                     (!input.transient() && input.why != ProofReason::original) || native != ProofReason::original)) {
        original = Broken;
        return {Broken, false, input.why == ProofReason::original ? native : input.why};
    }
    if (native != ProofReason::original) return {0, false, native};
    if (samePress && input.why == ProofReason::original && token(input.edge)) {
        original = input.edge;
        return {original, false, ProofReason::original};
    }
    return {0, original && input.transient(), input.why};
}

enum class Edge { same, pending, absent, broken, changed };

inline Edge classify(uint32_t original, uint32_t word, uint32_t flags) {
    if (word == kja_dominion_return::Broken) return Edge::broken;
    if (word) return word == original ? Edge::same : Edge::changed;
    return flags & PendingOriginal ? Edge::pending : Edge::absent;
}

struct Wait {
    uint64_t began = 0, reportedQpc = 0;

    bool expired(uint64_t now, uint64_t hz) const {
        return began && (!hz || now < began || now - began >= hz * WaitMs / 1000);
    }

    bool defer(uint64_t now, uint64_t publication) {
        if (!began) began = now;
        if (reportedQpc == publication) return false;
        reportedQpc = publication;
        return true;
    }
};
}

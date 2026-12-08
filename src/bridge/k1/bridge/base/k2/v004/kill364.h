#pragma once
#include <cstdint>
#include <windows.h>

namespace kill364 {
struct Body {
    uint32_t id{}, generation{}, area{};
    uintptr_t actor{}, client{}, gob{}, root{}, model{};
};
using Logger = void (*)(const char*, ...);
inline Logger log = nullptr;
inline Body (*lookup)(uint32_t) = nullptr;

inline Body resolve(uint32_t id) {
    return lookup ? lookup(id) : Body{};
}
inline bool same_actor(const Body& a, const Body& b) {
    return a.actor && a.actor == b.actor && a.id == b.id && a.generation == b.generation && a.area == b.area;
}
inline bool same_client(const Body& a, const Body& b) {
    return same_actor(a, b) && a.client && a.client == b.client;
}
inline bool same_body(const Body& a, const Body& b) {
    return same_client(a, b) && a.gob && a.gob == b.gob && a.root && a.root == b.root && a.model && a.model == b.model;
}
inline bool current(const Body& expected) {
    return same_body(expected, resolve(expected.id));
}

struct Trace {
    uint32_t id{}, generation{}, sequence{}, lines{};
    bool confirmed{};
};
inline constexpr unsigned lineLimit = 40;
inline thread_local Trace trace{};
inline thread_local Body contact{};
inline thread_local bool inContact = false;

// A nested frame or contact cannot borrow another hit's identity or line budget.
struct FrameScope {
    Trace previousTrace = trace;
    Body previousBody = contact;
    bool previousContact = inContact;
    FrameScope() {
        trace = {};
        contact = {};
        inContact = false;
    }
    ~FrameScope() {
        trace = previousTrace;
        contact = previousBody;
        inContact = previousContact;
    }
};
struct ContactScope {
    Trace previousTrace = trace;
    Body previousBody = contact;
    bool nested = inContact;
    ContactScope() {
        trace = {};
        contact = {};
        inContact = true;
    }
    ~ContactScope() {
        // Shared frame-tail milestones belong to the last confirmed top-level kill.
        if (nested || !trace.confirmed) trace = previousTrace;
        contact = previousBody;
        inContact = nested;
    }
};
inline bool changedContact(uint32_t id) {
    return inContact && contact.id == id && !current(contact);
}
inline bool reserveLine() {
    if (!trace.confirmed || !log || trace.lines >= lineLimit) return false;
    ++trace.lines;
    return true;
}
inline void mark(const char* step) {
    if (reserveLine())
        log("K2KILL364 step=%s target=%08x gen=%u seq=%u line=%u", step, trace.id, trace.generation, trace.sequence,
            trace.lines);
}
inline void confirmed(uint32_t id, uint32_t generation, uint32_t sequence) {
    if (!inContact || trace.confirmed) return;
    trace = {id, generation, sequence, 0, true};
    mark("death_confirmed");
}
inline void refused(const char* step, const Body& body, const char* reason) {
    if (inContact && trace.id == body.id && reserveLine())
        log("K2KILL364 refuse step=%s target=%08x gen=%u seq=%u line=%u cause=%s", step, trace.id, trace.generation,
            trace.sequence, trace.lines, reason);
}
template <class F> bool on_body(const Body& expected, const char* step, F operation) {
    __try {
        if (current(expected)) {
            operation();
            return true;
        }
        refused(step, expected, "body_changed");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        refused(step, expected, "native_fault");
    }
    return false;
}
}

#pragma once
//  LIVEKEEP01: intent survives native lifecycle waits; ownership still belongs to MODRT/DLG/VERT/B2HANDZ.
//  GPL-2.0-only. No native reads, save data, timers, input synthesis or coverage policy here.
#include <cstdint>
#include <cstdio>
#include <cstring>
namespace kja_livekeep {
using Log = void (*)(const char*, ...);
struct Frame {
    bool wanted = false, requested = false, pending = false, active = false;
    bool boundary = false, blocked = true, scene = false, armed = false, refused = false;
    uint32_t visit = 0;
    const char *module = "", *cls = "none", *why = "loading";
};
struct State {
    bool enabled = true, wanted = false, waiting = false, boundary_was = false, carrying = false, have_visit = false,
         held_visit = false;
    uint32_t visit = 0;
    char module[32]{}, from[32]{}, last_result[48]{};
    static void copy(char* out, size_t n, const char* text) { std::snprintf(out, n, "%s", text ? text : ""); }
    const char* current() const { return module[0] ? module : "none"; }
    void result(const char* value, Log log) {
        if (!std::strcmp(last_result, value)) return;
        copy(last_result, sizeof(last_result), value);
        if (log) log("LIVEKEEP01 resume module=%s result=%s", current(), value);
    }
    void observe(const Frame& f, Log log) {
        if (!enabled) return;
        const bool entry = f.module && *f.module && (!have_visit || f.visit != visit || std::strcmp(module, f.module));
        const bool boundary = f.boundary && !boundary_was;
        boundary_was = f.boundary;
        const bool on = f.wanted && !wanted;
        wanted = f.wanted;
        if (!wanted) {
            if (waiting || carrying || last_result[0]) result("off", log);
            waiting = carrying = false;
            held_visit = false;
        } else if (boundary) {
            copy(from, sizeof(from), current());
            carrying = waiting = true;
            held_visit = false;
            last_result[0] = 0;
            if (log) log("LIVEKEEP01 carry module=%s -> pending wanted=1 reason=%s", from, f.why);
        }
        if (entry) {
            const char* old = carrying ? from : current();
            if (wanted && log)
                log("LIVEKEEP01 carry module=%s -> %s wanted=1 reason=%s", old, f.module,
                    carrying ? "module_entry" : "visit_or_save_load");
            copy(module, sizeof(module), f.module);
            visit = f.visit;
            have_visit = true;
            held_visit = false;
            last_result[0] = 0;
            if (wanted) waiting = true;
            carrying = false;
        }
        if (!wanted) return;
        if (on) {
            waiting = true;
            held_visit = false;
            last_result[0] = 0;
        }
        if (f.refused) {
            char text[48];
            std::snprintf(text, sizeof(text), "held:%s", f.cls);
            result(text, log);
            waiting = carrying = false;
            held_visit = true;
            return;
        }
        if (held_visit) return; // a refusal ends this visit's attempt; a new visit or explicit ON may re-arm
        if (f.blocked && (f.requested || f.pending || f.active)) waiting = true;
        if (waiting && f.scene) result("scene", log);
    }
    bool defer_deadline(const Frame& f) const { return enabled && wanted && waiting && (!f.armed || f.blocked); }
    bool retry(const Frame& f) const {
        return enabled && wanted && waiting && !held_visit && !f.refused && f.armed && !f.blocked && !f.pending &&
               !f.active;
    }
    void finish(bool active, bool blocked, bool armed, bool fallback, Log log) {
        if (!enabled || !wanted || !waiting) return;
        if (fallback) {
            waiting = carrying = false;
            result("off", log);
            return;
        } // existing peer/ground failure remains authoritative
        if (active && !blocked && armed) {
            waiting = carrying = false;
            result("engaged", log);
        }
    }
    // A missing PC or a scene is not a failed native movement qualification.
    bool motion_context(bool valid, bool blocked) const { return !enabled || (valid && !blocked); }
};
} // namespace kja_livekeep

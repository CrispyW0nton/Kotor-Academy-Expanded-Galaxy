#pragma once
// Read-only CASTOBS01: native run evidence, never a native animation command.
#include "../../protocol/kja_force_map_FP02_v001.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
namespace kja_cast_observer {
constexpr unsigned MaxRuns = 64;
struct Context {
    uint32_t actor = 0, area = 0, epoch = 0, gob = 0;
    bool owned = false;
    uint32_t generation = 0;
    bool valid() const { return owned && actor && actor != 0x7f000000u && epoch && gob && generation; }
    bool operator==(const Context& b) const {
        return actor == b.actor && area == b.area && epoch == b.epoch && gob == b.gob && owned == b.owned &&
               generation == b.generation;
    }
};
struct Run {
    uint32_t token = 0, clip = 0, flags = 0;
    char name[33]{};
    float cursor = 0, weight = 0, length = 0, speed = 1;
    bool evaluated = false;
};
struct Snapshot {
    Context context{};
    uint64_t ms = 0;
    unsigned count = 0;
    bool valid = false, pose_evaluated = false;
    Run runs[MaxRuns]{};
};
inline bool throw_row(uint32_t row) {
    return row == 4u || row == 49u;
}
inline bool throw_clip(const char* name) {
    for (const char* s : {"throwsab", "throwsablp", "catchsab"})
        if (!std::strncmp(name, s, 33)) return true;
    return false;
}
inline bool crush_clip(const char* name) {
    return !std::strncmp(name, "forcecrush", 33);
}
inline bool known_clip(const char* name) {
    if (crush_clip(name)) return true;
    if (throw_clip(name)) return true;
    // Exact native names, animations_override.csv rows62..67. No hand/up alias inference.
    for (const char* s : {"castout1", "castout2", "castout3", "castoutlp1", "castoutlp2", "castoutlp3"})
        if (!std::strncmp(name, s, 33)) return true;
    return false;
}
inline bool supported_spell(uint32_t row) {
    if (throw_row(row) || row == 177u) return true;
    const uint32_t pose_row = row == 330u ? 25u : row;
    for (const auto& s : kja_force::spells)
        if (s.id == pose_row) return !s.disabled && s.route == kja_force::Lightning;
    return false;
}
inline bool usable(const Run& r) {
    return r.token && r.clip && known_clip(r.name) && std::isfinite(r.cursor) && r.cursor >= 0 &&
           std::isfinite(r.length) && r.length > .01f && r.length <= 30.f && r.cursor <= r.length + .001f &&
           std::isfinite(r.weight) && r.weight >= 0.f && r.weight <= 1.f && std::isfinite(r.speed) && r.speed > 0 &&
           r.speed <= 4.f && !(r.flags & ~0x5fu);
} // reject pending0x20, special0x100/0x200 and unknown flags
// Read(address,destination,bytes) must return false on inaccessible memory. Fixed x86 layout, matching flourish
// owned_run/sample_run. No pointer is dereferenced by this generic scanner.
template <class Read> bool snapshot(const Context& c, uint64_t ms, Read read, Snapshot& out) {
    out = {};
    out.context = c;
    out.ms = ms;
    if (!c.valid() || !ms) return false;
    auto get = [&](uint32_t base, uint32_t offset, void* dst, size_t n) {
        const uint64_t addr = uint64_t(base) + offset;
        return base && addr + n <= 0x100000000ull && read(uint32_t(addr), dst, n);
    };
    uint32_t count = 0, list = 0;
    if (!get(c.gob, 0xe0, &count, 4) || !get(c.gob, 0xdc, &list, 4) || count > MaxRuns || (!list && count))
        return false;
    for (unsigned i = 0; i < count; ++i) {
        Run r;
        if (!get(list, i * 4, &r.token, 4)) return false;
        if (!r.token) continue;
        if (!get(r.token, 0, &r.clip, 4) || !r.clip || !get(r.clip, 8, r.name, 32)) return false;
        r.name[32] = 0;
        if (!get(r.token, 4, &r.speed, 4) || !get(r.token, 8, &r.flags, 4) || !get(r.token, 0x10, &r.cursor, 4) ||
            !get(r.token, 0x14, &r.weight, 4) || !get(r.clip, 0x50, &r.length, 4))
            return false;
        out.runs[out.count++] = r;
    }
    out.valid = true;
    return true;
}
enum class Phase { Idle, Pending, Observed, Blending, Active, Ended };
enum class Reason {
    None,
    Unsupported,
    Rejected,
    Context,
    Fault,
    Expired,
    Missing,
    Ambiguous,
    Invalid,
    Stalled,
    Clock,
    Reset,
    Unqualified,
    Competing,
    NotEvaluated,
    CursorStep,
    NativeWeight,
    Transition,
    ReseedLimit
};
inline const char* name(Phase p) {
    static const char* n[] = {"idle", "pending", "observed", "blending", "active", "ended"};
    return n[unsigned(p)];
}
inline const char* name(Reason r) {
    static const char* n[] = {
        "none",        "unsupported",   "rejected",          "context",       "read_fault",
        "expired",     "missing",       "ambiguous",         "invalid",       "stalled",
        "clock",       "reset",         "unqualified",       "competing_run", "pose_not_evaluated",
        "cursor_step", "native_weight", "native_transition", "reseed_limit"};
    return n[unsigned(r)];
}
struct Settings {
    uint32_t pending_ms = 1500, stalled_ms = 150, blend_ms = 120, fade_ms = 120, max_ms = 8000;
    bool blend_qualified = false, native_throw = false;
};
struct State {
    Phase phase = Phase::Idle;
    Reason reason = Reason::None;
    float upper_weight = 0;
    uint32_t spell = ~0u;
    uint64_t serial = 0, revision = 0, started = 0, deadline = 0, last_ms = 0, progress_ms = 0, proven_ms = 0;
    Context context{};
    Run current{}, blocking{}, unmatched{};
    unsigned unmatched_count = 0;
    Snapshot before{};
    Settings settings{};
    bool seeded = false, proven = false, ever_proven = false;
    unsigned reseeds = 0;
    void transition(Phase p, Reason why) {
        if (phase != p || reason != why) ++revision;
        phase = p;
        reason = why;
    }
    void reset(Reason why = Reason::Reset) {
        upper_weight = 0;
        seeded = proven = ever_proven = false;
        transition(Phase::Ended, why);
    }
    // Capture 'before' immediately BEFORE dispatch. Arm only AFTER that dispatch returns accepted. Caller passes
    // existing spell/window helpers' row and duration; no engine pointer ownership.
    bool accepted(uint64_t cast_serial, uint32_t row, bool accepted_result, const Context& c, const Snapshot& baseline,
                  uint64_t now, uint32_t window_ms, const Settings& cfg = {}) {
        reset();
        spell = row;
        serial = cast_serial;
        context = c;
        settings = cfg;
        current = {};
        blocking = {};
        unmatched = {};
        unmatched_count = 0;
        before = {};
        reseeds = 0;
        if (!accepted_result) {
            reset(Reason::Rejected);
            return false;
        }
        if (!supported_spell(row) || (throw_row(row) != cfg.native_throw)) {
            reset(Reason::Unsupported);
            return false;
        }
        if (!cast_serial || !c.valid() || !(baseline.context == c)) {
            reset(Reason::Context);
            return false;
        }
        if (!baseline.valid || baseline.count > MaxRuns) {
            reset(Reason::Fault);
            return false;
        }
        if (!now || baseline.ms > now || now - baseline.ms > 100) {
            reset(Reason::Clock);
            return false;
        }
        if (!window_ms || !cfg.max_ms || cfg.max_ms > 8000 || !cfg.pending_ms || !cfg.stalled_ms || !cfg.blend_ms ||
            !cfg.fade_ms) {
            reset(Reason::Invalid);
            return false;
        }
        started = last_ms = now;
        deadline = now + std::min(window_ms, cfg.max_ms);
        if (deadline < now) {
            reset(Reason::Clock);
            return false;
        }
        before = baseline;
        progress_ms = proven_ms = 0;
        transition(Phase::Pending, Reason::None);
        return true;
    }
    bool episode_clip(const char* n) const {
        if (spell == 177u) return crush_clip(n);
        return settings.native_throw ? throw_clip(n) : known_clip(n) && !throw_clip(n) && !crush_clip(n);
    }
    bool fresh_for_cast(const Run& r) const {
        for (unsigned i = 0; i < before.count; ++i) {
            const auto& b = before.runs[i];
            if (r.token == b.token && r.clip == b.clip) return std::isfinite(b.cursor) && r.cursor + .00001f < b.cursor;
        }
        return true;
    }
    void reseed(const Run& r, uint64_t ms) {
        if (++reseeds > 8) {
            reset(Reason::ReseedLimit);
            return;
        }
        current = r;
        seeded = true;
        proven = false;
        proven_ms = 0;
        progress_ms = last_ms = ms;
        upper_weight = 0;
        transition(Phase::Observed, Reason::Transition); // never extends accepted-cast deadline
    }
    void observe(const Snapshot& s, uint64_t now, const Context& live) {
        const float previous_weight = upper_weight;
        upper_weight = 0;
        if (phase == Phase::Idle || phase == Phase::Ended) return;
        if (!live.valid() || !(live == context) || !(s.context == context)) {
            reset(Reason::Context);
            return;
        }
        if (!now || now < last_ms || s.ms > now || now - s.ms > 100 || s.ms < last_ms) {
            reset(Reason::Clock);
            return;
        }
        if (now >= deadline) {
            reset(Reason::Expired);
            return;
        }
        if (!s.valid || s.count > MaxRuns) {
            reset(Reason::Fault);
            return;
        }
        if (!ever_proven && now - started >= settings.pending_ms) {
            reset(Reason::NotEvaluated);
            return;
        }
        const Run* candidate = nullptr;
        unsigned candidate_index = 0;
        bool replacement = false;
        unmatched_count = 0;
        unmatched = {};
        for (unsigned i = 0; i < s.count; ++i) {
            const auto& r = s.runs[i];
            if (!episode_clip(r.name)) {
                if (!unmatched_count) unmatched = r;
                ++unmatched_count;
                continue;
            }
            if (!usable(r)) {
                reset(Reason::Invalid);
                return;
            }
            if (seeded) {
                if (r.token != current.token || r.clip != current.clip) continue;
            } else if (!fresh_for_cast(r))
                continue;
            if (candidate) {
                reset(Reason::Ambiguous);
                return;
            }
            candidate = &r;
            candidate_index = i;
        }
        // A native main/loop phase can replace the old run. Only a unique candidate which is itself new/restarted
        // relative to the pre-dispatch baseline may begin NEW proof.
        if (!candidate && seeded) {
            for (unsigned i = 0; i < s.count; ++i) {
                const auto& r = s.runs[i];
                if (!episode_clip(r.name) || !fresh_for_cast(r)) continue;
                if (candidate) {
                    reset(Reason::Ambiguous);
                    return;
                }
                candidate = &r;
                candidate_index = i;
                replacement = true;
            }
        }
        if (!candidate) {
            if (seeded) {
                reset(Reason::Missing);
                return;
            }
            last_ms = s.ms;
            if (now - started >= settings.pending_ms) reset(Reason::Missing);
            return;
        }
        // Exact EXE 004E1D40 evaluates last index down to0 (source evidence in README). Lower-priority bases at greater
        // indices evaluate first; the fully weighted native cast replaces their keyed channels. A smaller-index run
        // evaluates AFTER the cast, so conservatively refuse its contribution without guessing its node coverage.
        for (unsigned i = 0; i < candidate_index; ++i) {
            const auto& other = s.runs[i];
            if (other.flags & 0x20u) continue; // evaluator skips pending runs, independently of weight
            if (!std::isfinite(other.weight) || other.weight < 0 || other.weight > .001f) {
                blocking = other;
                reset(Reason::Competing);
                return;
            }
        }
        if (replacement) {
            reseed(*candidate, s.ms);
            return;
        }
        if (!seeded) {
            current = *candidate;
            seeded = true;
            progress_ms = s.ms;
            last_ms = s.ms;
            transition(Phase::Observed, candidate->weight < .999f ? Reason::NativeWeight : Reason::None);
            return;
        }
        if (std::strncmp(current.name, candidate->name, 33) || current.flags != candidate->flags ||
            current.length != candidate->length) {
            reset(Reason::Invalid);
            return;
        }
        bool wrapped = false;
        if (candidate->cursor + .00001f < current.cursor) {
            // Accept one forward wrap only if its total advance fits the measured cadence.
            const double advance = double(current.length) - current.cursor + candidate->cursor;
            const double limit = double(s.ms - last_ms) * .001 * std::max(current.speed, candidate->speed) + .05;
            if ((current.flags & 1u) || s.ms <= last_ms || advance <= 0 || advance > limit) {
                reset(Reason::Invalid);
                return;
            }
            if (!candidate->evaluated) {
                reseed(*candidate, s.ms);
                return;
            }
            wrapped = true; // same evaluated run, mathematically legal cadence: not a new cast
        }
        // Cull and skin can sample the very same evaluated frame. Reuse only that exact result after all current
        // context/fault/deadline/competitor checks above.
        if ((s.pose_evaluated || candidate->evaluated) && s.ms == last_ms && candidate->cursor == current.cursor &&
            candidate->weight == current.weight && candidate->length == current.length &&
            candidate->speed == current.speed) {
            upper_weight = previous_weight;
            return;
        }
        // Native Animate advances cursor by dt*run.speed. Allow50ms sampling skew, never an arbitrarily large jump in a
        // single frame; legal wraps were handled above.
        const double max_step = double(s.ms - last_ms) * .001 * std::max(current.speed, candidate->speed) + .05;
        if (!wrapped && double(candidate->cursor) - current.cursor > max_step) {
            reset(Reason::CursorStep);
            return;
        }
        const bool advanced = s.ms > last_ms && (wrapped || candidate->cursor > current.cursor + .00001f);
        if (advanced) progress_ms = s.ms;
        if (now - progress_ms >= settings.stalled_ms) {
            reset(Reason::Stalled);
            return;
        }
        // Finite native fade-in/out is legitimate, including weight0. It is not enough evidence without a passive
        // evaluator receipt. With a receipt, native locals are the actual weighted native result, and may be preserved
        // during native fade-in.
        if (candidate->weight <= 0.f || (!candidate->evaluated && candidate->weight < .999f)) {
            proven = false;
            proven_ms = 0;
            current = *candidate;
            last_ms = s.ms;
            transition(Phase::Observed, Reason::NativeWeight);
            return;
        }
        // Animate can advance cursors while skipping controller evaluation (local_19==0). Caller must supply actual
        // native pose-motion/evaluator evidence, not just callback entry. A static keyed hold can have no measurable
        // motion. Yield now without claiming proof, but permit later genuine motion to establish a NEW fade-in during
        // this same episode.
        if (!s.pose_evaluated && !candidate->evaluated) {
            proven = false;
            proven_ms = 0;
            current = *candidate;
            last_ms = s.ms;
            transition(Phase::Observed, Reason::NotEvaluated);
            return;
        }
        if (advanced && !proven) {
            proven = ever_proven = true;
            proven_ms = s.ms;
        }
        current = *candidate;
        last_ms = s.ms;
        if (!proven) return;
        if (!settings.blend_qualified) {
            transition(Phase::Observed, Reason::Unqualified);
            return;
        }
        const float in = std::min(1.f, float(now - proven_ms) / float(settings.blend_ms));
        const float out = std::min(1.f, float(deadline - now) / float(settings.fade_ms));
        // A proven native loop is continuous at its wrap; only one-shots fade at clip end. Missing evaluator receipts
        // retain the previous conservative behavior.
        const float remaining = (candidate->evaluated && !(current.flags & 1u))
                                    ? float(settings.fade_ms)
                                    : std::max(0.f, (current.length - current.cursor) * 1000.f);
        // An observed, prioritized Crush frame already carries its authored native transition. Preserve its keyed upper
        // body while JA supplies movement and lower-body support.
        upper_weight =
            spell == 177u && candidate->evaluated
                ? 1.f
                : std::clamp(std::min({in, out, remaining / settings.fade_ms}) * std::min(1.f, current.weight), 0.f,
                             1.f);
        transition(upper_weight >= .999f ? Phase::Active : Phase::Blending, Reason::None);
    }
};
// At most4 log samples/s, with phase/reason revision transitions prioritized; no per-frame flood. Caller prints bounded
// current/blocking/unmatched names, flags, cursor, weight and serial.
struct TelemetryGate {
    uint64_t at = 0, revision = ~0ull;
    bool due(const State& s, uint64_t now) {
        if (at && now >= at && now - at < 250) return false;
        if (at && now >= at && now - at < 1000 && revision == s.revision) return false;
        at = now;
        revision = s.revision;
        return true;
    }
};
} // namespace kja_cast_observer

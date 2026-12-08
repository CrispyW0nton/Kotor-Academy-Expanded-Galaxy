#pragma once
#include <cstdint>
#include <cmath>
namespace kja_fprifle {
// Unavailable is not equivalent to a sampled false ADS input. Native integration currently supplies unavailable: KJA
// rifle alt fire is a feat, not ADS.
enum class Aim { unavailable, ready, aimed };
enum class Clip { idle, fire, aim_in, aim, aimfire, aim_out };
inline const char* name(Clip c) {
    switch (c) {
        case Clip::idle: return "fp_idle";
        case Clip::fire: return "fp_fire";
        case Clip::aim_in: return "fp_aim_in";
        case Clip::aim: return "fp_aim";
        case Clip::aimfire: return "fp_aimfire";
        case Clip::aim_out: return "fp_aim_out";
    }
    return nullptr;
}
inline const char* name(Clip c, bool pistol) {
    if (!pistol) return name(c);
    switch (c) {
        case Clip::idle: return "fp_pst_idle";
        case Clip::fire: return "fp_pst_fire";
        case Clip::aim_in: return "fp_pst_aim_in";
        case Clip::aim: return "fp_pst_aim";
        case Clip::aimfire: return "fp_pst_aimfire";
        case Clip::aim_out: return "fp_pst_aim_out";
    }
    return nullptr;
}
inline float duration(Clip c) {
    return c == Clip::idle ? 2.f : c == Clip::aim ? 1.f : (c == Clip::fire || c == Clip::aimfire) ? .4f : .3f;
}
inline bool one_shot(Clip c) {
    return c != Clip::idle && c != Clip::aim;
}
// Retail PlayAnimation: 0x40 forces fresh run even for same clip; 2 removes native blend (the transition is authored);
// 1 means one-shot, NOT loop.
inline unsigned flags(Clip c) {
    return 0x42u | (one_shot(c) ? 1u : 0u);
}
struct Command {
    Clip clip = Clip::idle;
    bool play = false;
};
class Motion {
    Clip clip_ = Clip::idle;
    float elapsed_ = 0;
    uint64_t seen_ = 0;
    bool active_ = false;

public:
    void reset() {
        clip_ = Clip::idle;
        elapsed_ = 0;
        seen_ = 0;
        active_ = false;
    }
    Clip current() const { return clip_; }
    float elapsed() const { return elapsed_; }
    Command step(bool visible, bool paused, Aim aim, uint64_t shot, float dt, bool fresh_shot = false) {
        Command out{clip_, false};
        if (!visible || !std::isfinite(dt) || dt < 0) {
            reset();
            return out;
        }
        const bool first = !active_;
        if (first) {
            active_ = true;
            clip_ = Clip::idle;
            elapsed_ = 0;
            seen_ = shot;
            out = {clip_, true};
        }
        // Drain rather than queue events while paused; preserve the displayed pose.
        if (paused) {
            seen_ = shot;
            return out;
        }
        const bool fired = (first && fresh_shot && shot != 0) || shot != seen_;
        seen_ = shot;
        const bool wanted = aim == Aim::aimed;
        Clip next = clip_;
        if (fired) {
            // Interrupted transitions use their entry pose until completed. No synthetic catch-up shots; multiple accepted
            // events before one draw coalesce visually.
            const bool aimed = clip_ == Clip::aim || clip_ == Clip::aimfire || clip_ == Clip::aim_out;
            next = aimed ? Clip::aimfire : Clip::fire;
            out.play = true;
        } else if (one_shot(clip_) && elapsed_ + 1e-6f >= duration(clip_)) {
            next = (clip_ == Clip::aim_in || clip_ == Clip::aimfire) ? Clip::aim : Clip::idle;
        }
        // Finish the current authored one-shot before a changed aim request, avoiding jumping between mismatched transition
        // endpoints. Holster/owner loss cancels.
        if (!fired && !one_shot(next)) {
            if (next == Clip::idle && wanted)
                next = Clip::aim_in;
            else if (next == Clip::aim && !wanted)
                next = Clip::aim_out;
        }
        if (next != clip_ || out.play) {
            clip_ = next;
            elapsed_ = 0;
            out = {clip_, true};
        } else
            out.clip = clip_;
        elapsed_ += dt > .1f ? .1f : dt;
        return out;
    }
};
// Latest-event presentation latch. The owner snapshot is supplied by the native capture and compared before delivery;
// no pointer or gameplay authority crosses this helper. Exact serial arithmetic supports sequence wrap, rejects
// duplicates.
template <class Snapshot> class ShotLatch {
    Snapshot key_{};
    uint64_t session_ = 0, serial_ = 0, when_ = 0;
    uint32_t epoch_ = 0, sequence_ = 0;
    bool baseline_ = false, pending_ = false;

public:
    unsigned accepted = 0, coalesced = 0, rejected = 0;
    void clear() {
        key_ = {};
        session_ = 0;
        epoch_ = sequence_ = 0;
        baseline_ = pending_ = false;
    }
    bool submit(const Snapshot& s, uint64_t session, uint32_t epoch, uint32_t seq, uint64_t now) {
        if (!s.valid() || !session || !epoch || !now) {
            ++rejected;
            return false;
        }
        if (!baseline_ || session != session_ || epoch != epoch_ || !key_.same_content(s)) {
            key_ = s;
            session_ = session;
            epoch_ = epoch;
            baseline_ = true;
            pending_ = false;
            sequence_ = seq;
        } else {
            const uint32_t delta = seq - sequence_;
            if (!delta || delta > 0x7fffffffu) {
                ++rejected;
                return false;
            }
            sequence_ = seq;
        }
        if (pending_) ++coalesced;
        pending_ = true;
        when_ = now;
        ++serial_;
        if (!serial_) ++serial_;
        ++accepted;
        return true;
    }
    uint64_t take(const Snapshot& s, uint64_t session, uint32_t epoch, bool visible, bool paused, uint64_t previous,
                  uint64_t now) {
        if (!visible || paused || session != session_ || epoch != epoch_ || !key_.same_content(s)) {
            pending_ = false;
            return previous;
        }
        if (!pending_) return previous;
        if (now < when_ || now - when_ > 100) {
            pending_ = false;
            return previous;
        }
        pending_ = false;
        return serial_;
    }
};
}

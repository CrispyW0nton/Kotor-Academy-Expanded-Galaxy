//  GPL-2.0-only, like OpenJK.
#pragma once
#include <cstdint>
#include <limits>
namespace kja_gunslinger {
// Separate mapping Local\\EGTEST01_v002.KotorJABridge.draw.v1. INPUT02b's48-byte schema remains untouched. Transport
// creation is deliberately not in this core.
constexpr uint32_t magic = 0x3152444b, version = 1;
struct Identity {
    uint32_t producer = 0, epoch = 0, actor = 0, revision = 0, right = 0, left = 0;
    bool valid() const {
        return producer && epoch && actor && actor != 0x7f000000u && revision && right && right != 0x7f000000u &&
               left != 0x7f000000u;
    }
    bool operator==(const Identity& b) const {
        return producer == b.producer && epoch == b.epoch && actor == b.actor && revision == b.revision &&
               right == b.right && left == b.left;
    }
};
#pragma pack(push, 8)
struct DrawEvent {
    uint32_t seq = 0, tag = magic, schema = version, bytes = sizeof(DrawEvent);
    uint64_t serial = 0, accepted_qpc = 0;
    Identity owner{};
    uint32_t reason = 0, reserved = 0;
};
#pragma pack(pop)
static_assert(sizeof(DrawEvent) == 64, "GUNSL01 independent x86/x64 ABI");
enum class Reason : uint32_t { none = 0, explicit_x = 1, toggle_one = 2 };
class DrawProducer {
    Identity owner_{};
    uint64_t serial_ = 0;
    DrawEvent latest_{};

public:
    void reset() {
        owner_ = {};
        latest_ = {};
    } // serial is never recycled in a producer
    const DrawEvent& latest() const { return latest_; }
    bool step(const Identity& owner, uint64_t now, bool before, bool after, bool eligible, bool busy, Reason reason) {
        if (!owner.valid() || !now) {
            reset();
            return false;
        }
        if (!(owner == owner_)) {
            owner_ = owner;
            latest_ = {};
            latest_.owner = owner;
            return false;
        }
        // Called around the ACTUAL state.step result, after seed/equipment setup. Initialization, weapon swap or drawn=true
        // heartbeat cannot become a draw.
        if (before || !after || !eligible || busy || (reason != Reason::explicit_x && reason != Reason::toggle_one))
            return false;
        if (serial_ == std::numeric_limits<uint64_t>::max()) {
            reset();
            return false;
        }
        latest_ = {};
        latest_.owner = owner;
        latest_.serial = ++serial_;
        latest_.accepted_qpc = now;
        latest_.reason = uint32_t(reason);
        return true;
    }
};
class DrawConsumer {
    Identity owner_{};
    uint64_t armed_ = 0, seen_ = 0;

public:
    void arm(const Identity& owner, uint64_t now) {
        owner_ = owner;
        armed_ = now;
        seen_ = 0;
    }
    void clear() {
        owner_ = {};
        armed_ = seen_ = 0;
    }
    bool take(const DrawEvent& e, uint64_t now, uint64_t frequency, bool allowed) {
        if (e.tag != magic || e.schema != version || e.bytes != sizeof(e) || e.reserved || !e.owner.valid() ||
            !(e.owner == owner_) || !owner_.valid() || !armed_ || !frequency)
            return false;
        if (e.serial <= seen_) return false;
        seen_ = e.serial; // refused fresh event is not deferred
        if (!allowed || e.reason < 1 || e.reason > 2 || !e.accepted_qpc || e.accepted_qpc <= armed_ ||
            e.accepted_qpc > now || now - e.accepted_qpc > frequency / 4)
            return false;
        return true;
    }
};
struct Run {
    uintptr_t gob = 0, model = 0, root = 0, run = 0, clip = 0;
    uint32_t generation = 0;
    bool valid() const { return gob && model && root && run && clip && generation; }
    bool operator==(const Run& b) const {
        return gob == b.gob && model == b.model && root == b.root && run == b.run && clip == b.clip &&
               generation == b.generation;
    }
};
// A handshake for presentation ownership, never attack/input authority. The caller executes/acknowledges exact-run
// removal before starting another run.
class ReadyHandoff {
    enum class State { ready, yield_pending, action };
    State state_ = State::ready;
    Identity owner_{};
    Run ready_{}, action_{};
    bool fault_ = false;

public:
    enum class Command { none, release_ready, release_action };
    void reset(const Identity& owner) {
        owner_ = owner;
        state_ = State::ready;
        ready_ = action_ = {};
        fault_ = false;
    }
    bool faulted() const { return fault_; }
    bool action_allowed() const {
        return owner_.valid() && !fault_ && state_ == State::yield_pending && !ready_.valid();
    }
    bool ready_allowed() const { return owner_.valid() && !fault_ && state_ == State::ready; }
    Command request(const Identity& owner, const Run& ready, bool ready_firing, bool new_fire, bool quiet,
                    bool blocked) {
        if (!(owner == owner_) || !owner.valid()) {
            reset(owner);
            return Command::none;
        }
        if (fault_) return Command::none;
        const bool cancel = new_fire || ready_firing || !quiet || blocked;
        if (state_ == State::action) return cancel ? Command::release_action : Command::none;
        if (cancel) {
            state_ = State::ready;
            ready_ = {};
            return Command::none;
        }
        if (state_ == State::yield_pending) return ready_.valid() ? Command::release_ready : Command::none;
        if (!ready_firing && ready.valid()) {
            ready_ = ready;
            state_ = State::yield_pending;
            return Command::release_ready;
        }
        return Command::none;
    }
    bool released_ready(const Run& observed, bool unique_owned, bool removal_confirmed) {
        if (state_ != State::yield_pending || !ready_.valid() || !(observed == ready_) || !unique_owned ||
            !removal_confirmed) {
            fault_ = true;
            return false;
        }
        ready_ = {};
        return true;
    }
    bool started(const Run& actual, bool unique_owned) {
        if (!action_allowed() || !actual.valid() || !unique_owned) {
            fault_ = true;
            return false;
        }
        action_ = actual;
        state_ = State::action;
        return true;
    }
    bool released_action(const Run& observed, bool unique_owned, bool removal_confirmed) {
        if (state_ != State::action || !(observed == action_) || !unique_owned || !removal_confirmed) {
            fault_ = true;
            return false;
        }
        action_ = {};
        state_ = State::ready;
        return true;
    }
};
}

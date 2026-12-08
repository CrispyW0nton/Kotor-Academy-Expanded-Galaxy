#pragma once
// Non-mutating native-panel handoff. This never advances quest state or touches inventory. Host must acknowledge the
// request before arming and finalize later.
#include "saber_gui_core_SABERGUI02_v001.h"
namespace kja_sbr2_route {
struct Request {
    uint64_t ticket = 0, load_generation = 0;
    uint32_t pc = 0, carrier = 0;
    int state = 0;
    bool enabled = false, preflight = false;
    bool restrict_crystals = false;
    std::array<int, 10> crystals{};
    kja_sabergui::Design seed;
};
enum class Outcome { none, accepted, cancelled };
struct Result {
    Request request;
    Outcome outcome = Outcome::none;
    kja_sabergui::Design design;
};
class Route {
    Request request_{};
    Result result_{};
    uintptr_t owner_ = 0;
    bool armed_ = false, open_ = false;

public:
    bool arm(const Request& r) {
        if (armed_ || open_ || result_.outcome != Outcome::none || !r.enabled || !r.preflight || !r.ticket || !r.pc ||
            !r.carrier)
            return false;
        if (r.state != 3) return false; // native host must disarm state1 AND state2 watchdogs first
        request_ = r;
        armed_ = true;
        return true;
    }
    bool ready() const { return armed_ && !open_ && result_.outcome == Outcome::none; }
    const Request& request() const { return request_; }
    bool bind_owner(uintptr_t owner) {
        if (!owner || !ready() || (owner_ && owner_ != owner)) return false;
        owner_ = owner;
        return true;
    }
    bool begin(uintptr_t owner) {
        if (!bind_owner(owner)) return false;
        open_ = true;
        return true;
    }
    bool pending() const { return armed_ || open_ || result_.outcome != Outcome::none; }
    bool cancel_owner(uintptr_t owner) {
        if (!owner || owner_ != owner || (!armed_ && !open_) || result_.outcome != Outcome::none) return false;
        result_ = {request_, Outcome::cancelled, {}};
        open_ = false;
        armed_ = false;
        return true;
    }
    bool matches(uint64_t ticket, uintptr_t owner) const {
        return open_ && request_.ticket == ticket && owner_ == owner;
    }
    bool accept(uint64_t ticket, uintptr_t owner, const kja_sabergui::Catalog& c, const kja_sabergui::Design& d) {
        if (!matches(ticket, owner)) return false;
        std::vector<kja_sabergui::Item> resolved;
        if (!kja_sabergui::resolve(c, d, resolved)) return false;
        result_ = {request_, Outcome::accepted, d};
        open_ = false;
        armed_ = false;
        return true;
    }
    bool cancel(uint64_t ticket, uintptr_t owner) {
        if (request_.ticket != ticket) return false;
        return cancel_owner(owner);
    }
    // Construction failed before a panel became live: retain the request for retry.
    void construction_failed(uint64_t ticket, uintptr_t owner) {
        if (matches(ticket, owner)) {
            open_ = false;
        }
    }
    bool take(uint64_t generation, uint32_t pc, Result& out) {
        if (result_.outcome == Outcome::none) return false;
        if (result_.request.load_generation != generation || result_.request.pc != pc) {
            invalidate();
            return false;
        }
        out = result_;
        invalidate();
        return true;
    }
    void invalidate() {
        request_ = Request{};
        result_ = Result{};
        owner_ = 0;
        armed_ = false;
        open_ = false;
    }
};
} // namespace kja_sbr2_route

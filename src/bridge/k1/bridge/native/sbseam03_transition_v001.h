// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <cstdint>
#include <string_view>

namespace sbseam03 {

enum class Beat { none, taris, peragus };
enum class Host { k1, k2 };
enum class Outcome { pending, victory, failed, quit };
enum class Action { original, wait, retry, continueOnce, abandon, ignored };

struct Edge {
    Host host;
    std::string_view from;
    std::string_view to;
    std::string_view waypoint;
    std::string_view movies; // Ordered native queue, or "none"; captured before retirement.
};

constexpr Beat beat(const Edge& e)
{
    if (e.host == Host::k1 && e.from == "stunt_07" && e.to == "m12ab") return Beat::taris;
    if (e.host == Host::k2 && e.from == "003ebo" && e.to == "201tel") return Beat::peragus;
    return Beat::none;
}

constexpr bool eligible(const Edge& e, bool option, bool armed, std::string_view waypoint,
                        std::string_view movies)
{
    return option && armed && beat(e) != Beat::none && !waypoint.empty() && !movies.empty() &&
        (waypoint == "none" ? e.waypoint.empty() : waypoint == e.waypoint) && movies == e.movies;
}

// The key is ephemeral IPC identity. The engine still owns the live transition
// and its normal save slots. Every attempt gets a new visit and launch ticket.
class Interlude {
public:
    Action offer(bool admitted, std::uint64_t transition)
    {
        if (phase_ != Phase::fresh) return Action::ignored;
        if (!admitted || !transition) {
            phase_ = Phase::closed;
            return Action::original;
        }
        transition_ = transition;
        visit_ = 1;
        phase_ = Phase::running;
        return Action::wait;
    }

    Action result(std::uint64_t transition, std::uint64_t visit, Outcome outcome)
    {
        if (phase_ != Phase::running || transition != transition_ || visit != visit_)
            return Action::ignored;
        if (outcome == Outcome::pending) return Action::wait;
        if (outcome == Outcome::failed) {
            phase_ = Phase::retry;
            return Action::retry;
        }
        phase_ = Phase::closed;
        return outcome == Outcome::victory ? Action::continueOnce : Action::abandon;
    }

    Action restart(bool retry)
    {
        if (phase_ != Phase::retry) return Action::ignored;
        if (!retry || visit_ == UINT64_MAX) {
            phase_ = Phase::closed;
            return Action::abandon;
        }
        ++visit_;
        phase_ = Phase::running;
        return Action::wait;
    }

    std::uint64_t visit() const { return visit_; }

private:
    enum class Phase { fresh, running, retry, closed };
    Phase phase_ = Phase::fresh;
    std::uint64_t transition_ = 0;
    std::uint64_t visit_ = 0;
};

} // namespace sbseam03

#pragma once
#include <stdint.h>

namespace kja_gh22 {

struct ApproachScope {
    uint32_t host = 0;
    uint32_t area = 0;
    uint32_t leader = 0;
    uint32_t session = 0;
};

constexpr bool same_approach(const ApproachScope& released, const ApproachScope& current) {
    return released.host != 0 && released.session != 0 && released.host == current.host &&
           released.area == current.area && released.leader == current.leader && released.session == current.session;
}

constexpr bool waive_approach_backoff(const ApproachScope& released, const ApproachScope& current, bool live_selected,
                                      bool exact_release_ack, bool same_party_actor) {
    return same_approach(released, current) && live_selected && exact_release_ack && same_party_actor;
}

} // namespace kja_gh22

//  SPDX-License-Identifier: GPL-2.0-only
#pragma once

namespace kja::taris_return181 {

inline void beforeLehon(sboption01::Options options) {
    constexpr char script[] = "c72409133c5a854ba74119076e727e637d5dfbda646f835d2b188dd919b8006e";
    if (!provider(game / L"Override/k_ren_unkturret.ncs", script) ||
        !provider(game / L"modules/stunt_34.mod", "e0ee8d03ab08d742339d63284ea31ab91e2a37e0fe531feb68396ba0a851d100") ||
        !provider(game / L"modules/ebo_m41aa.mod",
                  "a40baafcb9e884b2cef8b4cf5b3642bf7d470c6880373feea504b3b39b4d832f") ||
        !provider(game / L"movies/11a.bik", "13fb5684416cf6dda8188476be125c610806c4cae5b3f787b0648edbaeb71fa7") ||
        !provider(game / L"movies/05_8a.bik", "30f4f6b4d3dba65d5f7c0b20b8e641788b0ac928b996907b7db6cd2f0366f56a"))
        return;
    const auto visits = flight::fs::path(flight::campaignVisitRoot(taris_return181::game));
    if (!flight::safePath(visits) || !flight::noReparseParents(visits) || !flight::directory(visits)) return;
    const auto transition = ++serial;
    if (!transition) return;
    const flight::PackPin selected{L"content/packs/authored/k1.unknown_world_arrival.v1.zip",
                                   flight_pins306::k1_unknown_world_arrival_v1_pack,
                                   flight_pins306::k1_unknown_world_arrival_v1_scene};
    auto mounted = product(game, launchNonce, &selected);
    if (mounted)
        attempt(std::move(mounted), visits, {transition, 1}, options, flight::camp::Story::lehon, "stunt_35", script,
                1);
}

} // namespace kja::taris_return181

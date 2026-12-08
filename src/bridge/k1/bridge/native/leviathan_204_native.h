//  SPDX-License-Identifier: GPL-2.0-only
#pragma once

namespace kja::taris_return181 {

inline void beforeLeviathan(sboption01::Options options) {
    constexpr char script[] = "e3deab31b1e07b25b83ce586ab04f80abf4679817abc2686c6c2bf3620d5a765";
    if (GetFileAttributesW((game / L"Override/k_plev_hangarcs1.ncs").c_str()) != INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesW((game / L"Override/lev40_hangardlg.dlg").c_str()) != INVALID_FILE_ATTRIBUTES ||
        !provider(game / L"modules/lev_m40ac.mod",
                  "922292d5a7f4ea15ba033fc40ccaa6418d7ecaf3b28a59572f5a1458e1a1c057") ||
        !provider(game / L"modules/ebo_m40ad.mod",
                  "29293248e2d652ece632fba0a649c035c215483001a59ad9cd9de9853e4253b2") ||
        !provider(game / L"movies/17a.bik", "0905bd0c9d3f13e5e798d34af6ac14fb491a396d3d0502f43fbc2ba802b35bdf") ||
        !provider(game / L"movies/11a.bik", "13fb5684416cf6dda8188476be125c610806c4cae5b3f787b0648edbaeb71fa7") ||
        !provider(game / L"movies/11b.bik", "fa2e23442cef38bc9e02e395c3653080cfdc2d7f8d630bf5a470aa4fcecc4022"))
        return;
    const flight::fs::path visits(flight::campaignVisitRoot(taris_return181::game));
    if (!flight::safePath(visits) || !flight::noReparseParents(visits) || !flight::directory(visits)) return;
    const flight::PackPin pack{L"content/packs/authored/k1.leviathan_escape.v1.zip",
                               flight_pins306::k1_leviathan_escape_v1_pack,
                               flight_pins306::k1_leviathan_escape_v1_scene};
    const auto transition = ++serial;
    if (!transition) return;
    auto mounted = product(game, launchNonce, &pack);
    if (mounted)
        attempt(std::move(mounted), visits, {transition, 1}, options, flight::camp::Story::leviathan, "ebo_m40ad",
                script, 1);
}

} // namespace kja::taris_return181

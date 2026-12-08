//  SPDX-License-Identifier: GPL-2.0-only
#pragma once

namespace kja::galaxy_travel204 {

inline constexpr char turretLoaderSha[] = "fefb4cc5be1c29cf5dd1c05c0142281e0c9549fff1aed48fa1ba77eb59069c73";
inline constexpr char hkActionSha[] = "072bfefee76753b20cf3c134e642c84c16bdcba42024c4b7622cd482310a65fd";
inline bool turretEnabled = false;

struct HkVisit {
    Address source{};
    LONG load{};
    bool attempted{};
};
inline HkVisit turret;

inline bool turretProviders() {
    using taris_return181::game;
    using taris_return181::provider;
    return provider(game / L"Override/k_pebo_mgload.ncs", turretLoaderSha) &&
           provider(game / L"modules/m12ab.mod", "ff0ee86173bd2d27624a230a88064245c27869960f56cff3d65c3566af813fab") &&
           provider(game / L"Override/k_ren_turret.ncs",
                    "057a613736986ece1b5fdbd64e4ef619ce4a302bfeea8fcc4e903afb978b0249");
}

inline bool hkProviders() {
    using taris_return181::game;
    using taris_return181::provider;
    return provider(game / L"Override/k_act_hk47simul.ncs", hkActionSha) &&
           provider(game / L"Override/k_hhkd_dialog.dlg",
                    "30f03ac8708b8b03f7a191ab4cd92547afb0a15e93789efd4344dd62be6bad78") &&
           provider(game / L"modules/ebo_m12aa.mod",
                    "09c8a85c7c83d35786e917cc8d2793a66f46078dc98c23bd75b77c489700078a");
}

inline void observeTurret(const Address* args) {
    if (!turretEnabled || args[0] != sblive02::dialogueCall + sizeof(sblive02::dialogueBefore)) return;
    std::string script;
    if (!native::readString(args[1], script) || script != "k_act_hk47simul") return;
    Address app{}, server{};
    const auto module = currentModule(app, server);
    std::string name;
    if (!module || !native::readString(module + 0x5c, name, true) || name != "ebo_m12aa") return;

    const auto load = taris_return181::currentDepartureLoad();
    if (turret.source != module || turret.load != load) turret = {module, load, false};
}

inline bool turretEdge(const HkVisit& visit, Address globals) {
    Address app{}, server{};
    std::string name;
    return visit.source && taris_return181::currentDepartureLoad() == visit.load &&
           currentModule(app, server) == visit.source && globals == server + 0x100fc &&
           native::readString(visit.source + 0x5c, name, true) && name == "ebo_m12aa";
}

inline unsigned char playTurret(Address globals) {
    // Older saved m12ab loaders still read this mailbox. They take the retail path.
    const auto visit = turret;
    if (!turretEdge(visit, globals)) return 0;
    if (visit.attempted) return 3;
    const auto options = sboption01::current();
    if (sblive02::qualification.hold || !options.kja_space_battles_enabled() || !inActionMode || !inActionMode() ||
        readBool(globals, "K_HK47_SIMULATION") != 0 || !turretProviders() || !hkProviders())
        return 0;
    turret.attempted = true;
    const flight::PackPin pack{L"content/packs/authored/k1.hk47_simulation.v1.zip",
                               flight_pins306::k1_hk47_simulation_v1_pack, flight_pins306::k1_hk47_simulation_v1_scene};
    using namespace taris_return181;
    const auto visits = flight::fs::path(flight::campaignVisitRoot(taris_return181::game));
    if (!flight::safePath(visits) || !flight::noReparseParents(visits) || !flight::directory(visits)) return 0;
    space_hold355::Screen screen355{flight::ownedWindow(port)};
    auto mounted = space_hold355::checked(port, "k1.hk47_simulation.v1", [root = game, nonce = launchNonce, pack]() {
        return product(root, nonce, &pack);
    });
    const auto transition = ++serial;
    const bool won = mounted && transition &&
                     attempt(std::move(mounted), visits, {transition, 1}, options, flight::camp::Story::hkSimulation,
                             "ebo_m12aa", hkActionSha, partyLevel ? static_cast<unsigned>(partyLevel()) : 1u);
    if (!turretEdge(visit, globals) || turret.source != visit.source || turret.load != visit.load) return 3;
    const bool direct = won && turretProviders() && hkProviders();
    if (report)
        report("ONDTURRET50 route=hk47 outcome=%s next=%s", direct ? "win" : "fallback",
               direct ? "ebo_m12aa/K_MINI_GAME" : "m12ab");
    return direct ? 1 : 0;
}

} // namespace kja::galaxy_travel204

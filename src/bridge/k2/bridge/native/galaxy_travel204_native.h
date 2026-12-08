//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "travel368_policy.h"

namespace kja::galaxy_travel204 {

namespace native = sbseam03::native;
namespace flight = kja::space_return;
using native::Address;
using StoryKey = flight::camp::Key;
inline constexpr Address markerCall = 0x0067dc45;
inline constexpr Address stockGet = 0x00654860;
// SLAMHELD242 hooks the same call first. Only its exact function may be the previous owner.
inline Address knownPrevious = 0;
inline Address chainGet = stockGet;
inline constexpr std::array<unsigned char, 5> stockBytes{0xe8, 0x16, 0x6c, 0xfd, 0xff};
inline constexpr char scriptSha[] = "a7150803540f1e0d3373ae7af21f8f0d3ab4458b8dac02098eb4fedaba291d0f";
inline constexpr char catalogSha[] = "179ab449d6740ba57f5430c42cfa013e0088a7f14a808e41f77d5d4c144bf331";
inline constexpr char telosCatalogSha[] = "f62eabca9c5c9be5cf5981153e809b6adb967e5e6adf853885a4b073fd7acc65";
inline constexpr char galaxyOnlyCatalogSha[] = "d9cf03250f84992b04d080459dc3b2029ecd5a399eee9a2bd15c694cb37e7d74";
inline bool galaxyCatalog(const flight::fs::path& path) {
    return telos_return203::lockFile(path, telosCatalogSha) || telos_return203::lockFile(path, catalogSha) ||
           telos_return203::lockFile(path, galaxyOnlyCatalogSha);
}
inline constexpr char mapSha[] = "d0da851057405976beb8534cc4668747b7e3cc559e4a4e1b4491805e208a903c";
inline void s355(const char* where, int step) {
    if (sblive02::reporter) sblive02::reporter("SPACE355 stop %s step=%d", where, step);
}
inline bool (*inActionMode)() = nullptr;
inline int (*partyLevel)() = nullptr;
inline bool installed = false;
inline bool galaxyEnabled = false;
inline bool telosEnabled = false;
inline Address telosMailboxOwner{};
inline std::uint64_t visitSerial = 0;

struct Visit {
    Address globals{};
    Address module{};
    DWORD time{};
    int from = -1;
    int to = -1;
    int misses{};
    int cooldown{};
    int counter{};
    int level{};
    bool ordinary{};
    bool exchange{}; // K2 only, the Exchange bounty is still out
    unsigned long long load{};
    int arrival{};
    int background{};
};
inline Visit pending;
inline bool (*classic355)() = nullptr;                                          // Bound by bhabilclass02_classic
inline void (*rocket57b)(std::uint32_t caster, std::uint32_t target) = nullptr; // Bound by bhabilclass02_classic
inline bool bossRoute368{}; // The queue just checked is a plain trip on which a boss may wait

struct Settlement {
    Address globals{};
    unsigned char code{};
    std::array<unsigned char, 3> values{};
    unsigned next{};
};
inline Settlement settled;

constexpr const char* world(int index) {
    switch (index) {
        case 0: return "dantooine";
        case 3: return "korriban";
        case 4: return "m478";
        case 6: return "narshaddaa";
        case 9: return "telos";
        case 10: return "citadel";
        case 16: return "sleheyron";
        case 18: return "kashyyyk";
        case 19: return "coruscant";
        case 20: return "yavin";
        case 21: return "tatooine";
        case 22: return "manaan";
        default: return nullptr;
    }
}

template <unsigned N> bool globalType(Address globals, const char (&name)[N], unsigned type) {
    const auto key = native::literal(name);
    using Find = int(__thiscall*)(Address, const native::EngineString*);
    const int index = reinterpret_cast<Find>(0x006545b0)(globals, &key);
    unsigned short tagged{};
    return index >= 0 && index < 0x93d && native::read(globals + 0x16 + index * 0x18, tagged) && tagged >> 14 == type;
}

template <unsigned N> int readNumber(Address globals, const char (&name)[N]) {
    if (!globalType(globals, name, 1)) return -1;
    unsigned char result{};
    const auto key = native::literal(name);
    using Read = void(__thiscall*)(Address, const native::EngineString*, unsigned char*);
    reinterpret_cast<Read>(stockGet)(globals, &key, &result);
    return result;
}

template <unsigned N> int readBool(Address globals, const char (&name)[N]) {
    if (!globalType(globals, name, 0)) return -1;
    int result{};
    const auto key = native::literal(name);
    using Read = void(__thiscall*)(Address, const native::EngineString*, int*);
    reinterpret_cast<Read>(0x00654740)(globals, &key, &result);
    return result;
}

inline bool queue368(Address app, Address server, bool before, int to) {
    Address client{}, internal{};
    int pendingMove{}, loading{}, restore{};
    native::MovieList q{};
    if (!native::read(server + 0x10080, pendingMove) || pendingMove || !native::read(server + 0x100b4, loading) ||
        loading || !native::read(app + 4, client) || !client || !native::read(client, internal) || !internal ||
        !native::read(internal + 0x200, restore) || restore || !native::read(internal + 0x2d8, q) || q.count < 0 ||
        q.count > 8 || q.capacity < q.count || (q.count && !q.entries))
        return false;
    using Status = int(__thiscall*)(Address);
    if (reinterpret_cast<Status>(0x00740160)(client) != 0) return false;
    if (before) return q.count == 0;
    std::vector<std::string> movies;
    for (int i = 0; i < q.count; ++i) {
        std::string movie;
        if (!native::readString(q.entries + i * sizeof(native::EngineString), movie)) return false;
        movies.push_back(std::move(movie));
    }
    bossRoute368 = travel368::bossMovies(so01::Campaign::k2, to, movies);
    return travel368::ordinaryMovies(so01::Campaign::k2, to, movies);
}

inline void observeMap(Address vm, Address callerFrame, const Address* args) {
    if (!galaxyEnabled || !installed || args[0] != sblive02::galaxyCall + sizeof(sblive02::galaxyBefore)) return;
    pending = {};
    settled = {};
    std::string name;
    if (args[2] != 0x7f000000 || args[3] != 0 || !native::readString(args[1], name) || name != "k_sup_galaxymap" ||
        !inActionMode || !inActionMode() ||
        !sblive02::qualification.allows(sblive02::Beat::travelK2,
                                        sboption01::current().kja_space_encounters_enabled())) {
        s355("map", 2);
        return;
    }

    Address map{}, app{}, server{};
    int from{}, to{};
    if (!native::read(callerFrame - 0x80, map) || !map || !native::read(map + 0x28d4, from) ||
        !native::read(callerFrame - 0x38, to) || !world(from) || !world(to) || from == to) {
        s355("map", 3);
        return;
    }
    const auto module = telos_return203::currentModule(app, server);
    if (!module || !native::readString(module + 0x5c, name, true) || name != "003ebo") {
        s355("map", 4);
        return;
    }
    const auto globals = server + 0x100fc;
    // The stock Telos lift and yacht scripts both use the exact Number type.
    if (!travel368::k2Window(readNumber(globals, "262TEL_Escape_Telos"), readNumber(globals, "351NAR_G0T0_Ship"), to) ||
        ((from == 6 || to == 6) && readNumber(globals, "301NAR_Red_Eclipse_At") == 1) ||
        (to == 6 && readBool(globals, "301_FIRST_ENTER") != 1) ||
        (to == 3 && readBool(globals, "701_FIRST_ENTER") != 1) ||
        (to == 9 && readBool(globals, "201_FIRST_ENTER") != 1)) {
        s355("map", 5);
        return;
    }
    const int misses = readNumber(globals, "KJA_SPACE204_MISSES");
    const int cooldown = readNumber(globals, "KJA_SPACE204_COOLDOWN");
    const int counter = readNumber(globals, "KJA_SPACE204_VISIT");
    const int level = partyLevel ? partyLevel() : 0;
    if (sblive02::reporter)
        sblive02::reporter("SPACE355 values from=%d to=%d misses=%d cooldown=%d counter=%d level=%d", from, to, misses,
                           cooldown, counter, level);
    if (misses < 0 || misses > 127 || (misses & travel368::missMask) > travelenc01::maxMisses || cooldown < 0 ||
        cooldown > travelenc01::k2Chance.cooldown || counter < 0 || counter > 126 || level < 1 || level > 50) {
        s355("map", 6);
        return;
    }
    if (!queue368(app, server, true, to)) {
        s355("map", 7);
        return;
    }
    pending = {globals, module, GetTickCount(), from, to, misses, cooldown, counter, level};
    pending.exchange = readNumber(globals, "351NAR_G0T0_Ship") == 0;
    pending.load = telos_return203::boardingLoadGeneration;
}

struct Approved {
    StoryKey key;
    const char* origin;
    const char* destination;
    unsigned seed;
};

inline bool matches(void* ctx, const flight::Offer& offer, const so01::host::Trip& trip, const so01::host::Plan&) {
    const auto& a = *static_cast<const Approved*>(ctx);
    return offer.key == a.key && offer.destination == a.destination && trip.origin == a.origin &&
           trip.destination == a.destination && trip.seed == a.seed;
}

inline Settlement finish(Visit visit, const so01::host::Outcome& effect) {
    if (effect.result == so01::Result::aborted) return {};
    const auto xp = effect.xp;
    if (xp < 0 || (xp != 650 && (xp > 400 || xp % 100 != 0))) return {};
    return {visit.globals,
            static_cast<unsigned char>(xp == 650 ? 6 : 1 + xp / 100),
            {static_cast<unsigned char>(effect.nextMisses), static_cast<unsigned char>(effect.nextCooldown),
             static_cast<unsigned char>((visit.counter + 1) % 127)},
            0};
}

#include "travel368_sync.inl"

} // namespace kja::galaxy_travel204

#include "dxun_204_native.h"
#include "k2_flight_async_v001.inl"

namespace kja::galaxy_travel204 {

inline bool hangarEnabled = false;
struct MovieVisit358 {
    Address module{};
    std::uint64_t load{};
    bool cleared{};
};
inline MovieVisit358 hangarVisit, ravagerVisit;

inline unsigned char playHangar358(Address globals) {
    const auto options = sboption01::current();
    if (!hangarEnabled ||
        !sblive02::qualification.allows(sblive02::Beat::peragus, options.kja_space_battles_enabled())) {
        s355("peragus", 1);
        return 0;
    }
    Address app{}, server{};
    const auto module = telos_return203::currentModule(app, server);
    std::string from;
    if (!module || globals != server + 0x100fc || !native::readString(module + 0x5c, from, true) || from != "003ebo") {
        s355("peragus", 2);
        return 0;
    } // After the turret, the boarders and the cockpit scene
    const auto load = telos_return203::boardingLoadGeneration;
    if (hangarVisit.module == module && hangarVisit.load == load) {
        s355("peragus", 3);
        return 0;
    }
    hangarVisit = {module, load, false};
    const auto& game = telos_return203::game;
    if (!telos_return203::lockFile(game / L"Override/a_playpermov.ncs",
                                   "226b8fd5ce0576a548c41d384f39a8057fbbda780f60c7d5ca63a30f5b6c0051")) {
        s355("peragus", 4);
        return 0;
    }
    const auto visits = flight::campaignVisitRoot(game);
    if (visits.empty()) {
        s355("peragus", 5);
        return 0;
    }
    const flight::PackPin pack{L"content/packs/authored/k2.peragus_chase.v1.zip",
                               flight_pins306::k2_peragus_chase_v1_pack, flight_pins306::k2_peragus_chase_v1_scene};
    space_hold355::Screen screen355{flight::ownedWindow(telos_return203::host)};
    auto mounted = space_hold355::checked(telos_return203::host, "k2.peragus_chase.v1",
                                          [pack]() { return telos_return203::openFlight(pack); });
    const auto checkpoint = ++telos_return203::transitionSerial;
    if (!mounted || !checkpoint) {
        s355("peragus", 6);
        return 0;
    }
    const bool won =
        telos_return203::attempt(std::move(mounted), visits, {checkpoint, 1}, options, flight::camp::Story::peragus,
                                 "003ebo", "fd0323303c3792582e22ae983bee9b544bc2a41c2bd4de61b94bb4a11a5dcfeb");
    return won && load == telos_return203::boardingLoadGeneration &&
           module == telos_return203::currentModule(app, server) && globals == server + 0x100fc;
}

inline void __fastcall getNumber(Address globals, void*, const native::EngineString* key, unsigned char* output) {
    using Read = void(__thiscall*)(Address, const native::EngineString*, unsigned char*);
    const auto read = reinterpret_cast<Read>(chainGet);
    // kja_bhselect.ncs asks which combat the player selected (1 = Classic).
    if (GetCurrentThreadId() == sblive02::ownerThread && output) {
        try {
            std::string asked;
            if (native::readString(reinterpret_cast<Address>(key), asked) && asked.rfind("kja57b_", 0) == 0) {
                // kja_bh57b.ncs (BH57B_ROCKET's impact script) reports the Classic wrist rocket's arrival.
                char* end = nullptr;
                const auto caster = std::strtoul(asked.c_str() + 7, &end, 16);
                const auto target = end && *end == '_' ? std::strtoul(end + 1, nullptr, 16) : 0ul;
                if (rocket57b) rocket57b(static_cast<std::uint32_t>(caster), static_cast<std::uint32_t>(target));
                *output = 0;
                return;
            }
            if (asked == "kja355_classic") {
                *output = classic355 && classic355() ? 1 : 0;
                return;
            }
        } catch (...) {}
    }
    if (GetCurrentThreadId() != sblive02::ownerThread ||
        (!hangarEnabled && !telosEnabled && !dxunEnabled && !galaxyEnabled && !peragusEnabled) || !output) {
        read(globals, key, output);
        return;
    }
    try {
        std::string name;
        if (native::readString(reinterpret_cast<Address>(key), name)) {
            if (sblive02::reporter && (name == "kja368_ordinary" || name == "kja358_peragus" ||
                                       name == "kja358_ravager" || name == "kja_space_galaxy_204"))
                sblive02::reporter("SPACE355 asked %s", name.c_str());
            if (name == "kja368_ordinary") {
                if (galaxyEnabled && pending.globals == globals && !travelActive368) pending.ordinary = true;
                *output = 0;
                return;
            }
            if (name == "kja358_peragus") {
                alignas(16) unsigned char fp[512];
                _fxsave(fp);
                *output = 0;
                try {
                    *output = playHangar358(globals);
                } catch (...) {}
                _fxrstor(fp);
                return;
            }
            if (telosEnabled && name == "kja358_ravager") {
                *output = 0;
                if (!telos_return203::mailboxRequested()) return;
                Address app{}, server{};
                const auto module = telos_return203::currentModule(app, server);
                std::string from;
                if (!module || globals != server + 0x100fc || !native::readString(module + 0x5c, from, true) ||
                    from != "222tel" || !telos_return203::providers())
                    return;
                const auto load = telos_return203::boardingLoadGeneration;
                if (ravagerVisit.module == module && ravagerVisit.load == load) {
                    *output = ravagerVisit.cleared;
                    return;
                }
                ravagerVisit = {module, load, false};
                const auto visits = flight::campaignVisitRoot(telos_return203::game);
                if (!flight::safePath(visits) || !flight::noReparseParents(visits) || !flight::directory(visits))
                    return;
                const flight::PackPin pack{L"content/packs/authored/k2.telos_ravager.v1.zip",
                                           flight_pins306::k2_telos_ravager_v1_pack,
                                           flight_pins306::k2_telos_ravager_v1_scene};
                space_hold355::Screen screen355{flight::ownedWindow(telos_return203::host)};
                alignas(16) unsigned char fp355[512];
                _fxsave(fp355);
                auto mounted = space_hold355::checked(telos_return203::host, "k2.telos_ravager.v1",
                                                      [pack]() { return telos_return203::openFlight(pack); });
                _fxrstor(fp355);
                if (!mounted) return;
                const auto checkpoint = ++telos_return203::transitionSerial;
                if (!checkpoint) return;
                alignas(16) unsigned char fp[512];
                _fxsave(fp);
                bool won = false;
                try {
                    won = telos_return203::attempt(std::move(mounted), visits, {checkpoint, 1}, sboption01::current(),
                                                   flight::camp::Story::telosRavager, "851nih",
                                                   telos_return203::scriptSha);
                } catch (...) {}
                _fxrstor(fp);
                *output = ravagerVisit.cleared = won && load == telos_return203::boardingLoadGeneration &&
                                                 module == telos_return203::currentModule(app, server);
                return;
            }
            // The retained captain script owns its stock movie and boarding. A prior saved phase-3 action also accepts
            // 2 as the original uncredited continuation.
            if (name == "kja_tel210_mode" || name == "kja_tel210_result") {
                *output = 2;
                return;
            }
            const bool spaceMarker = name == "kja_sp221_busy" || name == "kja_per221_map" || name == "kja_per221_gui" ||
                                     name == "kja_per221_galdone" || name == "kja_per221_guidone" ||
                                     name == "kja_space204_dxun" || name == "kja_dx221_result" ||
                                     name == "kja_space_galaxy_204" || name == "kja_gal221_result";
            if (spaceMarker) {
                alignas(16) unsigned char fp[512];
                _fxsave(fp);
                unsigned char code = 0;
                try {
                    if (name == "kja_sp221_busy")
                        code = launchBusy();
                    else if (name == "kja_per221_map")
                        code = beginPeragus(globals, 1);
                    else if (name == "kja_per221_gui")
                        code = beginPeragus(globals, 4);
                    else if (name == "kja_per221_galdone")
                        code = resultFor(globals, Route::peragus, 1);
                    else if (name == "kja_per221_guidone")
                        code = resultFor(globals, Route::peragus, 4);
                    else if (name == "kja_space204_dxun")
                        code = beginDxun(globals);
                    else if (name == "kja_dx221_result")
                        code = resultFor(globals, Route::dxun);
                    else if (name == "kja_space_galaxy_204")
                        code = beginGalaxy(globals);
                    else
                        code = resultFor(globals, Route::galaxy);
                } catch (...) {
                    code = name == "kja_gal221_result" ? 7 : 0;
                    sblive02::reporter("SPACEASYNC221 mailbox exception");
                }
                _fxrstor(fp);
                *output = code;
                return;
            }
            constexpr std::array<std::string_view, 3> outputs{"kja_space204_miss_out", "kja_space204_cool_out",
                                                              "kja_space204_visit_out"};
            if (settled.globals == globals && settled.next < outputs.size() && name == outputs[settled.next]) {
                *output = settled.values[settled.next++];
                if (settled.next == outputs.size()) settled = {};
                return;
            }
        }
    } catch (...) {}
    read(globals, key, output);
}

inline bool install(bool actionReady) {
    if (!actionReady) return false;
    auto priorBytes = stockBytes;
    if (!sblive02::matchesBytes(markerCall, stockBytes.data(), stockBytes.size())) {
        unsigned char op{};
        std::uint32_t displacement{};
        if (!knownPrevious || !native::read(markerCall, op) || op != 0xe8 ||
            !native::read(markerCall + 1, displacement) ||
            static_cast<Address>(markerCall + 5 + displacement) != knownPrevious)
            return false;
        chainGet = knownPrevious;
        std::memcpy(priorBytes.data() + 1, &displacement, sizeof(displacement));
    }
    const auto& game = telos_return203::game;
    galaxyEnabled = native::field(L"galaxy_private") == L"1";
    dxunEnabled = native::field(L"dxun_private") == L"1" && dxunProviders() &&
                  telos_return203::lockFile(game / L"Override/kj_sp221_step.ncs", stageScriptSha);
    peragusEnabled = false; // 003EBO is downstream of the 107PER turret and boarders.
    telosEnabled = native::field(L"telos_private") == L"1" &&
                   telos_return203::lockFile(game / L"Override/globalcat.2da", telosCatalogSha) &&
                   telos_return203::providers();
    hangarEnabled = native::field(L"peragus_107") == L"1";
    if (!galaxyEnabled && !dxunEnabled && !telosEnabled && !peragusEnabled && !hangarEnabled) return false;
    auto* target = reinterpret_cast<void*>(markerCall);
    auto call = stockBytes;
    const auto offset = static_cast<std::uint32_t>(reinterpret_cast<Address>(&getNumber) - (markerCall + call.size()));
    std::memcpy(call.data() + 1, &offset, sizeof(offset));
    DWORD before{};
    if (!VirtualProtect(target, call.size(), PAGE_EXECUTE_READWRITE, &before)) return false;
    std::memcpy(target, call.data(), call.size());
    const auto currentProcess = GetCurrentProcess();
    const bool flushed = FlushInstructionCache(currentProcess, target, call.size()) != FALSE;
    if (!flushed) {
        std::memcpy(target, priorBytes.data(), priorBytes.size());
        if (!FlushInstructionCache(currentProcess, target, call.size())) ExitProcess(0);
    }
    DWORD ignored{};
    if (!VirtualProtect(target, call.size(), before, &ignored)) ExitProcess(0);
    installed = flushed;
    return installed;
}

inline void beforeVm(Address vm, Address callerFrame, const Address* args) {
    try {
        observePeragus(args);
    } catch (...) {
        peragusSignal = {};
    }
    try {
        observeMap(vm, callerFrame, args);
    } catch (...) {
        pending = {};
    }
    try {
        observeDxun(args);
    } catch (...) {
        dxun = {};
    }
}

} // namespace kja::galaxy_travel204

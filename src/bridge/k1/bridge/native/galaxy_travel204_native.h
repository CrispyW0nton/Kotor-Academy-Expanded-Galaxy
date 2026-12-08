//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <utility>
#include <memory>
#include <atomic>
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
inline constexpr char scriptSha[] = "aa0e8ca736cccf3d3d7b6aa7a3205b695ed4a2d915a4af19dd83bd38c0620cdb";
inline constexpr char tarisCatalogSha[] = "bff9c75aee9712e77b34bf272f1fd447904ab8dc0d8bdd9588d06d56a7b4d567";
inline constexpr char catalogSha[] = "af7710b897e1f8c5169dfff48588561acefc0ca1dd04a08ec9b11e0274d41e4b";
inline constexpr char mapSha[] = "4941d895bad8d3446156fd5704d0a547db37729a4f3921777fd2a77174dacbf2";
inline void s355(const char* where, int step) {
    if (sblive02::reporter) sblive02::reporter("SPACE355 stop %s step=%d", where, step);
}
inline bool (*inActionMode)() = nullptr;
inline int (*partyLevel)() = nullptr;
inline bool installed = false;
inline bool galaxyEnabled = false;
inline bool tarisEnabled = false;

inline constexpr char ordinaryCatalogSha[] = "03abe818c4c7e764a63860090657d5d9c4d66b4272121e25d61fda12b016aa98";

inline bool approvedCatalog(const flight::fs::path& path) {
    return taris_return181::provider(path, tarisCatalogSha) || taris_return181::provider(path, catalogSha) ||
           taris_return181::provider(path, ordinaryCatalogSha);
}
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
        case 11: return "kashyyyk";
        case 14: return "tatooine";
        case 15: return "manaan";
        default: return nullptr;
    }
}

inline Address currentModule(Address& app, Address& server) {
    Address wrapper{};
    if (!native::read(0x00a1b4a4, app) || !app || !native::read(app + 8, wrapper) || !wrapper ||
        !native::read(wrapper + 4, server) || !server)
        return {};
    using Getter = Address(__thiscall*)(Address);
    return reinterpret_cast<Getter>(0x0052f4c0)(server);
}

inline taris_return181::DepartureLocation currentTarisDeparture() {
    Address app{}, server{};
    const auto module = currentModule(app, server);
    int loading{};
    std::string name;
    if (!module || !native::read(server + 0x100b4, loading) || loading ||
        !native::readString(module + 0x5c, name, true) || name != "stunt_07")
        return {};
    return {module, server + 0x100fc};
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
    bossRoute368 = travel368::bossMovies(so01::Campaign::k1, to, movies);
    return travel368::ordinaryMovies(so01::Campaign::k1, to, movies);
}

inline void observeMap(Address vm, Address callerFrame, const Address* args) {
    if (!galaxyEnabled || !installed || args[0] != sblive02::galaxyCall + sizeof(sblive02::galaxyBefore)) return;
    pending = {};
    settled = {};
    std::string name;
    if (args[2] != 0x7f000000 || args[3] != 0 || !native::readString(args[1], name) || name != "k_sup_galaxymap" ||
        !inActionMode || !inActionMode() ||
        !sblive02::qualification.allows(sblive02::Beat::travelK1,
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
    const auto module = currentModule(app, server);
    if (!module || !native::readString(module + 0x5c, name, true) || (name != "ebo_m12aa" && name != "003ebo")) {
        s355("map", 4);
        return;
    }
    const auto globals = server + 0x100fc;
    // These values come from the confirmed hosted K1 Galaxy Map and its pinned ordinary signal path. The stock script
    // handles protected plot branches.
    if (!travel368::k1Window(readNumber(globals, "K_STAR_MAP"), readNumber(globals, "K_KOTOR_MASTER"),
                             readNumber(globals, "K_CAPTURED_LEV")) ||
        (to == 14 && readBool(globals, "k_vis_Tatooine") != 1) ||
        (from == 15 && readBool(globals, "MAN_EXILED") != 0)) {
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
        cooldown > travelenc01::k1Chance.cooldown || counter < 0 || counter > 126 || level < 1 || level > 50) {
        s355("map", 6);
        return;
    }
    if (!queue368(app, server, true, to)) {
        s355("map", 7);
        return;
    }
    pending = {globals, module, GetTickCount(), from, to, misses, cooldown, counter, level};
    pending.load = taris_return181::currentDepartureLoad();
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

inline Settlement retained(const Visit& v) {
    const auto& game = taris_return181::game;
    if (!v.ordinary || !taris_return181::provider(game / L"Override/k_sup_galaxymap.ncs", scriptSha) ||
        !approvedCatalog(game / L"Override/globalcat.2da") ||
        !taris_return181::provider(game / L"Override/planetary.2da", mapSha))
        return {};
    auto same = [&]() {
        Address app{}, server{};
        return v.load == taris_return181::currentDepartureLoad() && currentModule(app, server) == v.module &&
               server + 0x100fc == v.globals && queue368(app, server, false, v.to) &&
               readNumber(v.globals, "KJA_SPACE204_VISIT") == v.counter &&
               readNumber(v.globals, "KJA_SPACE204_MISSES") == v.misses &&
               readNumber(v.globals, "KJA_SPACE204_COOLDOWN") == v.cooldown;
    };
    return travel368Visit(
        v, so01::Campaign::k1, game, taris_return181::port,
        [root = game, nonce = taris_return181::launchNonce](const flight::PackPin& pin) {
            return taris_return181::product(root, nonce, &pin);
        },
        same);
}

} // namespace kja::galaxy_travel204

#include "k1_hk_204_native.h"

namespace kja::galaxy_travel204 {

// One Taris departure, prepared while the first movie plays.
struct Work355 {
    std::atomic<bool> done{false};
    bool ok = false;
    std::unique_ptr<flight::VerifiedProduct> product;
};
struct Departure355 {
    Address module{}, globals{};
    LONG load{-1};
    std::shared_ptr<Work355> work;
    flight::camp::Story story{flight::camp::Story::tarisEscape};
    const char* destination{"ebo_m12aa"};
    const char* proof{};
    const char* mission{"k1.taris_escape.v1"};
};
inline Departure355 departure355;

inline void prepareTaris355(Address module, Address globals) {
    using namespace taris_return181;
    departure355 = {};
    auto work = std::make_shared<Work355>();
    ::kja::flight_win306::startWorker([work, root = game, nonce = launchNonce] {
        try {
            work->ok = authoredScripts(root) && provider(root / L"modules/ebo_m12aa.mod", hawkSha) &&
                       provider(root / L"movies/11b.bik", filmSha) &&
                       provider(root / L"movies/11a.bik",
                                "13fb5684416cf6dda8188476be125c610806c4cae5b3f787b0648edbaeb71fa7") &&
                       provider(root / L"movies/05_2a.bik",
                                "d1a1d7f6fc7a3b7145a911c7ed00da61f56edbb971727ae14a3e47435572420c");
            if (work->ok) work->product = product(root, nonce);
        } catch (...) {
            work->ok = false;
        }
        work->done.store(true, std::memory_order_release);
    });
    departure355 = {module, globals, currentDepartureLoad(), std::move(work)};
    departure355.proof = authoredEntrySha;
}

// The same departure for the Leviathan escape and the Unknown World arrival. The original scripts stay as they are;
// after checking that they are the known ones, the dialogue runs ours instead (same story steps, first movie(s) ->
// flight -> remaining movie).
inline constexpr char levScript355[] = "e3deab31b1e07b25b83ce586ab04f80abf4679817abc2686c6c2bf3620d5a765";
inline constexpr char unkScript355[] = "c72409133c5a854ba74119076e727e637d5dfbda646f835d2b188dd919b8006e";

inline bool moduleEntry355(const flight::fs::path& file, const char* name, unsigned type, const char* sha) {
    if (!flight::noReparseParents(file.parent_path())) return false;
    flight::Handle h(CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                 FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (!h.get() || h.get() == INVALID_HANDLE_VALUE) return false;
    const auto at = [&](unsigned offset, void* out, DWORD bytes) {
        DWORD got{};
        return SetFilePointer(h.get(), static_cast<LONG>(offset), nullptr, FILE_BEGIN) == offset &&
               ReadFile(h.get(), out, bytes, &got, nullptr) && got == bytes;
    };
    unsigned header[8]{};
    if (!at(0, header, sizeof(header)) || header[4] > 4096) return false;
    for (unsigned i = 0; i < header[4]; ++i) {
        struct {
            char name[16];
            unsigned id;
            unsigned short type, unused;
        } key{};
        if (!at(header[6] + i * 24, &key, 24)) return false;
        char text[17]{};
        std::memcpy(text, key.name, 16);
        if (key.type != type || _stricmp(text, name)) continue;
        unsigned place[2]{};
        if (!at(header[7] + i * 8, place, 8) || place[1] > 65536) return false;
        std::vector<unsigned char> bytes(place[1]);
        if (!at(place[0], bytes.data(), place[1])) return false;
        BCRYPT_ALG_HANDLE algorithm{};
        unsigned char digest[32]{};
        if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) return false;
        BCRYPT_HASH_HANDLE hash{};
        const bool ok = BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) >= 0 &&
                        BCryptHashData(hash, bytes.data(), place[1], 0) >= 0 &&
                        BCryptFinishHash(hash, digest, 32, 0) >= 0;
        if (hash) BCryptDestroyHash(hash);
        BCryptCloseAlgorithmProvider(algorithm, 0);
        return ok && sblive01::lowerDigest(digest, 32) == sha;
    }
    return false;
}

inline const native::EngineString* prepareStory355(bool leviathan, Address module, Address globals) {
    using namespace taris_return181;
    departure355 = {};
    const auto over = game / L"Override";
    const bool known =
        leviathan
            ? flight::absent(over / L"k_plev_hangarcs1.ncs") && flight::absent(over / L"lev40_hangardlg.dlg") &&
                  moduleEntry355(game / L"modules/lev_m40ac.mod", "k_plev_hangarcs1", 2010, levScript355) &&
                  provider(over / L"kja_lev355.ncs", "7c05aded7ebecbbd22250f0497e92de8b8249963a29827f8206d8d422ac6ee49")
            : provider(over / L"k_ren_unkturret.ncs", unkScript355) &&
                  provider(over / L"kja_unk355.ncs",
                           "c200536a7125e63ff7b1945efd575a407bf073dbb0b57ee15d53a72faab9c890");
    if (sblive02::reporter)
        sblive02::reporter("FLOW355 story=%s known=%d", leviathan ? "leviathan" : "unknown_world", int(known));
    if (!known) return nullptr;
    auto work = std::make_shared<Work355>();
    ::kja::flight_win306::startWorker([work, leviathan, root = game, nonce = launchNonce] {
        try {
            work->ok = provider(root / L"movies/11a.bik",
                                "13fb5684416cf6dda8188476be125c610806c4cae5b3f787b0648edbaeb71fa7") &&
                       (leviathan ? provider(root / L"modules/ebo_m40ad.mod",
                                             "29293248e2d652ece632fba0a649c035c215483001a59ad9cd9de9853e4253b2") &&
                                        provider(root / L"movies/17a.bik",
                                                 "0905bd0c9d3f13e5e798d34af6ac14fb491a396d3d0502f43fbc2ba802b35bdf") &&
                                        provider(root / L"movies/11b.bik",
                                                 "fa2e23442cef38bc9e02e395c3653080cfdc2d7f8d630bf5a470aa4fcecc4022")
                                  : provider(root / L"modules/stunt_34.mod",
                                             "e0ee8d03ab08d742339d63284ea31ab91e2a37e0fe531feb68396ba0a851d100") &&
                                        provider(root / L"modules/ebo_m41aa.mod",
                                                 "69d54730cc957dda61a274ce8e075917cea88ede47d9e25d59c665253a5d4eee") &&
                                        provider(root / L"movies/05_8a.bik",
                                                 "30f4f6b4d3dba65d5f7c0b20b8e641788b0ac928b996907b7db6cd2f0366f56a"));
            const flight::PackPin pack{leviathan ? L"content/packs/authored/k1.leviathan_escape.v1.zip"
                                                 : L"content/packs/authored/k1.unknown_world_arrival.v1.zip",
                                       leviathan ? flight_pins306::k1_leviathan_escape_v1_pack
                                                 : flight_pins306::k1_unknown_world_arrival_v1_pack,
                                       leviathan ? flight_pins306::k1_leviathan_escape_v1_scene
                                                 : flight_pins306::k1_unknown_world_arrival_v1_scene};
            if (work->ok) work->product = product(root, nonce, &pack);
        } catch (...) {
            work->ok = false;
        }
        work->done.store(true, std::memory_order_release);
    });
    departure355 = {module, globals, currentDepartureLoad(), std::move(work)};
    departure355.story = leviathan ? flight::camp::Story::leviathan : flight::camp::Story::lehon;
    departure355.destination = leviathan ? "ebo_m40ad" : "stunt_35";
    departure355.proof = leviathan ? levScript355 : unkScript355;
    departure355.mission = leviathan ? "k1.leviathan_escape.v1" : "k1.unknown_world_arrival.v1";
    static char text[16];
    static native::EngineString script;
    std::strcpy(text, leviathan ? "kja_lev355" : "kja_unk355");
    script = {text, static_cast<unsigned>(std::strlen(text) + 1)};
    return &script;
}

inline unsigned char flyTaris355(Address globals) {
    using namespace taris_return181;
    auto current = std::exchange(departure355, Departure355{});
    Address app{}, server{};
    const auto module = currentModule(app, server);
    if (sblive02::reporter)
        sblive02::reporter("TARISFLOW355 asked prepared=%d module=%d globals=%d load=%d", int(current.work != nullptr),
                           int(current.module == module), int(current.globals == globals),
                           int(current.load == currentDepartureLoad()));
    const auto options = sboption01::current();
    if (!current.work || current.module != module || current.globals != globals ||
        current.load != currentDepartureLoad() || active ||
        (current.story == flight::camp::Story::tarisEscape && !mailboxRequested()))
        return 0;
    space_hold355::Screen screen355{flight::ownedWindow(port)};
    if (screen355.window) space_window251::beginLoading(screen355.window, {}, current.mission);
    const auto from = GetTickCount64();
    while (!current.work->done.load(std::memory_order_acquire) && GetTickCount64() - from < 30000) {
        flight::serviceHostWindow(flight::ownedWindow(port));
        if (heldFrame) heldFrame();
        Sleep(15);
    }
    const bool ready = current.work->done.load(std::memory_order_acquire) && current.work->ok && current.work->product;
    const flight::fs::path visits(flight::campaignVisitRoot(taris_return181::game));
    const bool room = flight::safePath(visits) && flight::noReparseParents(visits) && flight::directory(visits);
    if (sblive02::reporter)
        sblive02::reporter("TARISFLOW355 ready=%d visits=%d waited_ms=%llu", int(ready), int(room),
                           GetTickCount64() - from);
    if (!ready || !room) return 0;
    struct Guard {
        Guard() { taris_return181::active = true; }
        ~Guard() { taris_return181::active = false; }
    } guard;
    const auto checkpoint = ++serial;
    const bool won = checkpoint && attempt(std::move(current.work->product), visits, {checkpoint, 1}, options,
                                           current.story, current.destination, current.proof);
    if (sblive02::reporter) sblive02::reporter("TARISFLOW355 flight finished won=%d", int(won));
    return won ? 1 : 0;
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
        (!tarisEnabled && !turretEnabled && !departure355.work && !pending.globals && !settled.globals) || !output) {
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
            if (tarisEnabled && (name == "kja_t215_mode" || name == "kja_t215_result")) {
                *output = 0;
                const auto stateName = native::literal("KJA_T215_STATE");
                unsigned char phase{};
                read(globals, &stateName, &phase);
                // Mode zero selects the authored stock alias in the original stack. A save from the old async host can
                // still own a pending departure.
                if (name == "kja_t215_result" && phase == 2) *output = 2;
                return;
            }
            if (name == "kja_t215_flight") {
                alignas(16) unsigned char fp[512];
                _fxsave(fp);
                unsigned char result{};
                try {
                    result = flyTaris355(globals);
                } catch (...) {}
                _fxrstor(fp);
                *output = result;
                return;
            }
            if (turretEnabled && name == "kja_space204_turret") {
                alignas(16) unsigned char fp[512];
                _fxsave(fp);
                unsigned char disposition{};
                try {
                    disposition = playTurret(globals);
                } catch (...) {}
                _fxrstor(fp);
                *output = disposition;
                return;
            }
            if (galaxyEnabled && name == "kja_space_galaxy_204") {
                const auto current = std::exchange(pending, Visit{});
                settled = {};
                if (globals == current.globals && GetTickCount() - current.time <= 1000) {
                    alignas(16) unsigned char fp[512];
                    _fxsave(fp);
                    try {
                        settled = retained(current);
                    } catch (...) {
                        settled = {};
                    }
                    _fxrstor(fp);
                }
                *output = settled.code;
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
    galaxyEnabled = native::field(L"galaxy_private") == L"1";
    turretEnabled = native::field(L"turret_private") == L"1" && turretProviders();
    tarisEnabled = taris_return181::authoredTaris &&
                   taris_return181::provider(taris_return181::game / L"Override/globalcat.2da", ordinaryCatalogSha);
    if (!galaxyEnabled && !turretEnabled && !tarisEnabled && !taris_return181::flag(L"leviathan_private") &&
        !taris_return181::flag(L"lehon_private"))
        return false;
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
    if (installed && tarisEnabled) taris_return181::authoredLocation = &currentTarisDeparture;
    return installed;
}

inline void beforeStory(const Address* args) {
    using namespace taris_return181;
    const auto options = sboption01::current();
    std::string action, origin;
    if (!native::readString(args[1], action) ||
        (action != "k_ren_taris03" && action != "k_ren_unkturret" && action != "k_plev_hangarcs1"))
        return;
    if (sblive02::reporter)
        sblive02::reporter("STORY355 script=%s caller=%08x dialogue=%d active=%d option=%d hold=%d", action.c_str(),
                           unsigned(args[0]), int(args[0] == sblive02::dialogueCall + sizeof(sblive02::dialogueBefore)),
                           int(active), int(options.kja_space_battles_enabled()), int(sblive02::qualification.hold));
    if (active || !options.kja_space_battles_enabled() || sblive02::qualification.hold ||
        args[0] != sblive02::dialogueCall + sizeof(sblive02::dialogueBefore))
        return;
    Address app{}, server{};
    const auto module = currentModule(app, server);
    const bool named355 = module && native::readString(module + 0x5c, origin, true);
    if (sblive02::reporter)
        sblive02::reporter("STORY355 module=%d origin=%s taris=%d mailbox=%d scripts=%d", int(module != 0),
                           origin.c_str(), int(tarisEnabled), int(mailboxRequested()), int(authoredScripts()));
    if (!named355) return;
    // A dialogue action can be observed more than once before module retirement. The original script always executes.
    // Admit at most one child in this visit.
    static Address offeredModule{};
    static LONG offeredLoad{-1};
    const auto load = currentDepartureLoad();
    if (offeredModule == module && offeredLoad == load) return;
    offeredModule = module;
    offeredLoad = load;
    struct Guard {
        Guard() { taris_return181::active = true; }
        ~Guard() { taris_return181::active = false; }
    } guard;
    if ((action == "k_ren_unkturret" && origin == "stunt_34" && flag(L"lehon_private")) ||
        (action == "k_plev_hangarcs1" && origin == "lev_m40ac" && flag(L"leviathan_private"))) {
        if (const auto* ours = prepareStory355(action == "k_plev_hangarcs1", module, server + 0x100fc))
            const_cast<Address*>(args)[1] = reinterpret_cast<Address>(ours);
    } else if (action == "k_ren_taris03" && origin == "stunt_07" && tarisEnabled && mailboxRequested())
        prepareTaris355(module, server + 0x100fc);
}

inline void beforeVm(Address vm, Address callerFrame, const Address* args) {
    alignas(16) unsigned char savedFp[512];
    _fxsave(savedFp);
    try {
        beforeStory(args);
    } catch (...) {}
    _fxrstor(savedFp);
    try {
        observeMap(vm, callerFrame, args);
    } catch (...) {
        pending = {};
    }
    try {
        observeTurret(args);
    } catch (...) {
        turret = {};
    }
}

} // namespace kja::galaxy_travel204

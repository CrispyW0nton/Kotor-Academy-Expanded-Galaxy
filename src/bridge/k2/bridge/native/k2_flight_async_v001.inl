#pragma once
#include <atomic>
#include <thread>

namespace kja::galaxy_travel204 {

enum class Route { none, peragus, dxun, galaxy };
enum class TripPhase { idle, offered, flying, draining, decision, ready, hold };

struct FlightOrigin {
    Address module{};
    Address globals{};
    Address server{};
    std::uint64_t load{};
};

enum class MediaState { pending, ready, refused };

struct PeragusMedia {
    std::atomic<MediaState> state{MediaState::pending};
    std::array<BY_HANDLE_FILE_INFORMATION, 3> files{};
};

struct FlightVisit {
    Route route = Route::none;
    TripPhase phase = TripPhase::idle;
    FlightOrigin origin;
    StoryKey key{};
    ULONGLONG began{}, next{};
    bool won{}, invalid{}, afterDeadline{}, dialogOpen{};
    int peragusRoute{};
    const char* proof{};
    Visit nativeVisit;
    so01::host::Trip trip;
    so01::host::Plan plan;
    flight::PackPin pack;
    Approved approval{};
    so01::Result outcome = so01::Result::aborted;
    int credits{-1};
    std::unique_ptr<flight::Peer> peer;
    std::shared_ptr<PeragusMedia> media;
};
inline FlightVisit flightVisit;
inline bool peragusEnabled{};
inline constexpr char stageScriptSha[] = "02f78b010a5d3decbfe34928add8990feb2cb775e67f480283209275713baff7";
inline constexpr char hawkSha[] = "928446d197abdf7ab7d41830333a59fde8c3e9217ffa9a200c94cf834fa2a4c5";

struct PeragusSignal {
    Address globals{};
    DWORD time{};
    unsigned source{};
};
inline PeragusSignal peragusSignal;
inline FlightOrigin peragusDelivered;

inline void invalidateOnLoad() {
    pending = {};
    settled = {};
    dxun = {};
    peragusSignal = {};
    peragusDelivered = {};
}

inline bool launchBusy() {
    return flightVisit.phase != TripPhase::idle ||
           telos_return203::boarding.state != telos_return203::BoardingState::idle;
}

inline FlightOrigin captureOrigin() {
    Address app{}, server{};
    const auto module = telos_return203::currentModule(app, server);
    std::string current;
    int loading{};
    if (!module || !native::read(server + 0x100b4, loading) || loading ||
        !native::readString(module + 0x5c, current, true) || current != "003ebo")
        return {};
    return {module, server + 0x100fc, server, telos_return203::boardingLoadGeneration};
}

inline bool sameOrigin() {
    const auto s = captureOrigin();
    const auto& o = flightVisit.origin;
    return s.module && s.module == o.module && s.globals == o.globals && s.load == o.load;
}

inline bool peragusMoviesRetired() {
    Address app{}, client{}, internal{};
    int restore{};
    if (!native::read(0x00a1b4a4, app) || !app || !native::read(app + 4, client) || !client ||
        !native::read(client, internal) || !internal || !native::read(internal + 0x200, restore) || restore != 0)
        return false;
    using MovieStatus = int(__thiscall*)(Address);
    return reinterpret_cast<MovieStatus>(0x00740160)(client) == 0;
}

inline void observePeragus(const Address* args) {
    if (!peragusEnabled || !sboption01::current().kja_space_battles_enabled()) return;
    std::string script;
    if (!native::readString(args[1], script)) return;
    unsigned source{};
    if (args[0] == sblive02::galaxyCall + sizeof(sblive02::galaxyBefore) && args[2] == 0x7f000000 && args[3] == 0 &&
        script == "k_sup_galaxymap")
        source = 1;
    if (script == "check_party_gui") source = 4;
    if (!source) return;
    const auto origin = captureOrigin();
    peragusSignal = {origin.globals, GetTickCount(), source};
}

struct MediaPin {
    const wchar_t* name;
    const char* sha;
};
inline constexpr std::array<MediaPin, 3> peragusFilms{{
    {L"PerMov06.bik", "4763ed3b212b29722ace709185c49d08a140e5afc605a8787dcd9c6a23d09bd6"},
    {L"PerMov07.bik", "24b7bfefee85eb75550f927b0e74c718f8ddd3a5eabfa36494b96250227155bc"},
    {L"TelMov01.bik", "517ab86dbd0a409d64277b3f309a56223d7cd66a3f4ba1011281aa1e158bca89"},
}};

inline bool sameFile(const BY_HANDLE_FILE_INFORMATION& a, const BY_HANDLE_FILE_INFORMATION& b) {
    return a.dwVolumeSerialNumber == b.dwVolumeSerialNumber && a.nFileIndexHigh == b.nFileIndexHigh &&
           a.nFileIndexLow == b.nFileIndexLow && CompareFileTime(&a.ftLastWriteTime, &b.ftLastWriteTime) == 0 &&
           a.nFileSizeHigh == b.nFileSizeHigh && a.nFileSizeLow == b.nFileSizeLow;
}

inline void loadPeragusMedia(FlightVisit& visit) {
    auto media = std::make_shared<PeragusMedia>();
    const auto movies = telos_return203::game / L"movies";
    // The worker only hashes read-only file handles.
    ::kja::flight_win306::startWorker([media, movies] {
        MediaState result = MediaState::refused;
        try {
            bool good = flight::noReparseParents(movies);
            for (size_t i = 0; good && i != peragusFilms.size(); ++i) {
                flight::Handle file(flight::readFile(movies / peragusFilms[i].name));
                good = file.get() && GetFileInformationByHandle(file.get(), &media->files[i]) &&
                       sblive01::lockedHash(file.get(), peragusFilms[i].sha);
            }
            if (good) result = MediaState::ready;
        } catch (...) {}
        media->state.store(result, std::memory_order_release);
    });
    visit.media = std::move(media);
}

inline bool peragusMediaCurrent(const PeragusMedia& media) {
    const auto movies = telos_return203::game / L"movies";
    if (!flight::noReparseParents(movies)) return false;
    for (size_t i = 0; i != peragusFilms.size(); ++i) {
        BY_HANDLE_FILE_INFORMATION check{};
        flight::Handle file(flight::readFile(movies / peragusFilms[i].name));
        if (!file.get() || !GetFileInformationByHandle(file.get(), &check) || !sameFile(media.files[i], check))
            return false;
    }
    return true;
}

inline bool peragusProviders() {
    const auto& path = telos_return203::game;
    using telos_return203::lockFile;
    const auto over = path / L"Override";
    return flight::absent(over / L"check_party_gui.ncs") && lockFile(over / L"k_sup_galaxymap.ncs", scriptSha) &&
           lockFile(over / L"kj_sp221_step.ncs", stageScriptSha) && lockFile(path / L"modules/003ebo.mod", hawkSha) &&
           lockFile(path / L"modules/201tel.mod", "eaa3c419967d522a8ff03c139ed9f83082131b5de25e0e543b33d66f96c580d5");
}

inline bool galaxyProviders() {
    const auto over = telos_return203::game / L"Override";
    return telos_return203::lockFile(over / L"k_sup_galaxymap.ncs", scriptSha) &&
           telos_return203::lockFile(over / L"kj_sp221_step.ncs", stageScriptSha) &&
           galaxyCatalog(over / L"globalcat.2da") && telos_return203::lockFile(over / L"planetary.2da", mapSha);
}

inline bool validEdge() {
    if (!sameOrigin()) return false;
    Address module{}, globals{};
    const auto& v = flightVisit;
    switch (v.route) {
        case Route::peragus:
            return native::firstTelos(v.origin.server) && readNumber(v.origin.globals, "003EBO_RETURN_DEST") == 1;
        case Route::dxun:
            return dxunEdge(module, globals) && globals == v.origin.globals && module == v.origin.module &&
                   readNumber(globals, "KJA_DX162_PHASE") == 0;
        case Route::galaxy:
            globals = v.origin.globals;
            return readNumber(globals, "KJA_SPACE204_MISSES") == v.nativeVisit.misses &&
                   readNumber(globals, "KJA_SPACE204_COOLDOWN") == v.nativeVisit.cooldown &&
                   readNumber(globals, "KJA_SPACE204_VISIT") == v.nativeVisit.counter &&
                   readNumber(globals, "003EBO_RETURN_DEST") == v.nativeVisit.arrival &&
                   readNumber(globals, "003EBO_BACKGROUND") == v.nativeVisit.background &&
                   readNumber(globals, "262TEL_Escape_Telos") == 1 && readNumber(globals, "351NAR_G0T0_Ship") == 0;
        default: return false;
    }
}

inline bool edgeProviders() {
    switch (flightVisit.route) {
        case Route::peragus: return peragusProviders() && flightVisit.media && peragusMediaCurrent(*flightVisit.media);
        case Route::dxun: return dxunProviders();
        case Route::galaxy: return galaxyProviders();
        default: return false;
    }
}

inline const char* routeName(Route route) {
    switch (route) {
        case Route::peragus: return "peragus";
        case Route::dxun: return "dxun";
        case Route::galaxy: return "galaxy";
        default: return "none";
    }
}

inline void beginReturn() {
    auto& v = flightVisit;
    v.peer->beginAsyncReturn();
    v.phase = TripPhase::draining;
    v.began = GetTickCount64();
    v.next = 0;
}

inline bool startFlight() {
    auto& v = flightVisit;
    const auto options = sboption01::current();
    if (!options.kja_space_battles_enabled() || (v.route == Route::galaxy && !options.kja_space_encounters_enabled()))
        return false;
    auto mounted = v.route == Route::dxun ? dxunFlight() : telos_return203::openFlight(v.pack);
    const flight::fs::path visits(native::field(L"handoff_root"));
    if (!mounted || !flight::safePath(visits) || !flight::noReparseParents(visits) || !flight::directory(visits))
        return false;
    flight::Offer offer;
    offer.ticket = sblive01::ticket();
    if (offer.ticket.empty()) return false;
    offer.visit = visits / flight::fs::path(offer.ticket);
    if (!CreateDirectoryW(offer.visit.c_str(), nullptr)) return false;
    offer.key = v.key;
    offer.nativeProofSha = v.proof;
    offer.level = v.route == Route::galaxy ? v.trip.partyLevel : 1;
    offer.width = 1280;
    offer.height = 720;
    auto callbacks = telos_return203::host;
    if (v.route == Route::galaxy) {
        offer.destination = v.trip.destination;
        offer.tripId = sblive01::ticket();
        if (offer.tripId.empty()) return false;
        v.approval = {v.key, v.trip.origin, v.trip.destination, v.trip.seed};
        callbacks.context = &v.approval;
        callbacks.qualifiedTravel = &matches;
    } else if (v.route == Route::peragus) {
        offer.story = flight::camp::Story::peragus;
        offer.destination = "003ebo";
    } else {
        offer.story = flight::camp::Story::dxun;
        offer.destination = "421dxn";
    }
    v.peer = std::make_unique<flight::Peer>(callbacks, true);
    bool launched{};
    if (v.route == Route::galaxy) {
        if (v.peer->arm(std::move(offer), std::move(mounted))) {
            const auto binding = v.peer->travelBinding();
            const auto token = v.peer->ticket(v.key);
            launched =
                binding.prepare(binding.context, v.trip, v.plan, v.key, token) && binding.launch(binding.context);
        }
    } else {
        launched = v.peer->beginHeldK2(std::move(offer), std::move(mounted), sboption01::current());
    }
    sblive02::reporter("SPACEASYNC221 route=%s %s checkpoint=%llu visit=%llu", routeName(v.route),
                       launched ? "launch" : "launch_refused", static_cast<unsigned long long>(v.key.checkpoint),
                       static_cast<unsigned long long>(v.key.visit));
    if (!launched) return false;
    v.began = GetTickCount64();
    v.phase = TripPhase::flying;
    return true;
}

inline bool foregroundReleased() {
    const auto& host = telos_return203::host;
    const auto window = flight::ownedWindow(host);
    return window && GetForegroundWindow() == window && host.releasedControls && host.releasedControls(host.context);
}

inline void tickFlightImpl(ULONGLONG now) {
    auto& v = flightVisit;
    if (v.phase == TripPhase::idle || v.dialogOpen || now < v.next) return;
    v.next = now + 100;
    if (!v.invalid && !validEdge()) {
        v.invalid = true;
        v.won = false;
        if (v.phase == TripPhase::flying) beginReturn();
        sblive02::reporter("SPACEASYNC221 route=%s invalidated owner_changed=1", routeName(v.route));
    }
    if (v.invalid && !v.peer) {
        v = {};
        return;
    }

    switch (v.phase) {
        case TripPhase::offered:
            if (v.route == Route::peragus) {
                if (!peragusMoviesRetired()) break;
                if (!v.media) {
                    loadPeragusMedia(v);
                    v.began = now;
                }
                const auto media = v.media->state.load(std::memory_order_acquire);
                if (media == MediaState::pending) {
                    if (now - v.began < 15000) break;
                    v.phase = TripPhase::hold;
                    sblive02::reporter("SPACEASYNC221 route=peragus hold reason=movie_check_deadline");
                    break;
                }
                if (media == MediaState::refused || !peragusMediaCurrent(*v.media)) {
                    v.phase = TripPhase::hold;
                    sblive02::reporter("SPACEASYNC221 route=peragus hold reason=movie_provider");
                    break;
                }
            }
            if (!foregroundReleased()) break;
            if (startFlight()) break;
            if (v.peer)
                beginReturn();
            else
                v.phase = v.route == Route::galaxy ? TripPhase::ready : TripPhase::decision;
            break;
        case TripPhase::flying: {
            if (v.route == Route::galaxy) {
                const auto binding = v.peer->travelBinding();
                if (!binding.poll(binding.context, v.outcome, v.credits) && now - v.began < 300000) break;
            } else {
                using Result = flight::camp::Result;
                const auto receipt = v.peer->pollHeldTelos();
                if (receipt.result == Result::pending && now - v.began < 900000) break;
                const auto story = v.route == Route::dxun ? flight::camp::Story::dxun : flight::camp::Story::peragus;
                v.credits = receipt.credited;
                v.won = receipt.result == Result::victory && receipt.key == v.key && receipt.story == story &&
                        (v.route == Route::dxun ? dxun_return180::fighterKillsValid(receipt.credited)
                                                : receipt.credited == 0);
            }
            beginReturn();
            break;
        }
        case TripPhase::draining:
            if (auto restored = v.peer->pollAsyncReturn()) {
                v.peer.reset();
                if (v.invalid) {
                    v = {};
                    break;
                }
                if (!*restored || v.afterDeadline)
                    v.phase = TripPhase::hold;
                else if (v.route == Route::galaxy) {
                    const auto effect = so01::host::resolve(v.trip, v.plan, v.outcome, v.credits);
                    v.phase = effect.continuation == so01::host::Continuation::reloadCheckpoint ? TripPhase::decision
                                                                                                : TripPhase::ready;
                } else
                    v.phase = v.won ? TripPhase::ready : TripPhase::decision;
            } else if (now - v.began >= 15000 && !v.afterDeadline) {
                v.afterDeadline = true;
                sblive02::reporter("SPACEASYNC221 route=%s drain_deadline story_held=1", routeName(v.route));
            }
            break;
        case TripPhase::decision: {
            if (!foregroundReleased()) break;
            const auto window = flight::ownedWindow(telos_return203::host);
            v.dialogOpen = true;
            const int choice =
                MessageBoxW(window, L"The flight ended before arrival. Retry, or cancel and reload before departure.",
                            L"Campaign space flight", MB_RETRYCANCEL | MB_ICONWARNING);
            v.dialogOpen = false;
            if (choice != IDRETRY || !validEdge() || !edgeProviders() || !++v.key.visit) {
                v.phase = TripPhase::hold;
                break;
            }
            v.won = false;
            v.credits = -1;
            v.outcome = so01::Result::aborted;
            v.phase = TripPhase::offered;
            break;
        }
        default: break;
    }
}

inline void tickFlight(ULONGLONG now) {
    if (GetCurrentThreadId() != sblive02::ownerThread) return;
    try {
        tickFlightImpl(now);
    } catch (...) {
        auto& v = flightVisit;
        v.invalid = true;
        if (v.peer && v.phase != TripPhase::draining)
            beginReturn();
        else if (!v.peer)
            v.phase = TripPhase::hold;
        sblive02::reporter("SPACEASYNC221 route=%s refused exception", routeName(v.route));
    }
}

inline unsigned char beginPeragus(Address globals, unsigned source) {
    if (!peragusEnabled ||
        !sblive02::qualification.allows(sblive02::Beat::peragus, sboption01::current().kja_space_battles_enabled()))
        return 0;
    const auto signal = std::exchange(peragusSignal, PeragusSignal{});
    if (signal.globals != globals || signal.source != source || GetTickCount() - signal.time > 1000) return 0;
    if (launchBusy()) return 1;
    const auto origin = captureOrigin();
    if (origin.module == peragusDelivered.module && origin.globals == peragusDelivered.globals &&
        origin.load == peragusDelivered.load)
        return 1;
    if (!origin.module || origin.globals != globals || !native::firstTelos(origin.server) ||
        readNumber(globals, "003EBO_RETURN_DEST") != 1 || !peragusProviders())
        return 0;
    const auto checkpoint = ++telos_return203::transitionSerial;
    if (!checkpoint) return 0;
    FlightVisit v;
    v.origin = origin;
    v.route = Route::peragus;
    v.phase = TripPhase::offered;
    v.key = {checkpoint, 1};
    v.peragusRoute = source;
    v.proof = source == 1 ? scriptSha : hawkSha;
    v.pack = {L"content/packs/authored/k2.peragus_chase.v1.zip", flight_pins306::k2_peragus_chase_v1_pack,
              flight_pins306::k2_peragus_chase_v1_scene};
    flightVisit = std::move(v);
    sblive02::reporter("SPACEASYNC221 offered route=peragus source=%s", source == 1 ? "galaxy" : "party");
    return 1;
}

inline unsigned char beginDxun(Address globals) {
    if (!dxunEnabled ||
        !sblive02::qualification.allows(sblive02::Beat::dxun, sboption01::current().kja_space_battles_enabled()) ||
        globals != dxun.globals)
        return 0;
    if (launchBusy() || dxun.delivered) return 2;
    if (!std::exchange(dxun.armed, false)) return 0;
    const auto origin = captureOrigin();
    Address module{}, resolved{};
    if (!dxunEdge(module, resolved) || module != origin.module || module != dxun.module || globals != resolved ||
        !dxunProviders())
        return 0;
    const auto checkpoint = ++telos_return203::transitionSerial;
    if (!checkpoint) return 0;
    const auto visits = flight::campaignVisitRoot(telos_return203::game);
    if (!flight::safePath(visits) || !flight::noReparseParents(visits) || !flight::directory(visits)) return 0;
    dxun.delivered = true; // Claim before the window pump can reenter the dialogue.
    space_hold355::Screen screen355{flight::ownedWindow(telos_return203::host)};
    auto mounted =
        space_hold355::checked(telos_return203::host, "k2.dxun_first_arrival.v1", []() { return dxunFlight(); });
    if (!mounted) return 0;
    const bool won = telos_return203::attempt(std::move(mounted), visits, {checkpoint, 1}, sboption01::current(),
                                              flight::camp::Story::dxun, "421dxn", dxunStockSha);
    const auto after = captureOrigin();
    if (after.module != origin.module || after.globals != globals || after.load != origin.load ||
        !dxunEdge(module, resolved) || module != origin.module || resolved != globals ||
        readNumber(globals, "KJA_DX162_PHASE") != 0)
        return 2;
    // Zero keeps the original turret. One lets the dialogue script settle on the Hawk.
    const bool direct = won && dxunProviders();
    if (sblive02::reporter)
        sblive02::reporter("ONDTURRET50 route=dxun outcome=%s next=%s", direct ? "win" : "fallback",
                           direct ? "003ebo" : "421dxn");
    return direct ? 1 : 0;
}

inline unsigned char beginGalaxy(Address globals) {
    const Visit v = std::exchange(pending, Visit{});
    settled = {};
    if (!v.ordinary || !galaxyEnabled || globals != v.globals || launchBusy() || GetTickCount() - v.time > 1000 ||
        !galaxyProviders()) {
        s355("begin", 1);
        return 0;
    }
    const int arrival = readNumber(globals, "003EBO_RETURN_DEST");
    const int background = readNumber(globals, "003EBO_BACKGROUND");
    if ((v.to == 6 && (arrival != 3 || background != 3)) || (v.to == 3 && (arrival != 6 || background != 6))) {
        s355("begin", 2);
        return 0;
    }
    auto same = [&]() {
        const auto o = captureOrigin();
        Address app{}, server{};
        return v.module == o.module && v.globals == o.globals && v.load == o.load &&
               telos_return203::currentModule(app, server) == o.module && queue368(app, server, false, v.to) &&
               readNumber(globals, "003EBO_RETURN_DEST") == arrival &&
               readNumber(globals, "003EBO_BACKGROUND") == background &&
               readNumber(v.globals, "KJA_SPACE204_VISIT") == v.counter &&
               readNumber(v.globals, "KJA_SPACE204_MISSES") == v.misses &&
               readNumber(v.globals, "KJA_SPACE204_COOLDOWN") == v.cooldown;
    };
    settled = travel368Visit(
        v, so01::Campaign::k2, telos_return203::game, telos_return203::host,
        [](const flight::PackPin& pin) { return telos_return203::openFlight(pin); }, same);
    return settled.code;
}

inline unsigned char resultFor(Address globals, Route route, unsigned source = 0) {
    auto& v = flightVisit;
    const unsigned char missing = route == Route::galaxy ? 7 : 0;
    if (v.route != route || (route == Route::peragus && v.peragusRoute != static_cast<int>(source)) ||
        globals != v.origin.globals || v.invalid || !validEdge())
        return missing;
    if (v.phase == TripPhase::hold) return route == Route::galaxy ? 7 : 2;
    if (v.phase != TripPhase::ready || v.dialogOpen || !foregroundReleased()) return route == Route::galaxy ? 8 : 3;
    if (!edgeProviders()) {
        v.phase = TripPhase::hold;
        return route == Route::galaxy ? 7 : 2;
    }
    sblive02::reporter("SPACEASYNC221 consume route=%s credits=%d", routeName(route), v.credits);
    if (route == Route::galaxy) {
        settled = finish(v.nativeVisit, so01::host::resolve(v.trip, v.plan, v.outcome, v.credits));
        // Only a current, consumed abort may release the original queue without settlement.
        const unsigned char code = settled.code ? settled.code : 9;
        v = {};
        return code;
    }
    if (route == Route::dxun) dxun.delivered = true;
    if (route == Route::peragus) peragusDelivered = v.origin;
    v = {};
    return 1;
}

} // namespace kja::galaxy_travel204

//  SPDX-License-Identifier: GPL-2.0-only
//  Authored terminal and frame callbacks run on the same game thread.
struct DepartureLocation {
    Address module{}, globals{};
    bool operator==(const DepartureLocation& other) const { return module == other.module && globals == other.globals; }
};
inline DepartureLocation (*authoredLocation)(){};
inline volatile LONG authoredLoadGeneration{};

inline LONG currentDepartureLoad() {
    return InterlockedCompareExchange(&authoredLoadGeneration, 0, 0);
}
inline void invalidateDepartureLoad() {
    InterlockedIncrement(&authoredLoadGeneration);
}

struct DepartureOffer {
    DepartureLocation location;
    LONG load{};
};
inline DepartureOffer departureOffer;

enum class DeparturePhase { idle, ready, preparing, flying, draining, choice, prompt, victory, hold };
struct DepartureVisit {
    DeparturePhase phase = DeparturePhase::idle;
    DepartureOffer owner;
    std::uint64_t id{}, visit{};
    ULONGLONG launched{}, draining{}, nextCheck{};
    bool accepted{}, invalidated{}, drainTimedOut{};
    ULONGLONG checkingSince{};
    flight::fs::path visitRoot;
    std::shared_ptr<space_window251::PendingProduct<flight::VerifiedProduct>> checking;
    std::unique_ptr<flight::Peer> peer;
};
inline DepartureVisit departure;

inline bool currentDeparture(const DepartureOffer& owner) {
    return owner.location.module && owner.location.globals && authoredLocation &&
           owner.load == currentDepartureLoad() && authoredLocation() == owner.location;
}

inline bool offerDeparture(Address globals) {
    if (departure.phase != DeparturePhase::idle || !authoredLocation || !mailboxRequested()) return false;
    departureOffer = {};
    const auto place = authoredLocation();
    if (!place.module || !globals || place.globals != globals) return false;
    departureOffer = {place, currentDepartureLoad()};
    return true;
}

inline void beginDepartureReturn(bool accepted, ULONGLONG now) {
    departure.accepted = accepted;
    departure.peer->beginAsyncReturn();
    departure.phase = DeparturePhase::draining;
    departure.draining = now;
}

inline bool prepareDeparture() {
    if (!mailboxRequested()) return false;
    const flight::fs::path visits(native::field(L"handoff_root"));
    if (!flight::safePath(visits)) return false;
    using Check = space_window251::PendingProduct<flight::VerifiedProduct>;
    auto pending = Check::start([root = game, nonce = launchNonce,
                                 visits]() -> std::unique_ptr<flight::VerifiedProduct> {
        if (!flight::noReparseParents(visits) || !flight::directory(visits) || !authoredScripts(root) ||
            !provider(root / L"modules/ebo_m12aa.mod", hawkSha) ||
            !provider(root / L"movies/11a.bik", "13fb5684416cf6dda8188476be125c610806c4cae5b3f787b0648edbaeb71fa7") ||
            !provider(root / L"movies/11b.bik", filmSha) ||
            !provider(root / L"movies/05_2a.bik", "d1a1d7f6fc7a3b7145a911c7ed00da61f56edbb971727ae14a3e47435572420c"))
            return {};
        return product(root, nonce);
    });
    if (!pending) return false;
    departure.checking = std::move(pending);
    departure.visitRoot = visits;
    departure.checkingSince = GetTickCount64();
    departure.phase = DeparturePhase::preparing;
    return true;
}

inline bool launchDeparture(std::unique_ptr<flight::VerifiedProduct> mounted, const flight::fs::path& visits) {
    const auto id = departure.visit + 1;
    if (!mounted || !id || !mailboxRequested()) return false;
    flight::Offer offer;
    offer.ticket = sblive01::ticket();
    if (offer.ticket.empty()) return false;
    offer.visit = visits / flight::fs::path(offer.ticket);
    if (!CreateDirectoryW(offer.visit.c_str(), nullptr)) return false;
    offer.key = {departure.id, id};
    offer.story = flight::camp::Story::tarisEscape;
    offer.destination = "ebo_m12aa";
    offer.nativeProofSha = authoredEntrySha;
    offer.level = 1;
    offer.width = 1280;
    offer.height = 720;
    departure.visit = id;
    departure.peer = std::make_unique<flight::Peer>(port, true);
    departure.phase = DeparturePhase::flying;
    if (!departure.peer->beginHeldTaris(std::move(offer), std::move(mounted), sboption01::current())) {
        beginDepartureReturn(false, GetTickCount64());
        return true;
    }
    departure.launched = GetTickCount64();
    report("TARISASYNC220 launch story=tarisEscape id=%llu visit=%llu before_stock_movie_queue=1 game_pump=running",
           static_cast<unsigned long long>(departure.id), static_cast<unsigned long long>(departure.visit));
    return true;
}

inline void departureFrame() {
    using Phase = DeparturePhase;
    if (departure.phase == Phase::idle || GetCurrentThreadId() != ownerThread) return;
    const auto now = GetTickCount64();
    if (now < departure.nextCheck) return;
    departure.nextCheck = now + 100;
    if (!currentDeparture(departure.owner)) {
        departure.invalidated = true;
        if (departure.phase == Phase::flying) beginDepartureReturn(false, now);
        if (departure.phase != Phase::draining) {
            departure = {};
            return;
        }
    }
    if (departure.phase == Phase::ready) {
        const auto window = flight::ownedWindow(port);
        if (window && GetForegroundWindow() == window && port.releasedControls && port.releasedControls(port.context)) {
            if (!prepareDeparture()) departure.phase = Phase::hold;
        }
        return;
    }
    if (departure.phase == Phase::preparing) {
        if (!departure.checking->done.load(std::memory_order_acquire)) {
            if (now - departure.checkingSince >= 20000) {
                departure.checking.reset();
                departure.phase = Phase::hold;
            }
            return;
        }
        if (!departure.checking->product) {
            departure.checking.reset();
            departure.phase = Phase::hold;
            report("TARISASYNC220 hold reason=story_provider_or_visit_root");
            return;
        }
        const auto window = flight::ownedWindow(port);
        if (window && GetForegroundWindow() == window && port.releasedControls && port.releasedControls(port.context)) {
            auto product = std::move(departure.checking->product);
            departure.checking.reset();
            if (!launchDeparture(std::move(product), departure.visitRoot)) departure.phase = Phase::hold;
        }
        return;
    }
    if (departure.phase == Phase::flying) {
        using Result = flight::camp::Result;
        const auto result = departure.peer->pollHeldTaris();
        if (result.result == Result::pending && now - departure.launched < 900000) return;
        const auto expected = flight::scene(flight::camp::Story::tarisEscape, 1);
        const flight::camp::Key key{departure.id, departure.visit};
        beginDepartureReturn(result.result == Result::victory && result.key == key &&
                                 result.story == flight::camp::Story::tarisEscape &&
                                 result.credited == expected.credits,
                             now);
    }
    if (departure.phase != Phase::draining) return;
    const auto returned = departure.peer->pollAsyncReturn();
    if (!returned) {
        if (!departure.drainTimedOut && now - departure.draining >= 15000) {
            departure.drainTimedOut = true;
            report("TARISASYNC220 hold reason=job_drain_timeout stock_queue_calls=0");
        }
        return;
    }
    departure.peer.reset();
    if (departure.invalidated) {
        departure = {};
        return;
    }
    const auto accepted = *returned && !departure.drainTimedOut && departure.accepted;
    departure.phase = !*returned || departure.drainTimedOut ? Phase::hold : accepted ? Phase::victory : Phase::choice;
    report("TARISASYNC220 job_drained=1 controls_reset=%d accepted=%d", int(*returned), int(accepted));
}

inline void tickDeparture() {
    try {
        departureFrame();
    } catch (...) {
        if (departure.peer && departure.phase == DeparturePhase::flying)
            beginDepartureReturn(false, GetTickCount64());
        else if (departure.phase != DeparturePhase::draining)
            departure.phase = DeparturePhase::hold;
        report("TARISASYNC220 hold reason=handoff_failure stock_queue_calls=0");
    }
}

inline unsigned char authoredDeparture(Address globals) {
    using Phase = DeparturePhase;
    if (departure.phase == Phase::idle) {
        const auto owner = std::exchange(departureOffer, {});
        if (owner.location.globals != globals || !currentDeparture(owner)) return 0;
        if (!mailboxRequested()) return 2;
        const auto id = ++serial;
        if (!id) return 0;
        departure.owner = owner;
        departure.id = id;
        departure.phase = Phase::ready;
        return 3;
    }
    if (departure.owner.location.globals != globals || !currentDeparture(departure.owner) || departure.drainTimedOut)
        return 0;
    const auto window = flight::ownedWindow(port);
    if (departure.phase == Phase::choice || departure.phase == Phase::victory) {
        if (!window || !port.releasedControls) {
            departure = {};
            return 0;
        }
        if (GetForegroundWindow() != window || !port.releasedControls(port.context)) return 3;
    }
    if (departure.phase == Phase::choice) {
        const auto id = departure.id;
        departure.phase = Phase::prompt;
        const auto selection =
            MessageBoxW(window, L"The flight ended before the sixth fighter fell. Retry, or cancel to stay here.",
                        L"Campaign space flight", MB_RETRYCANCEL | MB_ICONWARNING);
        if (departure.id != id || !currentDeparture(departure.owner)) return 0;
        if (selection == IDRETRY) {
            departure.phase = Phase::ready;
            return 3;
        }
        departure = {};
        report("TARISASYNC220 hold reason=cancel stock_queue_calls=0");
        return 0;
    }
    if (departure.phase == Phase::victory) {
        departure = {};
        report("TARIS215 accepted result=jumped_taris_blockade kills=6 resume=11a,11b,05_2a");
        return 1;
    }
    if (departure.phase == Phase::hold) {
        departure = {};
        return 0;
    }
    return 3;
}

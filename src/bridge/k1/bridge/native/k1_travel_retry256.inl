//  SPDX-License-Identifier: GPL-2.0-only
//  Included by the K1 Galaxy Map owner after the native settlement helpers.
inline Settlement runRetainedTravel(Visit visit, so01::host::Trip trip, const so01::host::Plan& plan,
                                    const space_campaign158::PackRow& row) {
    const auto& game = taris_return181::game;
    const flight::fs::path visits(native::field(L"handoff_root"));
    if (!flight::safePath(visits) || !flight::noReparseParents(visits) || !flight::directory(visits)) return {};
    const flight::PackPin pack{so01::host::ascii(row.target), row.archiveSha, row.sceneSha};
    const auto checkpoint = static_cast<std::uint64_t>(trip.seed) + 1;
    const auto tripId = sblive01::ticket();
    if (tripId.empty()) return {};

    const auto load = taris_return181::currentDepartureLoad();
    const auto sameVisit = [&]() {
        Address app{}, server{};
        return taris_return181::currentDepartureLoad() == load && currentModule(app, server) == visit.module &&
               server + 0x100fc == visit.globals && readNumber(visit.globals, "KJA_SPACE204_MISSES") == visit.misses &&
               readNumber(visit.globals, "KJA_SPACE204_COOLDOWN") == visit.cooldown &&
               readNumber(visit.globals, "KJA_SPACE204_VISIT") == visit.counter;
    };
    while (sameVisit()) {
        if (!sboption01::current().kja_space_encounters_enabled()) return {};
        auto mounted = taris_return181::product(game, taris_return181::launchNonce, &pack);
        if (!mounted) return {};
        Approved approval{{checkpoint, trip.visit}, trip.origin, trip.destination, trip.seed};
        auto callbacks = taris_return181::port;
        callbacks.context = &approval;
        callbacks.qualifiedTravel = &matches;
        flight::Peer peer(callbacks, true);
        flight::Offer offer;
        offer.ticket = sblive01::ticket();
        offer.tripId = tripId;
        if (offer.ticket.empty()) return {};
        offer.visit = visits / flight::fs::path(offer.ticket);
        if (!CreateDirectoryW(offer.visit.c_str(), nullptr)) return {};
        offer.key = approval.key;
        offer.destination = trip.destination;
        offer.nativeProofSha = scriptSha;
        offer.level = trip.partyLevel;
        offer.width = 1280;
        offer.height = 720;
        if (!peer.arm(std::move(offer), std::move(mounted))) return {};

        const auto binding = peer.travelBinding();
        const auto token = peer.ticket(approval.key);
        auto result = so01::Result::aborted;
        int credits = -1;
        if (binding.prepare(binding.context, trip, plan, approval.key, token) && binding.launch(binding.context)) {
            const auto began = GetTickCount64();
            while (!binding.poll(binding.context, result, credits) && GetTickCount64() - began < 300000) {
                peer.serviceHost();
                Sleep(25);
            }
        }
        if (!peer.returnSynchronous()) return {};
        if (!sameVisit()) return {};
        const auto effect = so01::host::resolve(trip, plan, result, credits);
        auto choice = flight::RetryChoice::cancel;
        if (effect.result == so01::Result::destroyed)
            choice = flight::retryFlight(taris_return181::port,
                                         L"The Hawk was destroyed. Retry the encounter or continue the original trip.");
        if (choice == flight::RetryChoice::owner_lost || !sameVisit()) return {};
        if (choice != flight::RetryChoice::retry) {
            sblive02::reporter("STORYFLIGHT256 K1 travel from=%s to=%s outcome=%u xp=%d visit=%llu", trip.origin,
                               trip.destination, static_cast<unsigned>(effect.result), effect.xp, trip.visit);
            return finish(visit, effect);
        }
        trip.visit = ++visitSerial;
        if (!trip.visit) return {};
    }
    return {};
}

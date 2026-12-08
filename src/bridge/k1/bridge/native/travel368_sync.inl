//  SPDX-License-Identifier: GPL-2.0-only
//  Inside galaxy_travel204. Both hosts keep the original map VM stack alive.
inline bool travelActive368{};
inline bool forceWriteFailed368{};

template <class Open, class Current>
inline Settlement travel368Visit(const Visit& visit, so01::Campaign campaign, const flight::fs::path& game,
                                 flight::HostPort callbacks, Open open, Current current) {
    if (!visit.ordinary || travelActive368 || !current() || !inActionMode || !inActionMode()) {
        s355("visit", 1);
        return {};
    }
    struct Busy {
        Busy() { travelActive368 = true; }
        ~Busy() { travelActive368 = false; }
    } busy;
    so01::host::Trip trip;
    trip.visit = ++visitSerial;
    trip.campaign = campaign;
    trip.origin = world(visit.from);
    trip.destination = world(visit.to);
    trip.seed = travel368::seed(visit.counter, visit.from, visit.to);
    trip.partyLevel = visit.level;
    trip.cooldown = visit.cooldown;
    trip.misses = visit.misses & travel368::missMask;
    const int won = visit.misses & (travel368::firstBoss | travel368::secondBoss);
    trip.options = sboption01::current();
    trip.k2BountyActive = campaign == so01::Campaign::k2;
    trip.atK1EligibleRoll = campaign == so01::Campaign::k1;
    trip.exactProducer = true;
    trip.ordinaryApprovedRoute = true;
    trip.storyLocked = false;
    const bool forceBoss = native::field(L"travel_force368") == L"2";
    const bool forceRequested = forceBoss || native::field(L"travel_force368") == L"1";
    if (!forceRequested) forceWriteFailed368 = false;
    const bool forced = forceRequested && !forceWriteFailed368;
    int boss = 0;
    const auto plan = travel368::decide(trip, forced, bossRoute368, won, visit.exchange, forced && forceBoss, &boss);
    if (!plan.eligible) {
        s355("visit", 2);
        return {};
    }
    // Code 1 is the original map program's counters-only result. That program owns both the three global writes and the
    // one original arrival.
    const Settlement counters{visit.globals,
                              1,
                              {static_cast<unsigned char>(plan.nextMisses | won),
                               static_cast<unsigned char>(plan.nextCooldown),
                               static_cast<unsigned char>((visit.counter + 1) % 127)},
                              0};
    if (sblive02::reporter)
        sblive02::reporter(
            "SPACE355 plan eligible=%d launch=%d hunter=%d faction=%d count=%d chance=%d misses=%d cooldown=%d counter=%d level=%d boss=%d",
            int(plan.eligible), int(plan.launch), int(plan.hunter), int(plan.contact.faction), int(plan.contact.count),
            int(plan.chance), trip.misses, trip.cooldown, visit.counter, visit.level, boss);
    if (!plan.launch) return counters;
    auto outcome355 = so01::Result::aborted;
    const auto* row = space_campaign158::selectPack(flight::travelScene(trip, plan), true);
    if (!row) {
        s355("visit", 3);
        return {};
    }
    const flight::PackPin pin{so01::host::ascii(row->target), row->archiveSha, row->sceneSha};
    space_hold355::Screen screen355{flight::ownedWindow(callbacks)};
    auto product =
        space_hold355::checked(callbacks, space_hold355::missionOf(row->target), [open, pin]() { return open(pin); });
    if (!product) {
        s355("visit", 4);
        return {};
    }
    const auto visits = flight::campaignVisitRoot(game);
    if (visits.empty()) {
        s355("visit", 5);
        return {};
    }
    Approved approval{
        {static_cast<std::uint64_t>(trip.seed) + 1, trip.visit}, trip.origin, trip.destination, trip.seed};
    callbacks.context = &approval;
    callbacks.qualifiedTravel = &matches;
    flight::Peer peer(callbacks, true);
    flight::Offer offer;
    offer.ticket = sblive01::ticket();
    offer.tripId = sblive01::ticket();
    if (offer.ticket.empty() || offer.tripId.empty()) {
        s355("visit", 6);
        return {};
    }
    offer.visit = visits / flight::fs::path(offer.ticket);
    if (!CreateDirectoryW(offer.visit.c_str(), nullptr)) {
        s355("visit", 7);
        return {};
    }
    offer.key = approval.key;
    offer.destination = trip.destination;
    offer.nativeProofSha = scriptSha;
    offer.level = trip.partyLevel;
    offer.width = 1280;
    offer.height = 720;
    if (!peer.arm(std::move(offer), std::move(product))) {
        s355("visit", 8);
        return {};
    }
    const auto binding = peer.travelBinding();
    if (!binding.prepare(binding.context, trip, plan, approval.key, peer.ticket(approval.key))) {
        s355("visit", 9);
        return {};
    }
    const bool launched = binding.launch(binding.context);
    if (launched) {
        if (forced)
            forceWriteFailed368 = !WritePrivateProfileStringW(L"sbseam03", L"travel_force368", L"0", native::ini());
        auto result = so01::Result::aborted;
        int credits = -1;
        const auto start = GetTickCount64();
        while (GetTickCount64() - start < 900000 && !binding.poll(binding.context, result, credits)) {
            peer.serviceHost();
            if (space_hold355::frame) space_hold355::frame();
            Sleep(25);
        }
        outcome355 = result;
        sblive02::reporter(
            "SPACETRAVEL368 from=%s to=%s level=%d counter=%d seed=%u result=%u credits=%d boss=%d pack=%s",
            trip.origin, trip.destination, trip.partyLevel, visit.counter, trip.seed, unsigned(result), credits, boss,
            row->target);
    }
    ClipCursor(nullptr);
    const bool shown355 = space_window251::loadingShownOnce;
    const bool restored = peer.returnSynchronous();
    if (!(launched && restored && current())) {
        s355("visit", 10);
        return {};
    }
    auto settledCounters = counters;
    // A boss that was on screen never comes again, won or lost.
    if (boss && (shown355 || outcome355 == so01::Result::arrived))
        settledCounters.values[0] = static_cast<unsigned char>(settledCounters.values[0] | boss);
    return settledCounters;
}

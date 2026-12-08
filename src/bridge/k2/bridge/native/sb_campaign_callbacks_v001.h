//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "sbint16_campaign_v001.h"
#include "space_options_ini_SBOPTION01_v001.h"
#include "sbc_story_policy_v001.h"

namespace sbcampaign01 {
using so01::Campaign;
using travelenc01::Boundary;
using travelenc01::Commit;
using travelenc01::Effect;
using travelenc01::Key;
using travelenc01::Phase;
using travelenc01::Record;
using travelenc01::Route;
using travelenc01::Status;

enum class Story { starForgeLight, starForgeDark, dxun, telosRavager, tarisEscape, peragus };
enum class Result { pending, victory, retreat, defeat, failed };
enum class Branch { galaxyMap, starForgeLight, starForgeDark, dxun, telosRavager, tarisEscape, peragus };

struct Evidence {
    Campaign campaign = Campaign::k2;
    Branch branch = Branch::galaxyMap;
    const char* module = nullptr;
    const char* script = nullptr;
    bool effectiveProviderVerified = false;
    bool exactActionVerified = false;
    bool storyConditionsVerified = false;
    sbcCutscene01::Proof cutscene{};
    bool ordinaryArrivalRetained = false;
    bool travelRetryStartsAtOpening = false;
};

inline bool equal(const char* value, const char* expected) {
    return value && std::strcmp(value, expected) == 0;
}

inline bool verified(const Evidence& evidence) {
    return evidence.effectiveProviderVerified && evidence.exactActionVerified && evidence.storyConditionsVerified;
}

inline constexpr Campaign buildCampaign = Campaign::k2;

inline bool matches(const Evidence& e, Story story) {
    if (!verified(e) || e.campaign != buildCampaign) return false;
    using sbcCutscene01::Seam;
    switch (story) {
        case Story::dxun:
            return e.branch == Branch::dxun && equal(e.module, "003ebo") && equal(e.script, "a_to_421dxn") &&
                   e.cutscene.ready(Seam::turret);
        case Story::telosRavager:
            return e.branch == Branch::telosRavager && equal(e.module, "222tel") && equal(e.script, "a_to851") &&
                   e.cutscene.ready(Seam::shuttle);
        case Story::peragus:
            return e.branch == Branch::peragus && equal(e.module, "003ebo") && equal(e.script, "a_next_scene") &&
                   e.cutscene.ready(Seam::chase);
        default: return false;
    }
}

struct Receipt {
    Key key{};
    Story story = Story::starForgeLight;
    Result result = Result::pending;
    int credited = -1;
};

// A false prepare leaves the native action runnable. Stop is idempotent and owns only that child.
struct StoryBinding {
    void* context = nullptr;
    bool (*prepare)(void*, const Evidence&, Story, const Key&, const std::string&, sboption01::Options) = nullptr;
    bool (*park)(void*, const Key&) = nullptr;
    bool (*launch)(void*) = nullptr;
    Receipt (*poll)(void*) = nullptr;
    void (*stop)(void*) = nullptr;
    Boundary durable{};
};

struct FlightPeer {
    void* context = nullptr;
    decltype(StoryBinding::prepare) prepare = nullptr;
    decltype(StoryBinding::launch) launch = nullptr;
    decltype(StoryBinding::poll) poll = nullptr;
    decltype(StoryBinding::stop) stop = nullptr;
    bool (*returnComplete)(void*) = nullptr;

    bool required = false;

    bool bound() const { return prepare && launch && poll && stop && returnComplete; }
};

inline bool (*rustModeEnabled)() = nullptr;

inline bool parked(Boundary boundary, const Key& key) {
    Record record;
    return boundary.read && boundary.select && boundary.reconcile &&
           boundary.read(boundary.context, key, record) == Status::available && record.key == key &&
           record.phase == Phase::parked;
}

class Callbacks {
public:
    using Log = void (*)(const char*, ...);

    void configure(Campaign campaign, DWORD ownerThread, Log reporter) {
        host = campaign;
        thread = ownerThread;
        logging = reporter;
        // The independent chase offer is after the original 107PER boarding flow.
        if (logging) logging("SBOPTION01 callbacks initialized host=%d", int(host));
    }

    // Registration is called by the exact producer only after executable/action preimages, checkout, paired native
    // comparison and recovery prove this host. Without registration no offer, even one made with a live INI flag, can
    // park.
    bool registerProducer(Campaign campaign, bool nativeComparisonPassed) {
        if (!onThread() || campaign != host || campaign != buildCampaign || !nativeComparisonPassed || admitted)
            return false;
        admitted = true;
        if (logging) logging("SBCAMPAIGN01 admitted host=%d", int(host));
        return true;
    }

    bool onTravel(const Evidence& e, so01::host::Trip trip, const so01::host::Install& install, const Key& key,
                  travelenc01::Session::Binding owner, const std::string& ticket,
                  travelenc01::Session::Flight rust = {}) {
        const auto options = sboption01::current();
        if (!options.kja_space_encounters_enabled() || !available(e) || e.branch != Branch::galaxyMap ||
            !equal(e.script, "k_sup_galaxymap") || !e.module || !*e.module || trip.campaign != host ||
            !key.checkpoint || !key.visit || trip.storyLocked || !trip.ordinaryApprovedRoute ||
            !e.ordinaryArrivalRetained || !e.travelRetryStartsAtOpening || key.visit != trip.visit ||
            !so01::host::validTicket(ticket) || !owner.durable.read)
            return false;
        Record previous;
        if (owner.durable.read(owner.durable.context, key, previous) != Status::absent) return false;
        // Bindings own the exact branch, snapshot and durable checkpoint. Do not infer a committed trip from UI
        // visibility or selected planet alone.
        trip.exactProducer = true;
        trip.options = options;
        core.configure({options.kja_space_encounters_enabled(), false});
        const auto plan = so01::host::plan(trip);
        if (!rustModeEnabled || !rustModeEnabled() || (plan.launch && !rust.bound())) return false;
        rust.required = true;
        const bool claimed = core.offerTravel(trip, install, key, owner, ticket, true, rust);
        if (logging)
            logging("SBCAMPAIGN01 travel visit=%llu eligible=%d chance=%d launch=%d boss=%d claimed=%d", key.visit,
                    int(plan.eligible), plan.chance, int(plan.launch), int(plan.hunter), int(claimed));
        return claimed;
    }

    bool onStory(const Evidence& e, Story story, const Key& key, StoryBinding owner, const std::string& ticket,
                 ULONGLONG now, FlightPeer rust = {}) {
        const auto options = sboption01::current();
        if (!options.kja_space_battles_enabled() || !available(e) || !matches(e, story) || !key.checkpoint ||
            !key.visit || !so01::host::validTicket(ticket) || !owner.park || !owner.durable.read ||
            !owner.durable.select || !owner.durable.reconcile)
            return false;
        Record previous;
        // A reused key (or an unreadable checkpoint store) cannot start a second flight.
        if (owner.durable.read(owner.durable.context, key, previous) != Status::absent) return false;
        if (!rustModeEnabled || !rustModeEnabled() || !rust.bound() ||
            !rust.prepare(rust.context, e, story, key, ticket, options))
            return false;
        if (!owner.park(owner.context, key)) {
            rust.stop(rust.context);
            return false;
        }
        active = key;
        binding = owner;
        flightPeer = rust;
        scenario = story;
        deadline = now + 15ull * 60 * 1000;
        if (logging)
            logging("SBCUTSCENE01 park host=%d visit=%llu story=%d seam=%d", int(host), key.visit, int(story),
                    int(e.cutscene.seam));
        if (parked(owner.durable, key) && flightPeer.launch(flightPeer.context)) {
            flying = true;
            if (logging) logging("SBCAMPAIGN01 launched visit=%llu story=%d", key.visit, int(story));
        } else {
            finishPeer(Result::failed);
        }
        return true;
    }

    void tick(ULONGLONG now) {
        if (!onThread()) return;
        core.poll(now, 0, peragusRetail::Child::running);
        if (!active.visit) return;
        if (flying) {
            if (now >= deadline) {
                finishPeer(Result::failed);
            } else {
                const auto receipt = flightPeer.poll(flightPeer.context);
                if (receipt.result != Result::pending) {
                    const bool valid =
                        receipt.key == active && receipt.story == scenario &&
                        (scenario != Story::dxun || receipt.result != Result::victory || receipt.credited == 6);
                    finishPeer(valid ? receipt.result : Result::failed);
                }
            }
        }
        settle();
    }

    bool permitSaveOrLoad() const { return !active.visit && core.permitSaveOrLoad(); }

private:
    bool onThread() const { return thread && GetCurrentThreadId() == thread; }

    bool available(const Evidence& e) const {
        return admitted && onThread() && e.campaign == host && verified(e) && permitSaveOrLoad();
    }

    void finishPeer(Result result) {
        flightPeer.stop(flightPeer.context);
        flying = false;
        selected = result == Result::victory ? Effect{Route::storySuccess, 0, 0, 0} : sbcCutscene01::retry();
        if (logging)
            logging("SBCAMPAIGN01 terminal visit=%llu story=%d result=%d route=%d", active.visit, int(scenario),
                    int(result), int(selected.route));
    }

    void settle() {
        if (flying || (flightPeer.returnComplete && !flightPeer.returnComplete(flightPeer.context)) ||
            travelenc01::finish(binding.durable, active, selected) != Commit::committed)
            return;
        if (logging) logging("SBCAMPAIGN01 reconcile visit=%llu story=%d committed=1", active.visit, int(scenario));
        active = {};
        binding = {};
        flightPeer = {};
    }

    Campaign host = Campaign::k2;
    DWORD thread = 0;
    Log logging = nullptr;
    bool admitted = false;
    bool flying = false;
    ULONGLONG deadline = 0;
    Story scenario = Story::starForgeLight;
    Key active{};
    StoryBinding binding{};
    FlightPeer flightPeer{};
    Effect selected{};
    sbint16::Campaign core;
};

inline Callbacks callbacks;

inline void configure(Campaign host, DWORD ownerThread, Callbacks::Log logger) {
    callbacks.configure(host, ownerThread, logger);
}
} // namespace sbcampaign01

//  SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "space_campaign158_v001.h"

namespace kja::dxun_origin161 {
namespace flight = kja::space_return;
namespace campaign = kja::space_campaign158;
namespace camp = sbcampaign01;
using sbseam01::Decision;
using sbseam02::ArchiveState;
using flight::fs::path;

struct Providers {
    std::string_view dialogue, slot1, slot2, heartbeat;

    constexpr bool matches() const {
        return dialogue == "6f8805a9bc3b7ec29d852a310f2dee82b281be2680e5055b2137b017875608ad" &&
               slot1 == "11cae1a49c78a20c02991c6dc863da2717d53b468220645cc5db35d6bbd58d56" &&
               slot2 == "4e53e8cf3e9205cf01f9b84aab2f6bacc98dce8d66f8edce196de3f793cd5c54" &&
               heartbeat == "356dde3970ba55b459be5b37c32398bd24b217908b98f1b16ecdccf233850e26";
    }
};

struct Action {
    dxuncut01::FightEdge edge;
    Providers providers;
    std::string_view module, script, slot2String;
    bool slot1Returned = false;
};

struct Continuation {
    const char* ingressScript = "a_to_421dxn";
    const char* clearModule = dxuncut01::clearModule;
    const char* clearHeartbeat = dxuncut01::clearHeartbeat;
    unsigned credits = dxuncut01::clearCredits;
};

// Supplied by the native dispatcher after reopening the named save lineage. Sequence numbers come from one ordered
// native event stream. The original heartbeat owns XP and the transition. This consumer only checks its effects.
struct Readback {
    ArchiveState archive = ArchiveState::unknown;
    bool exactLineage = false;
    bool repeatableFightRestored = false;
    unsigned ingresses{}, heartbeats{}, credits{}, xp{};
    unsigned ingressAt{}, heartbeatAt{}, return003EBOAt{}, scn03At{}, mov03At{}, receptionAt{}, partySelectionAt{},
        usable401DXNAt{};

    bool success() const {
        return archive == ArchiveState::postAction && exactLineage && ingresses == 1 && heartbeats == 1 &&
               credits == dxuncut01::clearCredits && xp == 600 && ingressAt && ingressAt < heartbeatAt &&
               heartbeatAt < return003EBOAt && return003EBOAt < scn03At && scn03At < mov03At && mov03At < receptionAt &&
               receptionAt < partySelectionAt && partySelectionAt < usable401DXNAt;
    }

    bool retry() const {
        return archive == ArchiveState::retryRestored && exactLineage && repeatableFightRestored && clean();
    }

    bool clean() const {
        return !ingresses && !heartbeats && !credits && !xp && !ingressAt && !heartbeatAt && !return003EBOAt &&
               !scn03At && !mov03At && !receptionAt && !partySelectionAt && !usable401DXNAt;
    }
};

// This port belongs to a native dialogue/save owner. Reserve must leave slot 2 runnable until ownership transfers. Its
// return point must be able to defer the original slot and dialogue tail together. A VM observer cannot implement this
// contract. Callbacks and their context outlive the bridge.
struct Owner {
    void* context{};
    bool (*reserve)(void*, const camp::Key&) = nullptr;
    void (*discard)(void*, const camp::Key&) = nullptr;
    sbseam02::Boundary (*checkpoint)(void*, const camp::Key&) = nullptr;
    Readback (*readback)(void*, const camp::Key&, std::string_view) = nullptr;
    void (*restoreSave)(void*, const camp::Key&, std::string_view) = nullptr;
    void (*resumeOriginal)(void*, const camp::Key&, std::string_view, Continuation) = nullptr;
    bool (*parkHost)(void*) = nullptr;
    HWND (*window)(void*) = nullptr;
    bool (*mappedControlsReleased)(void*) = nullptr;
    void (*restoreHost)(void*) = nullptr;

    bool complete() const {
        return reserve && discard && checkpoint && readback && restoreSave && resumeOriginal && parkHost && window &&
               mappedControlsReleased && restoreHost;
    }
};

inline bool eligible(const Action& action) {
    return action.module == "003ebo" && action.script == "a_to_421dxn" && action.slot1Returned &&
           action.slot2String.empty() && action.providers.matches() &&
           dxuncut01::admits(true, true, false, action.edge);
}

// The ordinary launcher/session owner supplies the already-verified nonce. This call hashes and locks product files and
// belongs on its preflight worker.
inline campaign::Prepared prepare(const path& hostRoot, const std::string& nonce) {
    return campaign::prepare(hostRoot, nonce, flight::scene(camp::Story::dxun, 1), false);
}

class Producer {
public:
    Producer(path root, std::wstring ini, Owner owner, sbcampaign01::Callbacks::Log log)
        : owner_(owner), ini_(std::move(ini)), thread_(GetCurrentThreadId()), save_(root, savePort()),
          crossing_(save_, std::move(root), {}, log), peer_(hostPort(), true) {}

    bool admit(const char* measuredImageSha, bool nativeComparisonPassed) {
        if (!onThread() || !owner_.complete() || !measuredImageSha ||
            std::strcmp(measuredImageSha, sblive02::exactSha) || !nativeComparisonPassed ||
            !camp::callbacks.registerProducer(camp::Campaign::k2, nativeComparisonPassed))
            return false;
        admitted_ = true;
        return true;
    }

    Decision committed(const Action& action, campaign::Prepared&& product, flight::Offer attempt) {
        if (!admitted_ || !onThread() || !eligible(action) || attempt.story != camp::Story::dxun ||
            attempt.destination != "421dxn" || !attempt.tripId.empty() || !attempt.key.checkpoint || !attempt.key.visit)
            return Decision::original;
        const auto key = attempt.key;
        if (active_.visit) return active_ == key ? Decision::reconcile : Decision::original;
        if (crossing_.existingOnly(key) == Decision::reconcile) return Decision::reconcile;
        if (!product.product || !camp::rustModeEnabled || !camp::rustModeEnabled() ||
            !sblive02::qualification.allows(sblive02::Beat::dxun, sboption01::current().kja_space_battles_enabled()) ||
            sbseam01::hold(ini_.c_str(), L"dxuncut01_hold") || sbseam01::hold(ini_.c_str(), L"sbseam01_hold_dxun") ||
            !owner_.reserve(owner_.context, key))
            return Decision::original;

        const auto boundary = owner_.checkpoint(owner_.context, key);
        if (!boundary.matches(key) || boundary.beat != sbseam01::Beat::dxun || !flight::hexPin(boundary.digest) ||
            !camp::callbacks.permitSaveOrLoad()) {
            owner_.discard(owner_.context, key);
            return Decision::original;
        }
        attempt.nativeProofSha = boundary.digest;
        active_ = key;
        const camp::Evidence evidence{camp::Campaign::k2,
                                      camp::Branch::dxun,
                                      "003ebo",
                                      "a_to_421dxn",
                                      true,
                                      true,
                                      true,
                                      {sbcCutscene01::Seam::turret, true, true, true, true}};
        const auto result =
            campaign::story(peer_, std::move(product), std::move(attempt), crossing_,
                            [&](const camp::Key& captured, flight::Peer* peer) {
                                return crossing_.dxun(evidence, action.edge, ini_.c_str(), captured, peer);
                            });
        if (result == Decision::original) {
            peer_.binding().stop(&peer_);
            active_ = {};
            owner_.discard(owner_.context, key);
        }
        return result;
    }

    void afterTick() {
        if (onThread() && active_.visit && camp::callbacks.permitSaveOrLoad()) {
            const auto key = active_;
            active_ = {};
            owner_.discard(owner_.context, key);
        }
    }

    camp::Commit recover(const camp::Key& key) {
        if (!onThread() || !admitted_ || active_.visit) return camp::Commit::deferred;
        return crossing_.recover(key);
    }

private:
    bool onThread() const { return GetCurrentThreadId() == thread_; }

    sbseam02::Engine savePort() {
        return {this,
                [](void* context, const camp::Key& key) {
                    auto& owner = static_cast<Producer*>(context)->owner_;
                    return owner.checkpoint(owner.context, key);
                },
                [](void* context, const camp::Key& key, std::string_view digest, camp::Effect effect) {
                    auto& owner = static_cast<Producer*>(context)->owner_;
                    const auto result = owner.readback(owner.context, key, digest);
                    if (!result.exactLineage || (result.archive == ArchiveState::preAction && !result.clean()))
                        return sbseam02::Completion{};
                    const bool retry = effect.route == camp::Route::reloadCheckpoint;
                    if ((result.archive == ArchiveState::postAction && (retry || !result.success())) ||
                        (result.archive == ArchiveState::retryRestored && (!retry || !result.retry())))
                        return sbseam02::Completion{};
                    const bool success = !retry && result.success();
                    return sbseam02::Completion{result.archive, true, success, success};
                },
                [](void* context, const camp::Key& key, std::string_view digest) {
                    auto& owner = static_cast<Producer*>(context)->owner_;
                    owner.restoreSave(owner.context, key, digest);
                },
                [](void* context, const camp::Key& key, std::string_view digest) {
                    auto& owner = static_cast<Producer*>(context)->owner_;
                    owner.resumeOriginal(owner.context, key, digest, {});
                }};
    }

    flight::HostPort hostPort() {
        return {this,
                [](void* context, const flight::Offer& offer, const camp::Evidence& evidence) {
                    auto& self = *static_cast<Producer*>(context);
                    if (!(self.active_ == offer.key) || !camp::matches(evidence, camp::Story::dxun)) return false;
                    const auto boundary = self.owner_.checkpoint(self.owner_.context, offer.key);
                    const auto window = self.owner_.window(self.owner_.context);
                    DWORD pid = 0;
                    return boundary.matches(offer.key) && boundary.beat == sbseam01::Beat::dxun &&
                           boundary.digest == offer.nativeProofSha && window &&
                           GetWindowThreadProcessId(window, &pid) == self.thread_ && pid == GetCurrentProcessId() &&
                           window == GetForegroundWindow();
                },
                [](void* context) {
                    auto& owner = static_cast<Producer*>(context)->owner_;
                    return owner.parkHost(owner.context);
                },
                [](void* context) {
                    auto& owner = static_cast<Producer*>(context)->owner_;
                    return owner.window(owner.context);
                },
                [](void* context) {
                    auto& owner = static_cast<Producer*>(context)->owner_;
                    return owner.mappedControlsReleased(owner.context);
                },
                [](void* context) {
                    auto& owner = static_cast<Producer*>(context)->owner_;
                    owner.restoreHost(owner.context);
                }};
    }

    Owner owner_;
    std::wstring ini_;
    DWORD thread_;
    sbseam02::NativeSaveOwner save_;
    sbseam01::StoryHandoff crossing_;
    flight::Peer peer_;
    camp::Key active_{};
    bool admitted_ = false;
};

// JR01 keeps the producer alive for the lifetime of the campaign dispatcher. The actual native dialogue owner invokes
// bind from the game thread after qualifying its save, action and lease implementations.
inline std::unique_ptr<Producer> installed;

inline bool bind(path root, std::wstring ini, Owner owner, sbcampaign01::Callbacks::Log log,
                 const char* measuredImageSha, bool nativeComparisonPassed) {
    if (installed || !sblive02::ownerThread || GetCurrentThreadId() != sblive02::ownerThread ||
        !flight::safePath(root) || !flight::noReparseParents(root))
        return false;
    auto candidate = std::make_unique<Producer>(std::move(root), std::move(ini), owner, log);
    if (!candidate->admit(measuredImageSha, nativeComparisonPassed)) return false;
    installed = std::move(candidate);
    return true;
}

inline Decision committed(const Action& action, campaign::Prepared&& product, flight::Offer attempt) {
    if (!installed) return Decision::original;
    return installed->committed(action, std::move(product), std::move(attempt));
}

inline camp::Commit recover(const camp::Key& key) {
    return installed ? installed->recover(key) : camp::Commit::deferred;
}

inline void afterTick() {
    if (installed) installed->afterTick();
}
} // namespace kja::dxun_origin161

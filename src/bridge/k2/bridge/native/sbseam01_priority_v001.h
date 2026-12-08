//  SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "sblive01_producers_v001.h"
#include "sbseam01_checkpoint_v001.h"

namespace sbseam01 {

inline bool hold(const wchar_t* ini, const wchar_t* name) {
    if (!ini || !*ini) return true;
    wchar_t value[4]{};
    return GetPrivateProfileStringW(L"kja", name, L"1", value, 4, ini) != 1 || value[0] != L'0';
}

// An exact launcher/host owner may keep this object for the lifetime of the dispatcher, including any async
// reconciliation. It owns the same journal that the inherited peer hands to sbcampaign01, so there is one durable key.
class StoryHandoff {
public:
    StoryHandoff(NativeCheckpoint& native, std::filesystem::path root, sblive01::StoryPeer::Mount mount,
                 sbcampaign01::Callbacks::Log log)
        : owner_(native), journal_(std::move(root), owner_.binding()), peer_(std::move(mount), journal_, log) {}
    StoryHandoff(const StoryHandoff&) = delete;
    StoryHandoff& operator=(const StoryHandoff&) = delete;

    Decision existingOnly(const Key& key) {
        return onThread() && hasVisit(key) ? Decision::reconcile : Decision::original;
    }

    Commit recover(const Key& key) {
        if (!sbcampaign01::callbacks.permitSaveOrLoad()) return Commit::deferred;
        return owner_.recover(journal_, key);
    }

#if defined(SBSEAM01_K1_HOST)
    Decision taris(const sblive01::Evidence& evidence, const tariscut01::TurretEdge& edge, const wchar_t* ini,
                   const Key& key, kja::space_return::Peer* rust = nullptr) {
        if (!onThread()) return Decision::original;
        if (hasVisit(key)) return Decision::reconcile;
        const bool option = sboption01::current().kja_space_battles_enabled();
        if (!option) return Decision::original;
        return owner_.offer(journal_, key, Beat::taris, option,
                            sblive02::qualification.allows(sblive02::Beat::taris, true),
                            hold(ini, L"sbseam01_hold_taris"),
                            [&] { return sblive01::onTarisTurretCommitted(evidence, edge, ini, key, peer_, rust); });
    }
#elif defined(SBSEAM01_K2_HOST)
    Decision dxun(const sblive01::Evidence& evidence, const dxuncut01::FightEdge& edge, const wchar_t* ini,
                  const Key& key, kja::space_return::Peer* rust = nullptr) {
        if (!onThread()) return Decision::original;
        if (hasVisit(key)) return Decision::reconcile;
        return owner_.offer(journal_, key, Beat::dxun, sboption01::current().kja_space_battles_enabled(),
                            sblive02::qualification.allows(sblive02::Beat::dxun, true),
                            hold(ini, L"dxuncut01_hold") || hold(ini, L"sbseam01_hold_dxun"),
                            [&] { return sblive01::onDxunFightCommitted(evidence, edge, ini, key, peer_, rust); });
    }

    Decision telos(const sblive01::Evidence& evidence, const tcut01::Briefing& edge, const wchar_t* ini, const Key& key,
                   kja::space_return::Peer* rust = nullptr) {
        if (!onThread()) return Decision::original;
        if (hasVisit(key)) return Decision::reconcile;
        return owner_.offer(journal_, key, Beat::telos, sboption01::current().kja_space_battles_enabled(),
                            sblive02::qualification.allows(sblive02::Beat::telos, true),
                            hold(ini, L"teloscut01_hold") || hold(ini, L"sbseam01_hold_telos"),
                            [&] { return sblive01::onTelosBriefingCommitted(evidence, edge, ini, key, peer_, rust); });
    }

    Decision peragus(const sblive01::Evidence& evidence, const prcut01::MovieEdge& edge, const wchar_t* ini,
                     const Key& key, kja::space_return::Peer* rust = nullptr) {
        if (!onThread()) return Decision::original;
        if (hasVisit(key)) return Decision::reconcile;
        const bool option = sboption01::current().kja_space_battles_enabled();
        if (!option) return Decision::original;
        return owner_.offer(journal_, key, Beat::peragus, option,
                            sblive02::qualification.allows(sblive02::Beat::peragus, true),
                            hold(ini, L"sbseam01_hold_peragus"),
                            [&] { return sblive01::onPeragusMovieCommitted(evidence, edge, ini, key, peer_, rust); });
    }
#else
#error SBSEAM01 needs the sealed campaign host selection
#endif

private:
    static bool onThread() { return sblive02::ownerThread && GetCurrentThreadId() == sblive02::ownerThread; }

    bool hasVisit(const Key& key) {
        Record existing;
        auto durable = journal_.boundary();
        return key.checkpoint && key.visit && durable.read(durable.context, key, existing) != Status::absent;
    }

    CheckpointOwner owner_;
    CheckpointJournal journal_;
    sblive01::StoryPeer peer_;
};

} // namespace sbseam01

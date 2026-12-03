// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "sblive01_checkpoint_v001.h"

namespace sbseam01 {

using sblive01::CheckpointJournal;
using travelenc01::Commit;
using travelenc01::Effect;
using travelenc01::Key;
using travelenc01::Phase;
using travelenc01::Record;
using travelenc01::Route;
using travelenc01::Status;

enum class Beat {
    taris, peragus, dxun, telos, starForgeLight, starForgeDark, travelK1, travelK2
};

enum class NativeState {
    before, inProgress, durable, conflict
};

enum class Decision {
    original, parked, reconcile
};

// Implemented by the native save and continuation owner, on the game thread.
// key.checkpoint identifies one immutable checkpoint attempt. key.visit
// remains stable over retries of the same logical campaign or travel visit.
class NativeCheckpoint {
public:
    virtual ~NativeCheckpoint() = default;

    // Prove the current launcher row, exact engine/provider and action edge.
    // A true result includes a proven way to hold the whole native caller.
    virtual bool matches(const Key& key, Beat beat) const = 0;

    // Save the native pre-action state and a pointer-free continuation envelope.
    // Return only after both reopen with matching bytes. Failure leaves the
    // original live edge runnable. Do not invoke or unwind the original here.
    virtual bool capture(const Key& key, Beat beat, std::string& digest) = 0;

    // Resolve the exact attempt in this loaded save lineage and launcher row.
    // This must survive process restart, and reject foreign saves and epochs.
    virtual bool owns(const Key& key) const = 0;

    // Report before only when no native side effect was applied, or a complete
    // rollback has been proven. A missing external receipt is not such proof.
    virtual NativeState inspect(const Key& key, std::string_view digest, Effect effect) = 0;

    // Accept one idempotent, fenced request for the exact key/digest/effect.
    // Retry restores that attempt's original save and stored roll. Success
    // resumes the native action in its original caller and records completion
    // with its durable state. A queued request must read back as inProgress.
    virtual void request(const Key& key, std::string_view digest, Effect effect) = 0;
};

class CheckpointOwner {
public:
    explicit CheckpointOwner(NativeCheckpoint& native)
        : native_(native), thread_(GetCurrentThreadId()) {}
    CheckpointOwner(const CheckpointOwner&) = delete;
    CheckpointOwner& operator=(const CheckpointOwner&) = delete;

    CheckpointJournal::Owner binding()
    {
        return {this,
            [](void* context, const Key& key, std::string& digest) {
                return static_cast<CheckpointOwner*>(context)->capture(key, digest);
            },
            [](void* context, const Key& key, std::string_view digest, Effect effect) {
                return static_cast<CheckpointOwner*>(context)->reconcile(key, digest, effect);
            }};
    }

    template<class Offer>
    Decision offer(CheckpointJournal& journal, const Key& key, Beat beat,
                   bool option, bool qualified, bool held, Offer&& submit)
    {
        if (!option || !qualified || held || !onThread() || !valid(key))
            return Decision::original;
        if (offering_ || reconciling_) return Decision::reconcile;
        if (!native_.matches(key, beat)) return Decision::original;

        Record record;
        if (read(journal, key, record) != Status::absent)
            return Decision::reconcile;

        {
            const ScopedFlag inOffer(offering_);
            offeredKey_ = key;
            offeredBeat_ = beat;
            const bool accepted = submit();
            const auto status = read(journal, key, record);
            if (accepted && status == Status::available && record.phase == Phase::parked)
                return Decision::parked;
            if (accepted || status != Status::absent) return Decision::reconcile;
        }
        return Decision::original;
    }

    // Call only when the exact launcher row and save have reopened and the
    // former peer is stopped. An already selected journal outcome wins over
    // the recovery default, which restores the checkpoint for retry.
    Commit recover(CheckpointJournal& journal, const Key& key)
    {
        if (!onThread() || offering_ || reconciling_ || !valid(key) || !native_.owns(key))
            return Commit::deferred;
        return journal.recover(key);
    }

private:
    class ScopedFlag {
    public:
        explicit ScopedFlag(bool& flag) : flag_(flag) { flag_ = true; }
        ~ScopedFlag() { flag_ = false; }
        ScopedFlag(const ScopedFlag&) = delete;
        ScopedFlag& operator=(const ScopedFlag&) = delete;
    private:
        bool& flag_;
    };

    static bool valid(const Key& key) { return key.checkpoint && key.visit; }
    bool onThread() const { return GetCurrentThreadId() == thread_; }

    static Status read(CheckpointJournal& journal, const Key& key, Record& record)
    {
        auto boundary = journal.boundary();
        return boundary.read(boundary.context, key, record);
    }

    bool capture(const Key& key, std::string& digest)
    {
        return onThread() && offering_ && key == offeredKey_ &&
            native_.capture(key, offeredBeat_, digest) && sblive01::lowerHex(digest, 64) &&
            native_.owns(key);
    }

    bool reconcile(const Key& key, std::string_view digest, Effect effect)
    {
        if (!onThread() || reconciling_ || !valid(key) || !native_.owns(key) ||
            !sblive01::lowerHex(digest, 64))
            return false;
        const ScopedFlag inReconcile(reconciling_);
        const auto state = native_.inspect(key, digest, effect);
        if (state == NativeState::durable) return true;
        if (state != NativeState::before) return false;
        native_.request(key, digest, effect);
        return native_.inspect(key, digest, effect) == NativeState::durable;
    }

    NativeCheckpoint& native_;
    const DWORD thread_;
    bool offering_ = false;
    bool reconciling_ = false;
    Key offeredKey_{};
    Beat offeredBeat_ = Beat::taris;
};

} // namespace sbseam01

//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <cstdint>
#include "space_options_SBOPTION01_v001.h"

namespace peragusRetail {
using Tick = std::uint64_t;
enum class Child { running, jumped, continued, failed };
enum class Stage { idle, starting, held, releasing, completed };

struct Admission {
    std::uint64_t visit = 0;
    sboption01::Options options{};
    bool exactExecutableAndBytes = false;
    bool exactEffectiveProducerAndCallsite = false;
    bool boardingResolved = false;
    bool takeoffFinished = false;
    bool originalFollowOnPending = false;
    bool sealedPeerAndPackage = false;
    bool checkpointRetained = false;

    bool ready() const {
        return visit && options.kja_space_battles_enabled() && exactExecutableAndBytes &&
            exactEffectiveProducerAndCallsite && boardingResolved &&
            takeoffFinished && originalFollowOnPending &&
            sealedPeerAndPackage && checkpointRetained;
    }
};

struct Owner {
    void* context = nullptr;
    // Atomic owner operation. On refusal the original action is still owned
    // by the caller, and the game has the same pause/focus/input/audio state.
    bool (*takeAndStart)(void*, std::uint64_t) = nullptr;
    // Stop the owned scene, restore focus/input/audio and release the
    // KOTOR simulation fence. Invoke on the original game thread.
    void (*restore)(void*, std::uint64_t) = nullptr;
    // Run the exact retained native continuation once. Its actual movie
    // arguments, branch globals and waypoint never cross into OpenJK.
    void (*dispatchOriginal)(void*, std::uint64_t) = nullptr;

    bool valid() const { return takeAndStart && restore && dispatchOriginal; }
};

class Gate {
public:
    // Game thread only. A false return preserves the caller's retail dispatch.
    bool offer(const Admission& admission, Owner owner, Tick now) {
        if (stage_ != Stage::idle || !owner.valid() || !admission.ready()) return false;
        stage_ = Stage::starting;
        if (!owner.takeAndStart(owner.context, admission.visit)) {
            stage_ = Stage::idle;
            return false;
        }
        owner_ = owner;
        visit_ = admission.visit;
        started_ = now;
        stage_ = Stage::held;
        return true;
    }

    // receiptVisit is authenticated by the exact enrolled owner. A stale
    // receipt cannot finish a different visit. EOF/crash is reported with the
    // currently owned visit and Child::failed.
    void poll(Tick now, std::uint64_t receiptVisit, Child result) {
        if (stage_ != Stage::held) return;
        if ((now >= started_ && now-started_ >= 900000) ||
            (receiptVisit == visit_ && result != Child::running))
            release();
    }

    void cancel() { if (stage_ == Stage::held) release(); }
    bool permitSaveOrLoad() const { return stage_ == Stage::idle || stage_ == Stage::completed; }
    Stage stage() const { return stage_; }

    // Only after the owning campaign session has witnessed the original
    // dispatch leave this seam (or has restored the preceding checkpoint).
    void resetAfterNativeResolution() {
        if (stage_ != Stage::completed) return;
        owner_ = {};
        visit_ = started_ = 0;
        stage_ = Stage::idle;
    }

    Gate() = default;
    Gate(const Gate&) = delete;
    Gate& operator=(const Gate&) = delete;

private:
    void release() {
        stage_ = Stage::releasing;
        owner_.restore(owner_.context,visit_);
        owner_.dispatchOriginal(owner_.context,visit_);
        stage_ = Stage::completed;
    }
    Owner owner_{};
    Stage stage_ = Stage::idle;
    std::uint64_t visit_ = 0;
    Tick started_ = 0;
};
}

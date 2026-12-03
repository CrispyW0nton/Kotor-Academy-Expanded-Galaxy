// SPDX-License-Identifier: GPL-2.0-only
#pragma once

namespace travelenc01 {
// The checkpoint identifies the exact save lineage. The visit identifies a committed map selection.
struct Key {
    unsigned long long checkpoint = 0;
    unsigned long long visit = 0;
    bool operator==(const Key& other) const {
        return checkpoint == other.checkpoint && visit == other.visit;
    }
};

enum class Route { original, k1RandomReturn, k1RandomLoss, k1Quiet, reloadCheckpoint, storySuccess };
enum class Phase { parked, selected, committed };
enum class Status { absent, unavailable, available };
enum class Commit { deferred, committed };

struct Effect {
    Route route = Route::original;
    int xp = 0;
    int cooldown = 0;
    int misses = 0;
};

struct Record {
    Key key{};
    Phase phase = Phase::parked;
    Effect effect{};
};

struct Boundary {
    void* context = nullptr;
    Status (*read)(void*, const Key&, Record&) = nullptr;
    // Durable compare-and-swap from parked to selected for the exact checkpoint/visit.
    bool (*select)(void*, const Key&, Effect) = nullptr;
    // Reconcile selected effects with the game's save and pending action before applying.
    // Mark committed only when the exact result is durable. Restore the complete checkpoint
    // before retrying an ambiguous mutation. A deferred return must block another trip.
    Commit (*reconcile)(void*, const Record&) = nullptr;
};

inline Commit finish(Boundary binding, const Key& key, Effect result)
{
    if (!key.checkpoint || !key.visit || !binding.read || !binding.select || !binding.reconcile)
        return Commit::deferred;
    Record record;
    if (binding.read(binding.context, key, record) != Status::available || !(record.key == key))
        return Commit::deferred;
    if (record.phase == Phase::parked) {
        // Another completion can win this CAS. Consume only the durable selected record.
        binding.select(binding.context, key, result);
        if (binding.read(binding.context, key, record) != Status::available || !(record.key == key))
            return Commit::deferred;
    }
    if (record.phase == Phase::committed) return Commit::committed;
    if (record.phase != Phase::selected) return Commit::deferred;
    return binding.reconcile(binding.context, record);
}
}

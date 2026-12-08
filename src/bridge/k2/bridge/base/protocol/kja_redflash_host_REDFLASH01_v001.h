// Include once in the host's combat owner. Inject verified host calls.
#pragma once
#include "kja_redflash_REDFLASH01_v001.h"

namespace kja_redflash {
struct Facts {
    Actor actor{};
    Protection guard{};
    unsigned current_hp = 0, max_hp = 0;
    bool hostile = false;
};
struct HostOps {
    void* context = nullptr;
    // Check active JKA, area, peer, epoch/owner/clip/serial, reservations, pause, and cancellation. This operation and
    // the writes run on the host game thread.
    bool (*current)(void*, const Key&) = nullptr;
    bool (*facts)(void*, const Key&, Actor, Facts&) = nullptr;
    // This host-specific operation must bypass red mitigation and apply the effect through the host's guarded damage
    // owner, preserving attribution. Return actual HP lost or zero. No raw HP writes are permitted.
    unsigned (*apply)(void*, const Key&, Actor, unsigned) = nullptr;
    bool (*knock)(void*, const Key&, Actor, Tick) = nullptr;
};

class Host {
public:
    // Call on the host active simulation thread. A consumed request cannot be retried, including after a partial effect
    // or a callback refusal.
    Receipt commit(const Request& request, Tick now, const HostOps& ops) {
        Receipt out{};
        if (!request.count || request.count > Victims) return out;
        out.count = request.count;
        for (unsigned i = 0; i < out.count; ++i) out.victims[i].actor = request.victims[i].target;
        if (!request.key.valid() || !epoch_ || request.key.epoch != epoch_ || request.key.serial <= last_serial_ ||
            now > request.expires || request.expires - now > HostReceiptMs || !ops.current || !ops.facts ||
            !ops.apply || !ops.knock || !ops.current(ops.context, request.key))
            return out;
        last_serial_ = request.key.serial;
        for (unsigned i = 0; i < out.count; ++i) {
            const Punish& proposed = request.victims[i];
            if (!proposed.target.valid() || proposed.target.id == request.key.attacker.id ||
                cooling(proposed.target, now) || !ops.current(ops.context, request.key))
                continue;
            bool repeated = false;
            for (unsigned j = 0; j < i; ++j)
                if (request.victims[j].target.id == proposed.target.id) repeated = true;
            if (repeated) continue;

            Facts before{};
            if (!ops.facts(ops.context, request.key, proposed.target, before) || !(before.actor == proposed.target) ||
                !before.hostile || before.guard.blocks_hit() || !before.current_hp || !before.max_hp)
                continue;
            // The binding authenticates that the exact validated request is current. Independently bound the share and
            // duration before apply.
            if (!proposed.percent || proposed.percent > 34 || (proposed.knock_ms != 2000 && proposed.knock_ms != 2500))
                continue;
            Punish safe = proposed;
            safe.keep_alive = safe.keep_alive || before.guard.lesson || before.guard.hp_floor ||
                              proposed.target.id != request.key.target.id;
            const unsigned amount = damage(before.max_hp, before.current_hp, safe);
            if (!amount) continue;
            const unsigned lost = ops.apply(ops.context, request.key, proposed.target, amount);
            if (!lost) continue;
            auto& result = out.victims[i];
            result.hp_lost = lost;
            result.applied = lost >= before.current_hp ? Applied::Killed : Applied::Damaged;
            if (result.applied == Applied::Killed || !ops.current(ops.context, request.key)) continue;

            Facts after{};
            if (!ops.facts(ops.context, request.key, proposed.target, after) || !(after.actor == proposed.target) ||
                !after.hostile || !after.current_hp || after.guard.blocks_hit())
                continue;
            if (!ops.knock(ops.context, request.key, proposed.target, proposed.knock_ms)) continue;
            result.down_observed = true;
            reserve(proposed.target, now);
        }
        return out;
    }

    // The host lifecycle owner supplies the fresh epoch after invalidating all outstanding control-plane requests.
    // Repeated notifications for one epoch preserve both the consumption sequence and the cooldown table.
    void enter(std::uint32_t epoch) {
        if (epoch_ == epoch) return;
        *this = Host{};
        epoch_ = epoch;
    }

private:
    struct Cooldown {
        Actor target{};
        Tick until = 0;
    };
    bool cooling(Actor actor, Tick now) const {
        for (const Cooldown& entry : victims_)
            if (entry.target == actor && now < entry.until) return true;
        return false;
    }
    void reserve(Actor actor, Tick now) {
        Cooldown* slot = &victims_[0];
        for (auto& entry : victims_) {
            if (entry.target == actor) {
                slot = &entry;
                break;
            }
            if (entry.until < slot->until) slot = &entry;
        }
        *slot = {actor, now + KnockCooldownMs};
    }
    std::uint32_t epoch_ = 0;
    std::uint64_t last_serial_ = 0;
    Cooldown victims_[16]{};
};
} // namespace kja_redflash

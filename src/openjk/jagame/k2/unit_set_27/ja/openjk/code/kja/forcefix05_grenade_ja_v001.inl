// Included once after the NPCMODES slot helpers. The original paid token stays
// alive in NPCMODES; the returned phase is its only accepted terminal route.
#include "forcefix05_contract_v001.h"
#include "kja_forcecatch_sp_v001.h"

namespace kja_nmja {
kja_forcefix03::CatchCooldown catch_cooldown{};

bool catch_current(const kja_forcefix03::ProjectileKey& key, const gentity_t* missile) {
    const int i = projectile(missile);
    if (i < 0 || !live || input.frozen || !KJA_CombatActive() ||
        !kja_forcefix05::catcher_present(input.pad) || key.encounter != input.host_epoch ||
        KJA_CombatHostEpoch() != input.host_epoch) return false;
    const auto& s = slots[i];
    const auto& paid = input.actors[i];
    return input.area == s.catch_area && input.player == key.catcher &&
        s.token == key.launch && s.id == key.thrower && s.epoch == paid.epoch &&
        paid.id == key.thrower && paid.token == key.launch && paid.commit == key.launch &&
        paid.target == key.catcher && s.phase == G_THROWN;
}

bool catch_claim(const kja_forcefix03::ProjectileKey& key, const gentity_t* missile) {
    if (!catch_current(key, missile)) return false;
    auto& s = slots[projectile(missile)];
    if (s.catch_claimed) return false;
    s.catch_claimed = true;
    return true;
}

void catch_terminal(const kja_forcefix03::ProjectileKey& key, kja_forcefix03::ReturnImpact result,
                    kja_forcefix03::Point point_at) {
    for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) {
        auto& s = slots[i];
        if (!s.catch_claimed || s.token != key.launch || s.id != key.thrower) continue;
        auto& reply = output.actors[i];
        const bool hit = result && result.damage_owner == key.catcher && result.victim == key.thrower;
        s.projectile = -1;
        s.catch_claimed = false;
        s.phase = reply.phase = hit ? kja_forcefix05::grenade_returned : kja_forcefix05::grenade_catch_cancelled;
        const vec3_t where = {point_at.x, point_at.y, point_at.z};
        reply.point = point(where);
        reply.cue = C_NONE;
        publish_modes();
        return;
    }
}
}

kja_forcefix03::CatchCooldown& KJA_ForceCatchSharedCooldown() {
    return kja_nmja::catch_cooldown;
}

void KJA_ForceCatchPaidGrenade(gentity_t* missile) {
    using namespace kja_nmja;
    using namespace kja_forcefix03;
    const int i = projectile(missile);
    if (i < 0 || !missile->owner || missile->s.weapon != WP_THERMAL ||
        missile->s.pos.trType != TR_GRAVITY || missile->nextthink <= level.time) return;
    auto& s = slots[i];
    if (s.catch_rolled || s.catch_claimed) return;
    uint32_t thrower_id = 0, thrower_generation = 0;
    if (!KJA_CompIdentity(missile->owner, thrower_id, thrower_generation)) return;

    const ProjectileKey key{s.token, input.host_epoch, thrower_id, thrower_generation,
                            input.player, input.host_epoch, Ordnance::grenade};
    if (!key.valid() || !catch_current(key, missile)) return;

    const int fuse = missile->nextthink - level.time;
    int d20 = 0;
    CatchReceiver receiver(key);
    const SpSettlement settlement{catch_current, catch_claim, catch_terminal};
    CatchOffer facts{true, true, true, true, d20, kja_forcefix05::wisdom(input.pad),
                     kja_forcefix05::jedi_levels(input.pad), fuse};
    // The receiver draws only after the physical and lease checks succeed.
    KJA_ForceCatchOffer(missile, &g_entities[0], missile->owner, key, facts,
                        receiver, catch_cooldown, settlement, &d20);
    if (receiver.rolled()) {
        s.catch_rolled = true;
        gi.Printf("FORCEFIX05 catch roll token=%u catcher=%08x thrower=%08x d20=%d claimed=%d\n",
                  key.launch, key.catcher, key.thrower, d20, int(s.catch_claimed));
    }
}

// Included at global scope by NPCMODES01. Only the JA game thread writes seats.
#include "kja_enemykit01_policy_v001.h"

int KJA_BrainCommittedOn(int);
int KJA_EnemyKitFireAndMelee(int, int);

namespace kja_nmja {
struct EnemyKitSeat {
    unsigned id = 0, epoch = 0, target = 0, generation = 0;
    unsigned host_epoch = 0, area = 0;
    unsigned token = 0, kind = 0;
    int entity = -1, touched = 0;
};
EnemyKitSeat enemyKitSeats[KJA_NPC_SLOTS]{};

bool enemyKitEnabled() {
    return gi.cvar("kja_enemykit01", "0", CVAR_ARCHIVE)->integer != 0;
}

bool seatCurrent(int i) {
    const auto& seat = enemyKitSeats[i];
    const auto& host = input.actors[i];
    if (!live || input.frozen || !seat.token || seat.id != host.id || seat.epoch != host.epoch ||
        seat.host_epoch != input.host_epoch || seat.area != input.area || seat.entity < 0 || seat.entity >= ENTITYNUM_WORLD || level.time < seat.touched ||
        level.time - seat.touched > kja_enemykit01::trace_fresh_ms) return false;
    unsigned id = 0, generation = 0;
    auto& target = g_entities[seat.entity];
    return target.inuse && target.health > 0 && KJA_CompIdentity(&target, id, generation) &&
        id == seat.target && generation == seat.generation;
}

bool takeEnemyKitSeat(gentity_t* actor, int i, unsigned token, unsigned kind, int skill) {
    if (!enemyKitEnabled()) return true;
    auto* target = actor->enemy;
    unsigned id = 0, generation = 0;
    if (!target || !target->inuse || !KJA_CompOpponents(actor, target) ||
        !KJA_CompIdentity(target, id, generation)) return false;
    auto& seat = enemyKitSeats[i];
    if (seatCurrent(i)) {
        if (seat.token != token || seat.kind != kind || seat.target != id ||
            seat.generation != generation) return false;
        seat.touched = level.time;
        return true;
    }
    seat = {};
    if (KJA_EnemyKitFireAndMelee(target->s.number, i) >= kja_enemykit01::target_limit(skill)) return false;
    const auto& host = input.actors[i];
    seat = {host.id, host.epoch, id, generation, input.host_epoch, input.area, token, kind, target->s.number, level.time};
    gi.Printf("ENEMYKIT01 decision=seat id=%08x target=%08x token=%u kind=%u cap=%d\n",
        host.id,id,token,kind,kja_enemykit01::target_limit(skill));
    return true;
}

void dropEnemyKitSeat(int i, unsigned token, unsigned kind) {
    if (enemyKitSeats[i].token == token && enemyKitSeats[i].kind == kind) enemyKitSeats[i] = {};
}

int enemyKitDifficulty() { return g_spskill ? g_spskill->integer : 1; }

unsigned enemyKitGrenadeIntent(gentity_t* actor) {
    auto* target = actor->enemy;
    if (!target || !target->client || !target->inuse || target->health <= 0) return 0;
    vec3_t start, finish;
    CalcEntitySpot(actor, SPOT_HEAD, start);
    CalcEntitySpot(target, SPOT_HEAD, finish);
    trace_t trace{};
    gi.trace(&trace,start,nullptr,nullptr,finish,actor->s.number,MASK_SOLID,G2_NOCOLLIDE,0);
    unsigned intent = (!trace.startsolid && !trace.allsolid && trace.fraction < 1.f &&
        trace.entityNum != target->s.number) ? kja_enemykit01::flush_cover : 0;
    if (target->client->buttons & BUTTON_BLOCKING) intent |= kja_enemykit01::break_guard;
    const float radius = input.cfg.blast_cm * .01f * metres;
    for (int n=0; n<ENTITYNUM_WORLD; ++n) {
        auto* other = &g_entities[n];
        if (other == target || other == actor || !other->inuse || !other->client ||
            other->health <= 0 || !KJA_CompOpponents(actor,other)) continue;
        if (DistanceSquared(other->currentOrigin,target->currentOrigin) <= radius*radius) {
            intent |= kja_enemykit01::hit_group;
            break;
        }
    }
    return intent;
}
}

int KJA_EnemyKitSeats(int target, int self) {
    using namespace kja_nmja;
    if (!enemyKitEnabled()) return 0;
    int count = 0;
    for (int i = 0; i < int(KJA_NPC_SLOTS); ++i)
        if (i != self && seatCurrent(i) && (target < 0 || enemyKitSeats[i].entity == target)) ++count;
    return count;
}

bool KJA_EnemyKitEnabled() { return kja_nmja::enemyKitEnabled(); }

bool KJA_EnemyKitTryForce(gentity_t* actor, int i) {
    using namespace kja_nmja;
    if (!enemyKitEnabled()) return true;
    return index(actor)==i && takeEnemyKitSeat(actor,i,1u,kja_enemykit01::force,enemyKitDifficulty());
}

void KJA_EnemyKitEndForce(int i) {
    if (i >= 0 && i < int(KJA_NPC_SLOTS)) kja_nmja::dropEnemyKitSeat(i,1u,kja_enemykit01::force);
}

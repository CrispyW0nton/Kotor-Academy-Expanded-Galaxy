// Included from the RANGEDAI01 owned-NPC adapter.
#include "kja_ranged_policy_RANGEDAI02_v001.h"
#include "kja_enemykit01_policy_v001.h"
bool KJA_EnemyKitEnabled();
namespace kja_ranged01_ja { void ranged53Log(const Slot&, Actor&, ranged53::Note, const char*, int); }
#include "protocol/kja_ranged_wire_RANGEDAI02_v001.h"
#include "../../../../protocol/kja_npcmodes_NPCMODES01_v001.h"
#include "../../../../protocol/regular_droid_close.h"

bool KJA_RangedAI02NativeReady(gentity_t*, unsigned, unsigned);
bool KJA_RangedAI02KitBusy(gentity_t*);
bool KJA_CombatRangedBash(gentity_t*, unsigned, gentity_t*, const vec3_t);
bool KJA_CombatDroidClose53(gentity_t*, unsigned, gentity_t*, const vec3_t);
bool KJA_MdcGuard(gentity_t*);
void KJA_CombatBlock(gentity_t*, gentity_t*, const vec3_t, int);
extern void WP_SaberBlockSound(gentity_t*, gentity_t*, int, int);
extern qboolean PM_HasAnimation(gentity_t*, int);

namespace kja_ranged01_ja {
Actor machineKit[KJA_NPC_SLOTS];


bool closeOn() {
    return enabled && enabled->integer;
}

bool recentSeat(int i) {
    const auto& s = slots[i];
    const auto& a = actors[i];
    if (!live(s) || s.state != KJA_NPC_JA_ACTIVE || s.held || s.frozen || s.grant.hp <= 0 ||
        s.id != a.id || s.generation != a.gen || s.epoch != a.epoch ||
        a.targetNum < 0 || a.targetNum >= ENTITYNUM_WORLD ||
        !kja_ranged02::fresh(level.time, a.lastThink)) return false;
    auto* t = &g_entities[a.targetNum];
    uint32_t id = 0, generation = 0;
    return targetable(s.ent, t) && KJA_CompIdentity(t, id, generation) &&
        id == a.targetId && generation == a.targetGen;
}

bool bashable(gentity_t* e) {
    return (e->client->ps.weapon != WP_NONE && e->client->ps.weapon != WP_SABER) &&
        PM_HasAnimation(e, BOTH_MELEE1);
}

void dropTell(gentity_t* e, int anim) {
    auto& ps = e->client->ps;
    if (ps.torsoAnim == anim) ps.torsoAnimTimer = 0;
}

bool damageOrStagger(gentity_t* e, bool damaged) {
    return damaged || e->client->ps.groundEntityNum == ENTITYNUM_NONE ||
        PM_PainAnim(e->client->ps.torsoAnim);
}

bool bashPoint(gentity_t* e, gentity_t* target, float reach, vec3_t point) {
    if (Distance(e->currentOrigin, target->currentOrigin) > reach) return false;
    vec3_t from, to;
    VectorCopy(e->currentOrigin, from);
    VectorCopy(target->currentOrigin, to);
    from[2] += e->client->ps.viewheight * .55f;
    to[2] += target->client->ps.viewheight * .55f;
    trace_t tr{};
    gi.trace(&tr, from, nullptr, nullptr, to, e->s.number,
        MASK_SOLID | CONTENTS_BODY | CONTENTS_SHOTCLIP, G2_NOCOLLIDE, 0);
    if (tr.startsolid || tr.allsolid || tr.entityNum != target->s.number) return false;
    VectorCopy(tr.endpos, point);
    return true;
}

bool guardBash(gentity_t* e, gentity_t* target, const vec3_t point) {
    auto& ps = target->client->ps;
    if (ps.weapon != WP_SABER || ps.saberInFlight || !ps.SaberActive() || KJA_SaberNonBlocking(target) ||
        KJA_StunBlock13O(target) || !KJA_MdcGuard(target)) return false;
    vec3_t delta, angles;
    VectorSubtract(e->currentOrigin, target->currentOrigin, delta);
    vectoangles(delta, angles);
    if (fabsf(kja_aid02::wrap180(angles[YAW] - ps.viewangles[YAW])) > 65.f) return false;
    KJA_CombatBlock(target, e, point, 0);
    WP_SaberBlockSound(target, e, 0, 0);
    return true;
}
// HK50AI02 reuses RANGEDAI02's pose acknowledgement, target trace and host bash event.
struct HkBashState {
    unsigned id=0, gen=0, epoch=0, serial=0, targetId=0, targetGen=0;
    int target=-1, last=0;
    kja_ranged02::Close strike;
};
HkBashState hkBashes[KJA_NPC_SLOTS];

bool hkBashCurrent(int i) {
    const Slot& s=slots[i];
    const auto& b=hkBashes[i];
    return live(s)&&s.state==KJA_NPC_JA_ACTIVE&&!s.frozen&&!s.held&&s.grant.hp>0&&
        s.id==b.id&&s.generation==b.gen&&s.epoch==b.epoch&&s.ent->enemy&&
        s.ent->enemy->s.number==b.target&&kja_ranged02::fresh(level.time,b.last);
}

bool hkBash(gentity_t* e,float dist,bool mayStart,bool facing,bool interrupted,int cap) {
    if(!closeOn()||!usable)return false;
    const int i=slotIndex(e);
    if(i<0)return false;
    const Slot& s=slots[i];
    auto& b=hkBashes[i];
    if(b.id!=s.id||b.gen!=s.generation||b.epoch!=s.epoch){
        b={};b.id=s.id;b.gen=s.generation;b.epoch=s.epoch;
    }
    const int now=level.time;
    const int recovery=value("kja_rangedai02_recover_ms","650",450,1600)+
        (difficulty()<=0?200:difficulty()>=2?-100:0);
    auto* target=e->enemy;
    uint32_t id=0,gen=0;
    const bool valid=live(s)&&s.state==KJA_NPC_JA_ACTIVE&&!s.held&&!s.frozen&&s.grant.hp>0&&
        targetable(e,target)&&KJA_CompIdentity(target,id,gen);
    const bool continued=valid&&target->s.number==b.target&&id==b.targetId&&gen==b.targetGen&&
        kja_ranged02::fresh(now,b.last);
    b.last=now;
    const float reach=.01f*value("kja_rangedai02_reach_cm","135",100,175);
    const float upm=kja_eai04_game::unitsPerMetre();
    if(b.strike.strikeEnds){
        if(!continued||interrupted||damageOrStagger(e,false)||
           e->client->ps.torsoAnim!=BOTH_MELEE1||now>=b.strike.strikeEnds){
            dropTell(e,BOTH_MELEE1);b.strike.finish(now,recovery);
            gi.Printf("HK50AI02 bash_end id=%08x seq=%u interrupted=%d\n",s.id,b.serial,int(!continued||interrupted));
            return false;
        }
        if(b.strike.contact(now)){
            vec3_t point;
            if(facing&&KJA_RangedAI02NativeReady(e,kja_ranged02::BashTell,b.serial)&&
               bashPoint(e,target,reach*upm,point)){
                const bool blocked=guardBash(e,target,point);
                const bool sent=!blocked&&KJA_CombatRangedBash(e,b.serial,target,point);
                gi.Printf("HK50AI02 bash_contact id=%08x seq=%u sent=%d block=%d\n",
                    s.id,b.serial,int(sent),int(blocked));
            }else gi.Printf("HK50AI02 bash_whiff id=%08x seq=%u\n",s.id,b.serial);
        }
        return true;
    }
    if(!valid||!mayStart||!facing||interrupted||dist>reach||!bashable(e)||
       damageOrStagger(e,false)||now<b.strike.nextStrike||KJA_RangedAI02KitBusy(e))return false;
    if(!kja_ranged02::admits(kja_aid02_game::fireHolders(target->s.number,i)+
        KJA_BrainCommittedOn(target->s.number),cap,KJA_RangedAI02GlobalUsed(i),KJA_RangedAI02GlobalLimit()))return false;
    vec3_t point;
    if(!bashPoint(e,target,reach*upm,point))return false;
    const int contact=value("kja_rangedai02_contact_ms","250",180,500);
    NPC_SetAnim(e,SETANIM_TORSO,BOTH_MELEE1,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD|SETANIM_FLAG_RESTART);
    if(e->client->ps.torsoAnim!=BOTH_MELEE1||!b.strike.begin(now,contact,e->client->ps.torsoAnimTimer)){
        dropTell(e,BOTH_MELEE1);b.strike.finish(now,recovery);return false;
    }
    if(!++b.serial)++b.serial;
    b.target=target->s.number;b.targetId=id;b.targetGen=gen;
    gi.Printf("HK50AI02 bash_begin id=%08x gen=%u ep=%u target=%08x seq=%u contact_ms=%d\n",
        s.id,s.generation,s.epoch,id,b.serial,contact);
    return true;
}

#include "regular_droid_close_peer.inl"

} // namespace kja_ranged01_ja

bool KJA_RegularDroidClose(gentity_t* e, float distance, bool facing, bool interrupted, bool& retreat, bool& settle) {
    return kja_ranged01_ja::regularDroidCommand(e,distance,facing,interrupted,retreat,settle);
}
bool KJA_DroidTac53Close(gentity_t* e,float distance,bool facing,bool interrupted,bool mayStart,
                         float preferred,bool& retreat,float& reach) {
    bool settle=false;
    return kja_ranged01_ja::regularDroidCommand(e,distance,facing,interrupted,retreat,settle,
                                                mayStart,preferred,&reach);
}

#include "hk50ai02_bash_adapter_v002.h"
static const bool hk50BashRegistered=(KJA_Hk50BashAdapter=kja_ranged01_ja::hkBash,true);

int KJA_RangedAI02FireSeats(int target, int self) {
    using namespace kja_ranged01_ja;
    if (!closeOn()) return 0;
    int count = 0;
    for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) {
        if (i == self) continue;
        if (hkBashCurrent(i)&&hkBashes[i].strike.strikeEnds>level.time&&
            (target<0||hkBashes[i].target==target)) { ++count; continue; }
        if (regularDroidCurrent(i) && (target<0 ||
            (slots[i].ent->enemy && slots[i].ent->enemy->s.number==target))) { ++count; continue; }
        if (!recentSeat(i)) continue;
        const auto& a = actors[i];
        if (target >= 0 && a.targetNum != target) continue;
        if (a.state.ownsFire() || a.close.strikeEnds ||
            (a.close.committed && a.movingNow == a.lastThink)) ++count;
    }
    return count;
}

bool KJA_RangedAI02MoveGoal(int i, vec3_t goal) {
    using namespace kja_ranged01_ja;
    if (!closeOn() || !recentSeat(i) || !actors[i].state.moving()) return false;
    VectorCopy(actors[i].goal, goal);
    return true;
}

int KJA_RangedAI02MoveSeats(int target, int self, bool trial) {
    using namespace kja_ranged01_ja;
    if (!closeOn()) return 0;
    int count = 0;
    for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) {
        if (i == self || !recentSeat(i) || actors[i].targetNum != target) continue;
        const auto& a = actors[i];
        if (a.state.moving() || (a.close.committed && a.movingNow == a.lastThink)) ++count;
    }
    if (trial) return count;
    return count + KJA_RangedAI02FoundryMovers(target, self);
}

int KJA_RangedAI02OtherMovers(int target, int self) {
    return KJA_RangedAI02MoveSeats(target, self, true);
}

int KJA_RangedAI02GlobalLimit() {
    return kja_ranged01_ja::closeOn() ?
        kja_ranged01_ja::value("kja_rangedai02_global_attacks", "4", 1, 4) : 0;
}

int KJA_EnemyKitFireAndMelee(int target, int self) {
    return kja_aid02_game::fireHolders(target,self)+KJA_BrainCommittedOn(target);
}

int KJA_RangedAI02GlobalUsed(int self) {
    return kja_aid02_game::fireHolders(-1, self) + KJA_BrainCommittedOn(-1);
}

namespace kja_ranged01_ja {
bool closeCommand(gentity_t* e, usercmd_t* cmd, Slot& s, Actor& a, int i, float dist,
                  float threshold, bool visible, float steered, bool facing, bool damaged) {
    auto& c = a.close;
    const int now = level.time;
    // Ordinary ranged humanoids use their physical gun until a KOTOR melee grant is applied.
    // The dedicated HK/droid and jetpack policies still own their own close actions.
    const bool ordinary=kja_blaster::ranged(s.grant.right.weapon_class)&&!s.calo.hunterEnrolled
        &&e->client->NPC_class!=CLASS_BOBAFETT;
    if (!closeOn() || ordinary || !bashable(e)) {
        if (c.strikeEnds) dropTell(e, BOTH_MELEE1);
        c = {};
        return false;
    }
    const float margin = .01f * value("kja_rangedai02_clear_cm", "140", 75, 300);
    const int clearMs = value("kja_rangedai02_clear_ms", "1200", 600, 3000);
    const bool wasClose = c.committed;
    if (!c.update(now, dist, threshold, margin, clearMs, visible)) {
        if (wasClose) {
            a.state.interrupt(now, a.tune);
            gi.Printf("RANGEDAI02 return id=%08x clear_ms=%d\n", s.id, clearMs);
        }
        return false;
    }
    if (!wasClose) {
        if (a.state.phase == kja_ranged01::Phase::UseItem) dropTell(e, BOTH_FORCEHEAL_QUICK);
        a.state.interrupt(now, a.tune);
        gi.Printf("RANGEDAI02 charge id=%08x dist=%.2f threshold=%.2f\n", s.id, dist, threshold);
    }
    const int recovery = value("kja_rangedai02_recover_ms", "650", 450, 1600) +
        (difficulty() <= 0 ? 200 : difficulty() >= 2 ? -100 : 0);
    const float reach = .01f * value("kja_rangedai02_reach_cm", "135", 100, 175);
    const float m = kja_eai04_game::unitsPerMetre();
    if (c.strikeEnds) {
        if (damageOrStagger(e, damaged) || e->client->ps.torsoAnim != BOTH_MELEE1 ||
            now >= c.strikeEnds) {
            dropTell(e, BOTH_MELEE1);
            c.finish(now, recovery);
        } else if (c.contact(now)) {
            vec3_t point;
            if (facing && KJA_RangedAI02NativeReady(e, kja_ranged02::BashTell, a.tellSerial) &&
                bashPoint(e, e->enemy, reach * m, point)) {
                const bool blocked = guardBash(e, e->enemy, point);
                const bool sent = !blocked && KJA_CombatRangedBash(e, a.tellSerial, e->enemy, point);
                gi.Printf("RANGEDAI02 bash id=%08x seq=%u sent=%d block=%d red=0\n",
                    s.id, a.tellSerial, int(sent), int(blocked));
            } else {
                gi.Printf("RANGEDAI02 bash_whiff id=%08x seq=%u\n", s.id, a.tellSerial);
            }
        }
        return true;
    }
    if (!visible || !facing || damageOrStagger(e, damaged) || now < c.nextStrike) return true;
    if (!kja_ranged02::admits(kja_aid02_game::fireHolders(a.targetNum, i) +
        KJA_BrainCommittedOn(a.targetNum), KJA_EnemyKitEnabled() ? kja_enemykit01::target_limit(difficulty()) : 4,
         KJA_RangedAI02GlobalUsed(i),
        KJA_RangedAI02GlobalLimit())) return true;
    vec3_t point;
    if (bashPoint(e, e->enemy, reach * m, point)) {
        const int impact = value("kja_rangedai02_contact_ms", "250", 180, 500);
        NPC_SetAnim(e, SETANIM_TORSO, BOTH_MELEE1,
            SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD | SETANIM_FLAG_RESTART);
        if (e->client->ps.torsoAnim == BOTH_MELEE1 && c.begin(now, impact, e->client->ps.torsoAnimTimer)) {
            if (!++a.tellSerial) ++a.tellSerial;
        } else {
            dropTell(e, BOTH_MELEE1);
            c.finish(now, recovery);
        }
        return true;
    }
    if (!KJA_RangedAI02MoveSeats(a.targetNum, i, false) &&
        move(e, cmd, e->enemy->currentOrigin, steered)) a.movingNow = now;
    return true;
}
}

unsigned KJA_RangedAI02Presentation(gentity_t* e, unsigned& serial, unsigned& want, unsigned& tellMs) {
    using namespace kja_ranged01_ja;
    serial = want = tellMs = 0;
    if (!usable) return 0;
    const int i = slotIndex(e);
    if (i < 0) return 0;
    // Live droids never initialize the legacy RANGEDAI01 command.
    const bool paired=(k2.flags&0x8000u) && (slots[i].grant.k2_defense&0x08000000u);
    if (regularDroidCurrent(i) && (paired || closeOn())) {
        auto& droid=regularDroidBashes[i];
        serial=droid.serial;
        if(paired && droid.reported!=serial) {
            droid.reported=serial;
            gi.Printf("DROIDCLOSE53 peer_tell id=%08x epoch=%u serial=%u legacy_ready=%d\n",
                      slots[i].id,slots[i].epoch,serial,int(closeOn()));
        }
        return kja_droid_close::BashTell;
    }
    if (!closeOn()) return 0;
    if (hkBashCurrent(i) && hkBashes[i].strike.strikeEnds > level.time) {
        serial=hkBashes[i].serial;
        return kja_ranged02::BashTell;
    }
    const bool ordinary = KJA_EnemyKitEnabled() && !kja_e07::machine(slots[i].grant);
    if (!recentSeat(i)) {
        const auto& s = slots[i];
        auto& a = machineKit[i];
        if (!gi.cvar("kja_rangedai01", "1", CVAR_ARCHIVE)->integer || !live(s) ||
            s.state != KJA_NPC_JA_ACTIVE || s.frozen || s.held || !targetable(e, e->enemy) ||
            (!ordinary && !kja_e07::machine(s.grant)) || !kja_enemy02::valid(s.grant) ||
            kja_companion::ally(s.grant) || (s.grant.flags & (KJA_NPC_G_BOSS | KJA_NPC_G_TRANSFORM_ONLY)) ||
            (!ordinary && (e->client->ps.weapon == WP_NONE || e->client->ps.weapon == WP_SABER))) return 0;
        if (a.id != s.id || a.gen != s.generation || a.epoch != s.epoch) {
            a = {};
            a.id = s.id;
            a.gen = s.generation;
            a.epoch = s.epoch;
            a.tune = settings();
            a.hp = s.grant.hp;
            a.admittedAt = level.time;
        }
        if (s.grant.hp < a.hp) a.hurtAt = level.time;
        a.hp = s.grant.hp;
        tellMs = ordinary ? kja_enemykit01::ordinary_tell_ms : unsigned(a.tune.tell);
        if (ordinary) {
            const float distanceCm = Distance(e->currentOrigin, e->enemy->currentOrigin) *
                100.f / kja_eai04_game::unitsPerMetre();
            if (e->client->ps.weaponTime > 0 || PM_SaberInAttack(e->client->ps.saberMove) ||
                (PM_ForceAnim(e->client->ps.torsoAnim) && !KJA_RangedAI02KitBusy(e))) return 0;
            if (kja_enemykit01::safe_to_heal(s.grant.hp,s.grant.max_hp,distanceCm,true)) want |= kja_ranged02::Heal;
            if (a.hurtAt >= 0 && level.time-a.hurtAt<=kja_enemykit01::shield_threat_ms) want |= kja_ranged02::Shield;
            if (level.time-a.admittedAt<=kja_enemykit01::stim_opening_ms) want |= kja_ranged02::Stim;
            return 0;
        }
        const auto* use = healUse(s);
        if (use && use->requests < healLimit(difficulty()) && a.tune.heal &&
            s.grant.max_hp > 0 && s.grant.hp * 100 <= s.grant.max_hp * a.tune.heal) want |= kja_ranged02::Repair;
        if (a.hurtAt >= 0 && level.time - a.hurtAt <= 2200) want |= kja_ranged02::Shield;
        return 0;
    }
    const auto& a = actors[i];
    const Slot& s = slots[i];
    // Proposal only. RANGEDAI02/NPCMODES01 own all inventory, tokens, and effects.
    if (a.r53word && a.r53word==s.grant.profile_id && a.r53host==k2.host_epoch && a.r53area==k2.area_id &&
        ranged53::kit(a.r53word) && !s.calo.hunterEnrolled && s.calo.kitAttack==kja_calo::None) {
        if (a.state.ownsFire() || a.state.moving() || s.ent->enemy!=&g_entities[a.targetNum] ||
            !e->client || (PM_PainAnim(e->client->ps.torsoAnim) && !KJA_RangedAI02KitBusy(e))) return 0;
        const float cm=100.f*Distance(e->currentOrigin,e->enemy->currentOrigin)/kja_eai04_game::unitsPerMetre();
        tellMs=kja_enemykit01::ordinary_tell_ms;
        if (kja_enemykit01::safe_to_heal(s.grant.hp,s.grant.max_hp,cm,a.r53Visible)) want|=kja_ranged02::Heal;
        if (a.hurtAt>=0 && level.time-a.hurtAt<=kja_enemykit01::shield_threat_ms) want|=kja_ranged02::Shield;
        if (level.time-a.admittedAt<=kja_enemykit01::stim_opening_ms && a.r53Visible) want|=kja_ranged02::Stim;
        if (want) ranged53Log(s,actors[i],ranged53::Kit,"kit_intent",int(want));
        return 0;
    }
    if (a.close.strikeEnds && level.time < a.close.strikeEnds) {
        serial = a.tellSerial;
        return kja_ranged02::BashTell;
    }
    if (a.state.phase == kja_ranged01::Phase::UseItem) {
        serial = a.tellSerial;
        tellMs = unsigned(a.tune.tell);
        return kja_ranged02::ForceTell;
    }
    if (a.close.committed || a.state.ownsFire() || a.state.moving() ||
        !gi.cvar("kja_rangedai01", "1", CVAR_ARCHIVE)->integer) return 0;
    tellMs = unsigned(a.tune.tell);
    if (ordinary) {
        tellMs = kja_enemykit01::ordinary_tell_ms;
        const float distanceCm = Distance(e->currentOrigin,e->enemy->currentOrigin) *
            100.f / kja_eai04_game::unitsPerMetre();
        if (!healAvailable(s,a) && kja_enemykit01::safe_to_heal(s.grant.hp,s.grant.max_hp,distanceCm,true))
            want |= kja_ranged02::Heal;
        if (a.hurtAt >= 0 && level.time-a.hurtAt<=kja_enemykit01::shield_threat_ms) want |= kja_ranged02::Shield;
        if (level.time-a.admittedAt<=kja_enemykit01::stim_opening_ms) want |= kja_ranged02::Stim;
        return 0;
    }
    const auto* use = healUse(s);
    if (use && use->requests < healLimit(difficulty()) && a.tune.heal &&
        s.grant.max_hp > 0 && s.grant.hp * 100 <= s.grant.max_hp * a.tune.heal &&
        !healAvailable(s, a)) want |= kja_ranged02::Heal | kja_ranged02::Repair;
    if (a.hurtAt >= 0 && level.time - a.hurtAt <= 2200) want |= kja_ranged02::Shield;
    if (difficulty() >= 2 && level.time - a.admittedAt <= 5000) want |= kja_ranged02::Stim;
    return 0;
}

void KJA_RangedAI02RecoveryKitSpent(gentity_t* e) {
    using namespace kja_ranged01_ja;
    const int i = slotIndex(e);
    if (i < 0) return;
    auto* use = healUse(slots[i]);
    if (!use) return;
    use->id = slots[i].id;
    use->generation = slots[i].generation;
    ++use->requests;
}

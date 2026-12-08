// Unit 185 private policy. Unit 29 calls the last-mile usercmd hook for fresh AND replayed commands.
// The weapon state machine, K2 contacts, cast settlement and native stealth awareness remain their existing owners.
namespace {
namespace kja_saber53 {
enum Lane : unsigned { Combo = 1, Group = 2, Evade = 4, Force = 8, Assassin = 16 };
enum Witness : unsigned { Gate, Role, Swing, Defend, Reaction, NativeEvade, Conceal, RetreatStep, Ambush, Count };
constexpr unsigned AssassinRank = 3;
constexpr float DuelRangeM = 2.25f, OutsideM = 3.4f, RadiusM = 9.f;
constexpr int PulseMs = 100, SightSampleMs = 100;

struct Tuning {
    unsigned modes, tier, chain;
    int recovery, evasion, hurt;
};
Tuning tuning(const Slot& s) {
    const uint32_t w = s.grant.profile_id;
    return {(w >> 24) & 31u, (w >> 8) & 3u, 1u + ((w >> 10) & 3u),
            int((w >> 12) & 31u) * 100, int((w >> 17) & 15u) * 250, int((w >> 21) & 7u) * 10};
}
struct Actor {
    uint32_t id = 0, generation = 0, epoch = 0;
    int logAt[Count]{}, prevChain = 0, prevMove = 0, swings = 0, recoverAt = 0;
    int evadeUntil = 0, evadeAt = 0, evadeSide = 0, senseAt = 0, forceAnim = 0;
    int cloakEnds = 0, retreatEnds = 0, ambushAt = 0, ambushEnd = 0;
    bool approach = false, retreated = false, retreat = false, ambush = false;
};
Actor actors[KJA_NPC_SLOTS]{};
uint32_t host = 0, session = 0, area = 0, playerId = 0;
int lastTick = -1;
unsigned duelists = 0;

void note(const Slot& s, Actor& a, Witness channel, const char* event, int detail = 0) {
    if (level.time < a.logAt[channel] && a.logAt[channel] - level.time <= 750) return;
    a.logAt[channel] = level.time + 750;
    gi.Printf("SABER53 %s id=%08x epoch=%u tier=%u value=%d time=%d\n",
              event, s.id, s.epoch, tuning(s).tier, detail, level.time);
}

bool matches(const Slot& s, const Actor& a) {
    return s.id == a.id && s.generation == a.generation && s.epoch == a.epoch;
}
bool tagged(const Slot& s) {
    return (s.grant.profile_id & 0xe0000000u) == 0x60000000u && tuning(s).recovery >= 400;
}
bool eligible(const Slot& s) {
    if (!tagged(s) || !usable || playerYield || k2OwnsPlayer || !k2.player_id ||
        s.state != KJA_NPC_JA_ACTIVE || s.grant.hp <= 0 ||
        !(s.grant.flags & KJA_NPC_G_POSE_MAP) ||
        (s.grant.flags & (KJA_NPC_G_BOSS | KJA_NPC_G_TRANSFORM_ONLY)) ||
        kja_companion::ally(s.grant) || !live(s) || s.ent->client->ps.weapon != WP_SABER) return false;
    const auto w = s.grant.right.weapon_class;
    return tuning(s).tier == AssassinRank ? w == KJA_W_MELEE_STAFF && kja_enemy03::valid(s.grant)
                                          : w == KJA_W_SABER || w == KJA_W_SHORT || w == KJA_W_STAFF;
}
bool target(const Slot& s, gentity_t& p) {
    return p.inuse && p.client && p.health > 0 && s.ent->enemy == &p &&
        KJA_CompOpponents(s.ent, &p) && KJA_StealthAllows(s.ent, &p);
}
bool committed(const playerState_t& ps) {
    return ps.weaponTime > 0 && (PM_SaberInAttack(ps.saberMove) || PM_SaberInSpecialAttack(ps.torsoAnim));
}
bool forced(const Slot&, int); // Defined below, delegates to the existing ForceAI01 state.
bool validFooting(const Slot& s) {
    auto& ps = s.ent->client->ps;
    return !s.held && !s.frozen && !PM_InKnockDown(&ps) && !PM_InRoll(&ps) &&
        ps.groundEntityNum != ENTITYNUM_NONE && ps.saberLockTime <= level.time &&
        s.ent->painDebounceTime <= level.time && !ps.saberInFlight;
}
void pick(gentity_t& p) {
    duelists = 0;
    float range[KJA_NPC_SLOTS]{};
    bool candidate[KJA_NPC_SLOTS]{}, busy[KJA_NPC_SLOTS]{};
    for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) {
        const Slot& s = slots[i];
        if (!eligible(s) || !(tuning(s).modes & Group) || !target(s, p) ||
            s.held || s.frozen || forced(s, i)) continue;
        range[i] = DistanceSquared(s.ent->currentOrigin, p.currentOrigin);
        if (range[i] > RadiusM * RadiusM * metres * metres) continue;
        const Actor& a = actors[i];
        busy[i] = committed(s.ent->client->ps) || s.ent->client->ps.saberLockTime > level.time;
        if (!busy[i] && (!validFooting(s) || (matches(s, a) &&
            (a.retreat || level.time < a.recoverAt || level.time < a.evadeUntil)))) continue;
        candidate[i] = true;
    }
    for (int n = 0; n < 2; ++n) {
        int best = -1;
        for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) {
            if (!candidate[i] || (duelists & (1u << i))) continue;
            const unsigned tier = tuning(slots[i]).tier, rank = tier == AssassinRank ? 1u : tier;
            const unsigned bt = best < 0 ? 0 : tuning(slots[best]).tier;
            const unsigned brank = bt == AssassinRank ? 1u : bt;
            // Never preempt an active contact. At the next opening, leaders then nearest then stable id.
            if (best < 0 || (busy[i] != busy[best] ? busy[i] :
                rank != brank ? rank > brank : range[i] != range[best] ? range[i] < range[best] :
                slots[i].id < slots[best].id)) best = i;
        }
        if (best >= 0) duelists |= 1u << best;
    }
}
void tick(gentity_t& p) {
    if (lastTick > level.time || host != k2.host_epoch || session != ja.producer_session ||
        area != k2.area_id || playerId != k2.player_id) {
        for (auto& a : actors) a = Actor{};
        host = k2.host_epoch;
        session = ja.producer_session;
        area = k2.area_id;
        playerId = k2.player_id;
        lastTick = -1;
    }
    if (lastTick == level.time) return;
    lastTick = level.time;
    pick(p);
}

void quiet(usercmd_t& cmd) {
    cmd.buttons &= ~(BUTTON_ATTACK | BUTTON_ALT_ATTACK);
    cmd.forwardmove = cmd.rightmove = cmd.upmove = 0;
}
bool path(gentity_t& e, const vec3_t dir, float length) {
    const int solid = MASK_NPCSOLID | CONTENTS_BOTCLIP;
    vec3_t end, down;
    VectorMA(e.currentOrigin, length, dir, end);
    trace_t sweep;
    gi.trace(&sweep, e.currentOrigin, e.mins, e.maxs, end, e.s.number, solid, G2_NOCOLLIDE, 0);
    if (sweep.startsolid || sweep.allsolid || sweep.fraction < 1.f) return false;
    VectorCopy(end, down);
    down[2] -= STEPSIZE;
    gi.trace(&sweep, end, e.mins, e.maxs, down, e.s.number, solid, G2_NOCOLLIDE, 0);
    return !sweep.startsolid && !sweep.allsolid && sweep.fraction < 1.f &&
        sweep.plane.normal[2] >= .7f && sweep.entityNum != g_entities[0].s.number;
}
bool move(gentity_t& e, gentity_t& p, usercmd_t& cmd, int forward, int side, float length) {
    vec3_t dir, yaw, f, r, end;
    VectorSubtract(p.currentOrigin, e.currentOrigin, dir);
    dir[2] = 0;
    if (VectorNormalize(dir) <= 0.f) return false;
    vectoangles(dir, yaw);
    AngleVectors(yaw, f, r, nullptr);
    VectorScale(f, float(forward), end);
    VectorMA(end, float(side), r, end);
    VectorNormalize(end);
    if (!path(e, end, length)) return false;
    cmd.angles[YAW] = ANGLE2SHORT(yaw[YAW]) - e.client->ps.delta_angles[YAW];
    cmd.forwardmove = static_cast<signed char>(forward);
    cmd.rightmove = static_cast<signed char>(side);
    VectorClear(e.client->ps.moveDir);
    return true;
}
bool visible(gentity_t& a, gentity_t& p) {
    vec3_t from, to;
    VectorCopy(a.currentOrigin, from);
    VectorCopy(p.currentOrigin, to);
    from[2] += a.client->ps.viewheight;
    to[2] += p.client->ps.viewheight / 2;
    trace_t tr;
    gi.trace(&tr, from, nullptr, nullptr, to, a.s.number, MASK_SHOT, G2_NOCOLLIDE, 0);
    return !tr.startsolid && (tr.fraction >= 1.f || tr.entityNum == p.s.number);
}
bool threatening(const gentity_t& m, const gentity_t& e) {
    vec3_t d, miss;
    VectorSubtract(e.currentOrigin, m.currentOrigin, d);
    const float speed2 = DotProduct(m.s.pos.trDelta, m.s.pos.trDelta);
    if (speed2 < 1.f) return false;
    const float t = DotProduct(d, m.s.pos.trDelta) / speed2;
    if (t <= 0.f || t > .22f) return false; // Seconds to closest approach, not elapsed game milliseconds.
    VectorMA(d, -t, m.s.pos.trDelta, miss);
    const float radius = e.maxs[0] + 8.f;
    if (DotProduct(miss, miss) >= radius * radius) return false;
    trace_t tr;
    gi.trace(&tr, m.currentOrigin, nullptr, nullptr, e.currentOrigin, m.s.number,
        MASK_SOLID, G2_NOCOLLIDE, 0);
    return !tr.startsolid && (tr.fraction >= 1.f || tr.entityNum == e.s.number);
}
int danger(gentity_t& e, gentity_t& p, Actor& a, float dist) {
    auto& ps = p.client->ps;
    const int anim = ps.torsoAnimTimer > 0 ? ps.torsoAnim : 0;
    const bool force = (anim == BOTH_FORCEPUSH || anim == BOTH_FORCEPULL) && a.forceAnim != anim;
    a.forceAnim = anim;
    if (force && dist < RadiusM * metres && visible(e, p)) {
        vec3_t dir, f;
        VectorSubtract(e.currentOrigin, p.currentOrigin, dir);
        VectorNormalize(dir);
        AngleVectors(ps.viewangles, f, nullptr, nullptr);
        if (DotProduct(dir, f) > .65f) return 3;
    }
    int flight = ps.saberEntityNum;
    if (ps.saberInFlight && flight > 0 && flight < ENTITYNUM_WORLD && g_entities[flight].inuse &&
        g_entities[flight].owner == &p && threatening(g_entities[flight], e)) return 2;
    for (int n = 1; n < globals.num_entities; ++n) {
        const auto& m = g_entities[n];
        if (m.inuse && m.s.eType == ET_MISSILE && m.owner == &p && threatening(m, e)) return 1;
    }
    return 0;
}
void cloak(gentity_t& e, Actor& a, bool enable) {
    int& expiry = e.client->ps.powerups[PW_CLOAKED];
    if (enable) {
        if (expiry > level.time && expiry != a.cloakEnds) return; // Do not overwrite stock cloak.
        expiry = a.cloakEnds = level.time + 2 * PulseMs;
    } else {
        if (a.cloakEnds && expiry == a.cloakEnds) expiry = 0;
        a.cloakEnds = 0;
    }
}
bool assassin(Slot& s, gentity_t& p, Actor& a, const Tuning& t, usercmd_t& cmd, float dist, bool duel) {
    auto& e = *s.ent;
    const int now = level.time;
    const bool close = dist <= DuelRangeM * metres;
    const bool injured = !a.retreated && s.grant.max_hp > 0 && 100ll * s.grant.hp <=
        static_cast<long long>(s.grant.max_hp) * t.hurt;
    if (!a.approach && !a.retreat && !a.ambush && !injured) return false;
    const bool sight = visible(e, p);
    if (injured) {
        a.retreat = a.retreated = true;
        a.approach = a.ambush = false;
        a.retreatEnds = now + 3 * t.recovery;
        cloak(e, a, false);
        note(s, a, Conceal, "assassin_disengage", t.hurt);
    }
    if (a.retreat) {
        if (now < a.retreatEnds) {
            quiet(cmd);
            if (!sight && dist >= OutsideM * metres) {
                a.retreat = false;
                a.approach = true;
                cloak(e, a, true);
                note(s, a, Conceal, "assassin_recloak_peer");
            } else {
                const int side = (s.id & 1u) ? 64 : -64;
                const bool moved = move(e, p, cmd, -96, side, 24.f) || move(e, p, cmd, -96, -side, 24.f);
                note(s, a, RetreatStep, moved ? "assassin_retreat_step" : "assassin_retreat_blocked");
            }
            return true;
        }
        a.retreat = false;
        note(s, a, Conceal, "assassin_retreat_expired");
    }
    if (a.approach) {
        if (!duel || !close || !sight) {
            cloak(e, a, true);
            // Retain stock pathfinding until the reveal, but never carry a cached attack through it.
            cmd.buttons &= ~(BUTTON_ATTACK | BUTTON_ALT_ATTACK);
            note(s, a, Role, "assassin_approach_peer");
            return duel; // Non-duelists still obey the support movement fence.
        }
        a.approach = false;
        a.ambush = true;
        a.ambushAt = now + t.recovery / 2;
        a.ambushEnd = a.ambushAt + t.recovery / 2;
        cloak(e, a, false);
        note(s, a, Conceal, "assassin_reveal", a.ambushAt - now);
    }
    if (!a.ambush) return false;
    quiet(cmd);
    if (!duel || !close || !sight || now >= a.ambushEnd) {
        a.ambush = false;
        note(s, a, Ambush, "assassin_abort");
    } else if (now >= a.ambushAt) {
        const bool pointed = move(e, p, cmd, 32, 0, 12.f);
        if (pointed && e.client->ps.weaponTime <= 0 && !(e.NPC->scriptFlags & SCF_DONT_FIRE)) {
            cmd.buttons |= BUTTON_ATTACK;
            note(s, a, Ambush, "assassin_ambush_input");
        } else note(s, a, Ambush, "assassin_ambush_blocked");
    } else note(s, a, Gate, "assassin_hold_tell");
    return true;
}

void command(Slot& s, int i, gentity_t& p, usercmd_t& cmd) {
    const Tuning t = tuning(s);
    auto& e = *s.ent;
    auto& ps = e.client->ps;
    auto& a = actors[i];
    const int now = level.time;
    if (!matches(s, a)) {
        a = Actor{};
        a.id = s.id;
        a.generation = s.generation;
        a.epoch = s.epoch;
        a.approach = t.tier == AssassinRank && (t.modes & Assassin);
    }
    const bool nativeAttack = PM_SaberInAttack(ps.saberMove) || PM_SaberInSpecialAttack(ps.torsoAnim);
    if (nativeAttack && (ps.saberAttackChainCount > a.prevChain || ps.saberMove != a.prevMove)) {
        const bool ambush = a.ambush && now >= a.ambushAt;
        a.ambush = false;
        ++a.swings;
        note(s, a, Swing, ambush ? "assassin_ambush_native" : "native_swing", a.swings);
        if ((t.modes & Combo) && unsigned(a.swings) >= t.chain)
            a.recoverAt = now + clampi(ps.weaponTime, 0, 2000) + t.recovery;
    }
    a.prevChain = ps.saberAttackChainCount;
    a.prevMove = ps.saberMove;
    if (PM_SaberInParry(ps.saberMove) || ps.saberBlocked != BLOCKED_NONE)
        note(s, a, Defend, "native_block_parry", ps.saberMove);
    if (PM_InRoll(&ps)) note(s, a, NativeEvade, "native_roll", ps.legsAnim);
    if (ps.legsAnimTimer > 0 && (ps.legsAnim == BOTH_FLIP_L || ps.legsAnim == BOTH_FLIP_R ||
        ps.legsAnim == BOTH_FLIP_F || ps.legsAnim == BOTH_FLIP_B ||
        ps.legsAnim == BOTH_BUTTERFLY_LEFT || ps.legsAnim == BOTH_BUTTERFLY_RIGHT))
        note(s, a, NativeEvade, "native_flip", ps.legsAnim);

    const bool hasTarget = target(s, p), inForce = forced(s, i);
    if (!hasTarget || !validFooting(s) || inForce) {
        cloak(e, a, false);
        a.ambush = false;
        a.evadeUntil = 0;
        if ((t.modes & Group) && (s.held || s.frozen || inForce || !hasTarget ||
            !(duelists & (1u << i)))) cmd.buttons &= ~(BUTTON_ATTACK | BUTTON_ALT_ATTACK);
        note(s, a, Gate, "pass_native_gate");
        return;
    }
    const float dist = Distance(e.currentOrigin, p.currentOrigin);
    const bool grouped = (t.modes & Group) && dist <= RadiusM * metres;
    const bool duel = !grouped || (duelists & (1u << i));
    if ((t.modes & Evade) && !committed(ps) && now >= a.senseAt) {
        a.senseAt = now + SightSampleMs;
        const int threat = danger(e, p, a, dist);
        if (threat && now >= a.evadeAt) {
            a.evadeSide = ((s.id ^ unsigned(now / PulseMs)) & 1u) ? 1 : -1;
            a.evadeUntil = now + 2 * PulseMs;
            a.evadeAt = now + t.evasion;
            note(s, a, Reaction, "evade_detect", threat);
        }
    }
    if (now < a.evadeUntil && !committed(ps)) {
        cloak(e, a, false);
        quiet(cmd);
        const bool step = move(e, p, cmd, 0, 112 * a.evadeSide, 32.f) ||
            move(e, p, cmd, 0, -112 * a.evadeSide, 32.f);
        // Try a stock roll only once, for mid/high/assassin bolt or saber reactions with room to roll.
        if (step && t.tier > 0 && a.forceAnim != BOTH_FORCEPUSH && a.forceAnim != BOTH_FORCEPULL &&
            now == a.evadeAt - t.evasion && !(e.NPC->scriptFlags & SCF_NO_ACROBATICS) &&
            !(ps.saber[0].saberFlags & SFL_NO_ROLLS)) {
            const int side = cmd.rightmove;
            if (move(e, p, cmd, 0, side, 192.f)) {
                cmd.buttons &= ~BUTTON_WALKING;
                cmd.upmove = -127; // PM_TryRoll can decline; next command resumes the sidestep.
                note(s, a, Role, "evade_roll_input");
                return;
            }
        }
        note(s, a, Role, step ? "evade_step" : "evade_blocked");
        return;
    }
    if (t.tier == AssassinRank && (t.modes & Assassin) && !committed(ps) &&
        assassin(s, p, a, t, cmd, dist, duel)) return;
    if (!duel) {
        quiet(cmd);
        if (committed(ps)) { note(s, a, Role, "support_finish_native"); return; }
        const int side = ((s.id ^ unsigned(now / t.recovery)) & 1u) ? 64 : -64;
        const int fwd = dist < OutsideM * metres ? -80 : 0;
        const bool moved = move(e, p, cmd, fwd, side, 24.f) || move(e, p, cmd, fwd, -side, 24.f);
        note(s, a, Role, moved ? "support_circle" : "support_hold", int(duelists));
        return;
    }
    if ((t.modes & Combo) && a.recoverAt) {
        if (now < a.recoverAt || committed(ps)) {
            cmd.buttons &= ~(BUTTON_ATTACK | BUTTON_ALT_ATTACK);
            note(s, a, Role, "combo_recover", a.swings);
            return;
        }
        a.recoverAt = a.swings = 0;
    } else if (!nativeAttack && !ps.saberAttackChainCount && ps.weaponTime <= 0) {
        a.swings = 0; // The stock chain ended early, e.g. a parry or release.
    }
    note(s, a, Role, "duel_stock", int(duelists)); // Native advance, circling, direction choice and parry stay intact.
}
bool forced(const Slot& s, int i) {
    const auto& a = kja_forceai01::fight.actors[i];
    // A legacy managed caster (with the new Force switch off) still owns its actual tell.
    return s.force.sequence || (kja_forceai01::sameOwner(a, s) && a.phase != kja_forceai01::Ready) ||
        (s.ent->client->ps.torsoAnimTimer > 0 && PM_ForceAnim(s.ent->client->ps.torsoAnim));
}
} // namespace kja_saber53
} // namespace

void KJA_Saber53Cmd(gentity_t* e, usercmd_t* cmd) {
    if (!cmd || !usable) return;
    const int i = slotIndex(e);
    if (i < 0) return;
    auto& s = slots[i];
    if (!kja_saber53::eligible(s)) return;
    auto& p = g_entities[0];
    kja_saber53::tick(p);
    kja_saber53::command(s, i, p, *cmd);
}

// Included inside ff01_sp. The ordinary NPC status echo carries swept feet.
#include "slam270b_wire_v001.h"
namespace held_slam {
using namespace slamheld242;
struct Victim {
    kjfp::Event event{};
    unsigned generation = 0, slot = 0, epoch = 0, owner = 0;
    int entity = ENTITYNUM_NONE, changed = 0, last = 0;
    float z = 0.f, gap = 0.f;
    Phase phase = LiftPose;
    bool contact = false, release = false, impact = false, lift_pending = false;
    bool visual_probe = false, ownsAirPose = false, transform_only = false, ground_only = false;
    int visual_probe_at = 0;
    vec3_t feet{}, normal{};
};
static Victim victim;
static void clear() {
    if (victim.event.serial) {
        unsigned generation=0,slot=0;
        auto* e=body(victim.event.target,generation,slot);
        if (e && generation==victim.generation && slot==victim.slot && e->s.number==victim.entity)
        {
            if (e->client && e->health>0 && victim.ownsAirPose && !victim.impact) {
                auto& ps=e->client->ps;
                if (ps.torsoAnim==BOTH_INAIR1) ps.torsoAnimTimer=0;
                if (ps.legsAnim==BOTH_INAIR1) ps.legsAnimTimer=0;
            }
            KJA_JetstateEndControl(e,KJA_JetControl::Slam,victim.event.serial,false);
        }
    }
    if (victim.event.serial && !victim.release && slam349::arm.cast==victim.event.cast)
        slam349::arm.active=false;
    victim={};
}
#include "slam270b_probe_v001.inl"

static bool post(const kjfp::State& seen, Phase phase, float units = 0.f) {
    auto& channel = kjfp::channel();
    if (!channel.lock()) return false;
    auto& wire = *channel.p;
    const auto& e = victim.event;
    bool same = kjfp::fresh(wire) && wire.pid == seen.pid && wire.area == e.area &&
        wire.cast == e.cast && wire.player == e.actor && wire.castrow == seen.castrow;
    if (same && (phase == Floor || (victim.transform_only && phase == LiftPose))) {
        auto* view = forcevisible139::view(false);
        auto* slot = view ? &view->slots[e.serial%8] : nullptr;
        same = slot && forcevisible139::matches(slot->permit,wire,e) &&
            slot->permit.generation == victim.generation && slot->permit.epoch == victim.epoch;
        if (phase == Floor) same = same && std::isfinite(units) && units > 0.f;
        if (same && phase == Floor) slot->sample = {FloorSample,GetTickCount(),
            {victim.feet[0]/units,victim.feet[1]/units,victim.feet[2]/units},
            {victim.normal[0],victim.normal[1],victim.normal[2]},0.f};
    }
    if (same) kjfp::post(wire,e.actor,e.target,kjfp::slam,e.tier,phase);
    channel.unlock();
    return same;
}

static unsigned row_for_gesture(uint32_t caster) {
    if (victim.event.actor != caster || victim.release || victim.impact || !victim.event.serial) return 0;
    return victim.event.tier % 64 == 50 ? 311u : 310u;
}

static gentity_t* live_body(gentity_t* player) {
    unsigned generation = 0, slot = 0;
    auto* e = body(victim.event.target,generation,slot);
    if (!e || generation != victim.generation || slot != victim.slot || e->s.number != victim.entity ||
        !KJA_CompOpponents(player,e) || ((e->flags & FL_NO_KNOCKBACK) && !victim.ground_only)) return nullptr;
    if (victim.transform_only) {
        kja_npc_attack grant{};
        if (!KJA_NpcAttackInfo(e,grant) || grant.id != victim.event.target || grant.generation != generation ||
            grant.owner_epoch != victim.owner || !(grant.flags & KJA_NPC_G_TRANSFORM_ONLY)) return nullptr;
    }
    return e;
}

// All six phase cues carry the existing shared cast ID. SLAMRIG242 can
// consume them independently of the stock SP animation fallback.
static void pose(const kjfp::State& state, gentity_t* e, Phase phase) {
    victim.phase = phase;
    victim.changed = level.time;
    const bool sent = post(state,phase);
    if (phase == LiftPose) victim.lift_pending = !sent;
    gi.Printf("SLAMHELD242 pose cast=%u victim=%08x gen=%u phase=%u\n",
              unsigned(victim.event.cast),unsigned(victim.event.target),victim.generation,unsigned(phase));
    if (!e || e->health <= 0) return;
    // The host drives the qualified Odyssey clips. Unsupported bodies get one airborne
    // presentation on the peer, with their ordinary impact/get-up. No choke writer on this path.
    if (phase == LiftPose && !victim.transform_only && PM_HasAnimation(e,BOTH_INAIR1)) {
        NPC_SetAnim(e,SETANIM_BOTH,BOTH_INAIR1,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
        victim.ownsAirPose = e->client && e->client->ps.torsoAnim==BOTH_INAIR1 && e->client->ps.legsAnim==BOTH_INAIR1;
    }
    if (phase == DropPose && slam349::arm.cast == victim.event.cast)
        slam349::arm.drop(level.time);
}

static void position(gentity_t* e, const trace_t& trace, int ground) {
    auto& ps = e->client->ps;
    gi.unlinkentity(e);
    VectorCopy(trace.endpos,ps.origin);
    VectorCopy(trace.endpos,e->currentOrigin);
    VectorClear(ps.velocity);
    VectorClear(ps.moveDir);
    ps.groundEntityNum = ground;
    e->forcePushTime = level.time + 120;
    ps.pm_flags |= PMF_TIME_KNOCKBACK;
    if (ps.pm_time < 80) ps.pm_time = 80;
    PlayerStateToEntityState(&ps,&e->s);
    gi.linkentity(e);
}

static bool supporting_floor(const trace_t& tr) {
    const bool world = tr.entityNum == ENTITYNUM_WORLD;
    const bool mover = tr.entityNum >= 0 && tr.entityNum < ENTITYNUM_MAX_NORMAL &&
        PInUse(tr.entityNum) && g_entities[tr.entityNum].bmodel && !g_entities[tr.entityNum].client;
    return support(tr.startsolid,tr.allsolid,tr.fraction,tr.plane.normal[2],world || mover);
}

// An NPC proxy can have no playerState ground entity even at floor level.
// Use its collision hull and the same support contract used for ordinary slam.
static trace_t ground_probe(gentity_t* e,float units) {
    vec3_t end;
    VectorCopy(e->currentOrigin,end);
    end[2] -= .25f*units;
    trace_t tr{};
    sweep(tr,e,end,MASK_PLAYERSOLID);
    return tr;
}

static void tick(const kjfp::State& state,gentity_t* player,float units) {
    auto& v = victim;
    if (!v.event.serial) return;
    if (v.event.cast != state.cast || v.event.area != state.area || v.event.actor != state.player ||
        KJA_CombatHostEpoch() != v.epoch || KJA_DominionCasterInterrupted(player,state.player)) {
        clear();
        return;
    }
    auto* e = live_body(player);
    if (v.impact) {
        if (!e) { clear(); return; }
        auto& ps = e->client->ps;
        if (v.phase == DownPose && (PM_InGetUp(&ps) ||
            (level.time - v.changed >= 800 && !PM_InKnockDown(&ps)))) {
            pose(state,e,GetUpPose);
            clear();
        }
        return;
    }
    if (!e) {
        if (!v.contact) clear();
        return; // Host may have settled a lethal hit before the Impact receipt.
    }
    KJA_JetstateKeepControl(e,KJA_JetControl::Slam,v.event.serial);
    if (v.lift_pending) v.lift_pending = !post(state,LiftPose);
    const int dt = std::clamp(level.time - v.last,0,65);
    if (!dt) return;
    v.last = level.time;
    if (v.visual_probe && !v.contact && level.time - v.visual_probe_at >= 60) {
        slam270b_post_clearance(state,slam270b_clearance(e,units));
        v.visual_probe_at = level.time;
    }
    if (v.contact) {
        if (level.time - v.changed > 550) clear();
        return;
    }

    vec3_t end;
    VectorCopy(e->currentOrigin,end);
    if (v.release) {
        trace_t tr{};
        if (v.ground_only) tr = ground_probe(e,units);
        else {
            end[2] -= 23.f * units * (.001f * dt);
            sweep(tr,e,end,MASK_PLAYERSOLID);
        }
        if (supporting_floor(tr)) {
            position(e,tr,tr.entityNum);
            VectorCopy(tr.endpos,v.feet);
            v.feet[2] += e->mins[2];
            VectorCopy(tr.plane.normal,v.normal);
            if (post(state,Floor,units)) {
                // As for an already-thrown victim, suppress the generic second throw on the effect edge.
                if (v.transform_only) e->forcePushTime = level.time + 600;
                v.contact = true;
                v.changed = level.time;
                gi.Printf("SLAMHELD242 floor cast=%u target=%08x gen=%u entity=%d at=(%.2f %.2f %.2f)\n",
                    unsigned(v.event.cast),unsigned(v.event.target),v.generation,tr.entityNum,
                    double(v.feet[0]),double(v.feet[1]),double(v.feet[2]));
            }
        } else if (!v.ground_only && !tr.startsolid && !tr.allsolid && tr.fraction > 0.f) {
            position(e,tr,ENTITYNUM_NONE);
        }
        return;
    }

    if (v.ground_only) return;
    vec3_t aim;
    const float elapsed = float(level.time-v.changed);
    if (v.phase == LiftPose && elapsed < float(kja_slam270b_wire::liftMs)) {
        end[2] = std::min(v.z + 2.f*units,end[2] + 9.f*units*.001f*dt);
    } else {
        if (v.phase == LiftPose) pose(state,e,HoldPose);
        else if (v.phase == HoldPose && elapsed >= 350.f) pose(state,e,FlailPose);
        VectorMA(player->client->ps.origin,v.gap,cg.refdef.viewaxis[0],aim);
        aim[2] = std::clamp(aim[2] + 1.65f*units,v.z+.4f*units,v.z+2.8f*units);
        vec3_t delta;
        VectorSubtract(aim,e->currentOrigin,delta);
        if (!std::isfinite(VectorLengthSquared(delta))) { clear(); return; }
        const float distance = VectorNormalize(delta);
        VectorMA(e->currentOrigin,std::min(distance,8.f*units*.001f*dt),delta,end);
        if (v.ownsAirPose && e->client->ps.torsoAnim==BOTH_INAIR1 && e->client->ps.torsoAnimTimer < 100) e->client->ps.torsoAnimTimer = 100;
        if (v.ownsAirPose && e->client->ps.legsAnim==BOTH_INAIR1 && e->client->ps.legsAnimTimer < 100) e->client->ps.legsAnimTimer = 100;
    }
    trace_t tr{};
    sweep(tr,e,end,MASK_PLAYERSOLID);
    if (!tr.startsolid && !tr.allsolid) position(e,tr,ENTITYNUM_NONE);
}

static bool receive(const kjfp::State& state,const kjfp::Event& event,gentity_t* player,float units) {
    if (event.kind != kjfp::slam) return false;
    auto& v = victim;
    if (event.cast != state.cast || event.actor != state.player || event.area != state.area ||
        !slamheld242::row(state.castrow) || event.tier != marker(event.cast,state.castrow)) return true;
    if (event.phase == Start && !v.event.serial && !KJA_DominionCasterInterrupted(player,event.actor)) {
        unsigned generation = 0, slot = 0;
        auto* e = body(event.target,generation,slot);
        if (!e || e == player || !KJA_CompOpponents(player,e)) return true;
        kja_npc_attack grant{};
        const bool transform_only = KJA_NpcAttackInfo(e,grant) && grant.id == event.target &&
            grant.generation == generation && grant.owner_epoch && (grant.flags & KJA_NPC_G_TRANSFORM_ONLY);
        const bool no_knockback = (e->flags & FL_NO_KNOCKBACK) != 0;
        if (no_knockback && !transform_only) return true;
        const unsigned epoch = KJA_CombatHostEpoch();
        auto& channel = kjfp::channel();
        if (!epoch || !channel.lock()) return true;
        const auto* view = forcevisible139::view(false);
        const auto permit = view ? view->slots[event.serial%8].permit : forcevisible139::Permit{};
        const bool current = forcevisible139::matches(permit,*channel.p,event) &&
            kjfp::fresh(*channel.p) && permit.generation == generation && permit.epoch == epoch;
        const bool probe = current && view->slots[event.serial % 8].sample.stage == kja_slam270b_wire::probeEnabled;
        channel.unlock();
        if (!current) return true;
        vec3_t delta;
        VectorSubtract(e->currentOrigin,player->currentOrigin,delta);
        delta[2] = 0.f;
        const float gap = VectorLength(delta);
        if (!std::isfinite(gap)) return true;
        const bool airborne = e->client->ps.groundEntityNum==ENTITYNUM_NONE;
        bool ground_only = no_knockback;
        if (airborne && !ground_only &&
            !KJA_JetstateBeginControl(e,player,KJA_JetControl::Slam,event.serial)) {
            if (!transform_only) return true;
            ground_only = true;
        }
        if (ground_only && !supporting_floor(ground_probe(e,units))) {
            gi.Printf("DROIDSLAM50 peer_refused cast=%u target=%08x gen=%u reason=no_proxy_floor\n",
                unsigned(event.cast),unsigned(event.target),generation);
            return true;
        }
        v.event = event; v.generation = generation; v.slot = slot; v.epoch = epoch;
        v.owner = grant.owner_epoch; v.transform_only = transform_only; v.ground_only = ground_only;
        if (transform_only) gi.Printf("DROIDSLAM50 proxy_start cast=%u target=%08x gen=%u owner=%u ground_only=%d\n",
            unsigned(event.cast),unsigned(event.target),generation,v.owner,int(ground_only));
        v.entity = e->s.number; v.z = e->currentOrigin[2]; v.last = level.time;
        v.gap = std::clamp(gap,2.f*units,14.f*units);
        if (probe) {
            v.visual_probe = true;
            v.visual_probe_at = level.time;
            slam270b_post_clearance(state,slam270b_clearance(e,units));
        }
        slam349::observe(state,player,true);
        pose(state,e,LiftPose);
        gi.Printf("SLAMHELD242 steer cast=%u row=%u serial=%u caster=%08x target=%08x gen=%u host=%u\n",
            unsigned(event.cast),unsigned(state.castrow),unsigned(event.serial),unsigned(event.actor),
            unsigned(event.target),generation,epoch);
        return true;
    }
    if (!v.event.serial || int32_t(event.serial-v.event.serial) <= 0 ||
        v.event.cast != event.cast || v.event.target != event.target ||
        v.event.tier != event.tier) return true;
    if (event.phase == Cancel) {
        if (slam349::arm.cast == event.cast) slam349::arm.active=false;
        clear();
    }
    else if (event.phase == Release && !v.release) {
        v.release = true;
        pose(state,live_body(player),DropPose);
    } else if (event.phase == Impact && v.contact && !v.impact) {
        v.impact = true;
        if (trial_art()) ground_ring(v.feet,2.f*units);
        G_PlayEffect("kja/force/slam",v.feet,v.normal);
        if (v.transform_only) {
            // The proxy's skeleton has no authority over the rendered body.
            // Native K2 effects drive held/AI state, and DROID01 owns the clip.
            if (auto* e = live_body(player)) KJA_JetstateEndControl(e,KJA_JetControl::Slam,v.event.serial,true);
            clear();
        } else if (auto* e = live_body(player)) {
            down(e,player,false);
            pose(state,e,DownPose);
            KJA_JetstateEndControl(e,KJA_JetControl::Slam,v.event.serial,true);
        } else clear();
    }
    return true;
}
}

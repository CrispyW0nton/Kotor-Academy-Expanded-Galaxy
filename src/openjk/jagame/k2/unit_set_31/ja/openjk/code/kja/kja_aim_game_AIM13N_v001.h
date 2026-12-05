// GPL-2.0-only. AIM13N v001 (Claude 2026-11-14, LANES13N/AIM13N): third-person blaster fire goes from the muzzle to the point
// under the crosshair. Director (Nov 14, after 13m): "in third person the blaster fire doesn't feel like it is aiming well, it
// should aim to the crosshair, and we need to establish a good crosshair".
//
// Why (13m, measured): the third-person picture is JA's chase camera exported to K2 (KJA_PublishView: cam_pos_k2 / cam_forward =
// cg.refdef; CAM03 never rendered in 13m because this JA build has no CAM03 JA block). Its screen centre looks through a point
// 22 units above the eye (cg_thirdPersonVertOffset) or, in combat, 31 cm beside it (CAM02 shoulder), from 115 units behind. FireWeapon
// fired the player along ps.viewangles from the muzzle (g_weapon.cpp: AngleVectors(ps.viewangles) + CalcMuzzlePoint), a line
// parallel to that camera ray and offset by the boom, so bolts landed below / beside the screen centre (427 player shots, 27 K2
// contacts, 4 hits in the 13m session log).
//
// v001: the camera JA publishes is recorded every KJA_PublishView. A player shot in third person (gun weapons only) traces that
// camera's forward ray, starting at the muzzle's depth so nothing between the camera and the player can become the aim point,
// and turns forwardVec toward the hit point (KJA_Aim13nFire, called from FireWeapon before the HEAT01 / Rapid spread, which stays).
// Refused (JA's own direction kept, reason logged on change): bridge off or old, no fresh third-person Live view, a start in solid,
// a point nearer than aim13n_min_m, behind the muzzle, or more than aim13n_max_deg away. The same ray is traced once per published
// frame for the crosshair state and the visible bolt (JA block of protocol/kja_aim_AIM13N_v001.h). K2 still rolls every contact;
// damage, cadence, spread, ammo, heat and first person are untouched. Included by kja_game.cpp after kja_fp_eye_FPV05_v001.h.
#include "protocol/kja_aim_AIM13N_v001.h"

namespace kja_aim13n_game {
static kja_aim13n::Channel channel;
static kja_aim13n_k2 k2{};
static bool k2Fresh = false;
struct View { bool valid = false; vec3_t cam = {0, 0, 0}, fwd = {1, 0, 0}; int time = -100000; uint32_t frame = 0; };
static View view;
static uint32_t aimed = 0, refused = 0, lastRefusal = 0, lastDegX100 = 0, loggedResult = 0xffffffffu, viewLogged = 0xffffffffu;
static const float kRayUnits = 8192.f;

static float Upm() { return mapping.data && mapping.data->units_per_metre > 1.f ? mapping.data->units_per_metre : KJA_DEFAULT_UNITS_PER_METRE; }
static void ReadK2() {
    k2Fresh = false;
    if (!mapping.data || !channel.open(false, GetTickCount64())) return;
    kja_aim13n_k2 b{};
    if (!channel.read_k2(b) || !kja_aim13n::fresh(b.qpc, kja_aim13n::qpc_now(), kja_aim13n::qpc_freq())) return;
    k2 = b; k2Fresh = (b.flags & KJA_AIM13N_K2_ON) != 0;
}
static bool Gun(int w) {
    return w == WP_BLASTER_PISTOL || w == WP_BLASTER || w == WP_DISRUPTOR || w == WP_BOWCASTER || w == WP_REPEATER || w == WP_DEMP2
        || w == WP_FLECHETTE || w == WP_ROCKET_LAUNCHER || w == WP_CONCUSSION || w == WP_BRYAR_PISTOL || w == WP_TUSKEN_RIFLE;
}
// The crosshair ray of the recorded camera, from the depth of `from` (the muzzle or the eye) out to kRayUnits.
static bool RayPoint(const vec3_t from, vec3_t point, trace_t& tr) {
    vec3_t d, start, end;
    VectorSubtract(from, view.cam, d);
    float s0 = DotProduct(d, view.fwd); if (s0 < 0.f) s0 = 0.f;
    VectorMA(view.cam, s0, view.fwd, start); VectorMA(start, kRayUnits, view.fwd, end);
    gi.trace(&tr, start, NULL, NULL, end, 0, MASK_SHOT, G2_NOCOLLIDE, 0);
    if (tr.startsolid || tr.allsolid) return false;
    VectorCopy(tr.endpos, point);
    return true;
}
static uint32_t logLines = 0;
static void Log(uint32_t result, float deg, float dist_m, int weapon) {
    if (result == loggedResult || !(k2.flags & KJA_AIM13N_K2_LOG)) return;
    loggedResult = result;
    if (++logLines > 48 && (aimed + refused) % 200u) return;   // on change only; a long fight keeps one line per 200 shots
    gi.Printf("AIM13N fire result=%s weapon=%d deg=%.1f dist_m=%.1f aimed=%u refused=%u (third-person muzzle -> crosshair point)\n",
        result ? kja_aim13n_refusal_name(result) : "aimed", weapon, deg, dist_m, aimed, refused);
}
}  // namespace kja_aim13n_game

// CLOSEAIM53 (Dec 4 2026, director in the K1 Taris duel: "It was really hard to hit an enemy up close using a melee weapon on you
// when using a blaster"). His log: at melee range AIM13N refused the re-aim 61 times (too_close / start_solid / angle), so those
// shots kept ps.viewangles, the camera-pitched line from the muzzle into the floor (36 coarse contacts on the dueler, 5 confirmed
// on his mesh, 215 of 241 bolts on stone). A refused shot now goes from the muzzle to the chest of the living hostile nearest to
// the crosshair ray: within kCloseM of the muzzle, within 20 deg of that ray seen from the camera, in front of the shooter, no
// world between. Otherwise JA's own direction stays, as before. Damage, cadence, spread, heat and first person are untouched.
namespace kja_aim13n_game {
static const float kCloseM = 3.0f, kCloseCos = 0.9397f;   // 3 m; cos 20 deg
static uint32_t closeAimed = 0, closeNone = 0;
static int closeLogAt = -100000;
static int CloseTarget(const gentity_t* self, const vec3_t muzzle, const vec3_t facing, vec3_t chest, float& cone, const char*& why) {
    static const char* names[] = {"no_hostile_near", "outside_cone", "behind_shooter", "world_between"};
    const float maxU = kCloseM * Upm(); float best = kCloseCos; int who = -1, rank = 0;
    for (int i = 1; i < globals.num_entities && i < ENTITYNUM_WORLD; ++i) {
        const gentity_t* h = &g_entities[i];
        if (!h->inuse || !h->client || h->health <= 0 || !h->takedamage || h == self) continue;
        if (!(h->client->playerTeam == TEAM_ENEMY || h->client->enemyTeam == TEAM_PLAYER || h->enemy == self)) continue;
        vec3_t c, m, v;
        c[0] = h->currentOrigin[0] + .5f * (h->mins[0] + h->maxs[0]);
        c[1] = h->currentOrigin[1] + .5f * (h->mins[1] + h->maxs[1]);
        c[2] = h->currentOrigin[2] + h->mins[2] + .6f * (h->maxs[2] - h->mins[2]);
        VectorSubtract(c, muzzle, m);
        const float dm = VectorNormalize(m);
        if (dm > maxU) continue;
        if (rank < 1) rank = 1;
        VectorSubtract(c, view.cam, v);
        if (VectorNormalize(v) < 1.f) continue;
        const float d = DotProduct(v, view.fwd);
        if (d <= best) continue;
        if (dm < 1.f || DotProduct(m, facing) <= 0.f) { if (rank < 2) rank = 2; continue; }
        trace_t tr;
        gi.trace(&tr, muzzle, NULL, NULL, c, self->s.number, MASK_SOLID, G2_NOCOLLIDE, 0);
        if (tr.startsolid || tr.allsolid || tr.fraction < 1.f) { rank = 3; continue; }
        best = d; who = i; VectorCopy(c, chest);
    }
    why = names[rank];
    if (who >= 0) cone = float(acos(best > 1.f ? 1.f : best) * 180.0 / M_PI);
    return who;
}
}  // namespace kja_aim13n_game

// KJA_PublishView, after CAM01 / FPV05 / CAM02 settled the packet: record the camera K2 is about to render and trace its centre.
static void KJA_Aim13nView(const kja_ja_block& out) {
    using namespace kja_aim13n_game;
    ReadK2();
    const gentity_t* self = &g_entities[0];
    const float upm = Upm();
    uint32_t why = 0;
    if (!k2Fresh) why = 1;
    else if (k2.flags & KJA_AIM13N_K2_CAM03) why = 2;
    else if (!(out.flags & KJA_JA_THIRD_PERSON) || cg.zoomMode) why = 3;
    else if (!(out.fov_x_deg > 0.f)) why = 4;
    else if (!self->client || self->health <= 0 || !live || frozen || follow || input.player_owner != KJA_OWNER_JA
             || input.combat_mode != KJA_COMBAT_ACTION || kja_script_blocked(&input)) why = 5;
    view.valid = why == 0;
    if (view.valid) {
        view.cam[0] = out.cam_pos_k2.x * upm; view.cam[1] = out.cam_pos_k2.y * upm; view.cam[2] = out.cam_pos_k2.z * upm;
        view.fwd[0] = out.cam_forward.x; view.fwd[1] = out.cam_forward.y; view.fwd[2] = out.cam_forward.z;
        if (VectorNormalize(view.fwd) < .5f) view.valid = false, why = 4;
        view.time = level.time; view.frame = out.frame;
    }
    if (k2Fresh && why != viewLogged && (k2.flags & KJA_AIM13N_K2_LOG)) {
        static const char* names[] = {"live_3p", "no_bridge", "cam03_renders", "first_person_or_zoom", "no_camera", "not_live"};
        gi.Printf("AIM13N view %s\n", names[why < 6 ? why : 0]);
        viewLogged = why;
    }
    if (!channel.data || !k2Fresh) return;
    kja_aim13n_ja b{};
    b.ja_frame = out.frame; b.qpc = kja_aim13n::qpc_now();
    b.aimed = aimed; b.refused = refused; b.last_refusal = lastRefusal; b.last_deg_x100 = lastDegX100;
    b.cam_k2[0] = out.cam_pos_k2.x; b.cam_k2[1] = out.cam_pos_k2.y; b.cam_k2[2] = out.cam_pos_k2.z;
    if (view.valid && (k2.flags & KJA_AIM13N_K2_PROBE)) {
        vec3_t eye, p; trace_t tr;
        VectorCopy(self->client->ps.origin, eye); eye[2] += self->client->ps.viewheight;
        if (RayPoint(eye, p, tr)) {
            b.flags = KJA_AIM13N_JA_VALID;
            vec3_t d; VectorSubtract(p, eye, d);
            b.dist_m = VectorLength(d) / upm;
            b.point_k2[0] = p[0] / upm; b.point_k2[1] = p[1] / upm; b.point_k2[2] = p[2] / upm;
            if (tr.fraction < 1.f) {
                b.flags |= KJA_AIM13N_JA_HIT;
                if (std::isfinite(k2.range_m) && b.dist_m <= k2.range_m) b.flags |= KJA_AIM13N_JA_IN_RANGE;
                const int n = tr.entityNum;
                if (n >= 0 && n < ENTITYNUM_WORLD && n != 0) {
                    const gentity_t* h = &g_entities[n];
                    if (h->inuse && h->client && h->health > 0) {
                        b.flags |= KJA_AIM13N_JA_NPC;
                        if (h->client->playerTeam == TEAM_ENEMY || h->client->enemyTeam == TEAM_PLAYER) b.flags |= KJA_AIM13N_JA_HOSTILE;
                    }
                }
            }
        }
    }
    channel.write_ja(b);
}

// FireWeapon (g_weapon.cpp), after CalcMuzzlePoint and before the HEAT01 / Rapid spread: the player's third-person shot goes from
// the muzzle to the point under the crosshair. muzzle stays; forwardVec / vrightVec / up are rebuilt around the new direction.
void KJA_Aim13nFire(gentity_t* ent, vec3_t muzzlePoint, vec3_t fwd, vec3_t right, vec3_t upv) {
    using namespace kja_aim13n_game;
    if (!ent || ent->s.number != 0 || !ent->client || !KJA_GameEnabled()) return;
    if (!k2Fresh || !(k2.flags & KJA_AIM13N_K2_FIRE)) return;   // bridge off / old / aim13n_fire=0: v029 behaviour, nothing counted
    uint32_t why = KJA_AIM13N_R_NONE; float deg = 0.f, dist_m = 0.f;
    const float upm = Upm();
    vec3_t p, dir;
    trace_t tr;
    if (!Gun(ent->s.weapon)) why = KJA_AIM13N_R_WEAPON;
    else if (!view.valid) why = KJA_AIM13N_R_NO_VIEW;
    else if (level.time < view.time || level.time - view.time > 200) why = KJA_AIM13N_R_STALE;
    else if (!RayPoint(muzzlePoint, p, tr)) why = KJA_AIM13N_R_SOLID;
    else {
        VectorSubtract(p, muzzlePoint, dir);
        const float len = VectorNormalize(dir);
        dist_m = len / upm;
        const float minU = (std::isfinite(k2.min_m) ? k2.min_m : .7f) * upm;
        const float maxDeg = std::isfinite(k2.max_deg) && k2.max_deg > 0.f ? k2.max_deg : 35.f;
        vec3_t f; VectorCopy(fwd, f); VectorNormalize(f);
        const float dot = DotProduct(dir, f);
        deg = dot >= 1.f ? 0.f : float(acos(dot < -1.f ? -1.f : dot) * 180.0 / M_PI);
        if (len < minU) why = KJA_AIM13N_R_CLOSE;
        else if (dot <= 0.f) why = KJA_AIM13N_R_BEHIND;
        else if (deg > maxDeg) why = KJA_AIM13N_R_ANGLE;
    }
    if (why == KJA_AIM13N_R_SOLID || why == KJA_AIM13N_R_CLOSE || why == KJA_AIM13N_R_BEHIND || why == KJA_AIM13N_R_ANGLE) {
        // CLOSEAIM53: a refused third-person shot at close range goes to the nearest hostile's chest instead of the floor.
        vec3_t f, chest; VectorCopy(fwd, f); VectorNormalize(f);
        float cone = 0.f; const char* skip = "no_hostile_near";
        const int who = CloseTarget(ent, muzzlePoint, f, chest, cone, skip);
        const bool logNow = level.time - closeLogAt >= 500 || level.time < closeLogAt;
        if (who >= 0) {
            VectorSubtract(chest, muzzlePoint, dir);
            const float len = VectorNormalize(dir);
            const float dot = DotProduct(dir, f);
            const float turn = dot >= 1.f ? 0.f : float(acos(dot < -1.f ? -1.f : dot) * 180.0 / M_PI);
            vec3_t a; vectoangles(dir, a); AngleVectors(a, fwd, right, upv);
            VectorCopy(dir, fwd);
            ++aimed; ++closeAimed; lastDegX100 = uint32_t(turn * 100.f + .5f);
            if (logNow) {
                closeLogAt = level.time;
                gi.Printf("CLOSEAIM53 aimed refusal=%s target=%d dist_m=%.2f cone_deg=%.1f turn_deg=%.1f close_aimed=%u none=%u\n",
                    kja_aim13n_refusal_name(why), who, len / upm, cone, turn, closeAimed, closeNone);
            }
            return;
        }
        ++closeNone;
        if (logNow) {
            closeLogAt = level.time;
            gi.Printf("CLOSEAIM53 none refusal=%s why=%s close_aimed=%u none=%u (JA's own direction kept)\n",
                kja_aim13n_refusal_name(why), skip, closeAimed, closeNone);
        }
    }
    if (why) { ++refused; lastRefusal = why; Log(why, deg, dist_m, ent->s.weapon); return; }
    vec3_t a; vectoangles(dir, a); AngleVectors(a, fwd, right, upv);
    VectorCopy(dir, fwd);
    ++aimed; lastDegX100 = uint32_t(deg * 100.f + .5f);
    Log(KJA_AIM13N_R_NONE, deg, dist_m, ent->s.weapon);
}

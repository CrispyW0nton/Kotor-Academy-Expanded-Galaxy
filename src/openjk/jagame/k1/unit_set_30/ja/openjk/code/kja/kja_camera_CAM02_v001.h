#include <charconv>
// GPL-2.0-only. CAM02 v001 (seventeenth round item 3, Claude 2026-10-07): third-person combat camera.
// Included by kja_game.cpp right BEFORE kja_camera_CAM01_v001.h (CAM01's creature-proxy sweep reads the CAM02 caps), after
// its mapping/input state. Hooks are called from cgame/cg_view.cpp (KJA_BRIDGE): KJA_Cam02Frame at the top of
// CG_OffsetThirdPersonView, KJA_Cam02Pivot in CG_CalcIdealThirdPersonViewTarget, KJA_Cam02Range in
// CG_CalcIdealThirdPersonViewLocation, KJA_Cam02TargetDamp / KJA_Cam02CameraDamp in the two damping functions.
// KJA_PublishView calls KJA_Cam02Observe after CAM01's export (statistics for the live log only).
//
// Gate: [kja] cam02=1 in the K2 bridge INI (kja_bridge.ini beside the kja_modules.ini JA already reads; JA cvar
// kja_cam02_ini overrides the path). Every key can be overridden live by a JA cvar of the same name with a "kja_" prefix
// (e.g. "set kja_cam02_combat_range_cm 230; set kja_cam02_reload 1"). cam02=0 or no INI: every hook returns the stock value
// (the v003 camera, byte for byte); cam02_log=2 still logs the statistics (observe-only A/B).
// Acts only while JA owns the player (live, Action mode, no script hold, not following), in third person, not as a droid.
#include "../../../../protocol/kja_camera_core_CAM02_v001.h"

namespace kja_cam02_ja {
static kja_cam02::Config cfg;
static bool loaded = false;
static int logMode = 1, statusMs = 5000, lastReload = 0;
static float logAspect = 16.f / 9.f;
static char iniUsed[MAX_OSPATH] = "";
static kja_cam02::Blend blend;
static kja_cam02::Smooth vertS, rangeS;
static bool active = false, engagedLast = false;
static float c = 0.f, vertEff = 0.f, rangeEff = 0.f, headroomU = 0.f, pitch = 0.f, exploreRange = 0.f;
static kja_cam02::Profile prof{};
static bool dropped = false, shortened = false;
static int lastTime = 0, statusAt = 0, engagedAt = 0;
static const char* reasonLast = "none";
struct Stats {
    uint32_t frames, combat, drop, shorter, proxy, headOut, pelvisOut;
    float pitchSum, camH, camHMax, dist, distMin, headDeg, ceilMin;
};
static Stats st{};

static bool IniPath(char* out, size_t n) {
    char p[MAX_OSPATH];
    gi.Cvar_VariableStringBuffer("kja_cam02_ini", p, sizeof(p));
    if (p[0]) { Q_strncpyz(out, p, int(n)); return true; }
    gi.Cvar_VariableStringBuffer("kja_modules_ini", p, sizeof(p));
    if (!p[0]) return false;
    char* a = strrchr(p, '\\'); char* b = strrchr(p, '/'); if (b > a) a = b;
    if (!a) return false;
    a[1] = 0;
    Com_sprintf(out, int(n), "%skja_bridge.ini", p);
    return true;
}
// INI key (scaled), overridden by a non-empty JA cvar "kja_<key>"; absent = def (already in final units).
static float Key(const char* ini, const char* name, float def, float scale) {
    char cv[96], buf[64];
    Com_sprintf(cv, sizeof(cv), "kja_%s", name);
    gi.Cvar_VariableStringBuffer(cv, buf, sizeof(buf));
    if (!buf[0] && ini && ini[0]) GetPrivateProfileStringA("kja", name, "", buf, sizeof(buf), ini);
    if (!buf[0]) return def;
    const char* first=buf;
    while (*first==' ' || (*first>='\t' && *first<='\r')) ++first;
    if (*first=='+') { ++first; if (*first=='-' || *first=='+') return def; }
    float v=0.f;
    const auto parsed=std::from_chars(first,first+strlen(first),v,std::chars_format::general);
    if (parsed.ec!=std::errc{} || *parsed.ptr=='e' || *parsed.ptr=='E') return def;
    return std::isfinite(v) ? v * scale : def;
}
// An INI may appear after the first JA frame. Probe no more than once per
// two seconds while on defaults. Preserve explicit engine cvar overrides.
static bool readable_profile(const char* file) {
    char keys[16]{};
    if (!file || !*file) return false;
    const DWORD attributes=GetFileAttributesA(file);
    return attributes!=INVALID_FILE_ATTRIBUTES && !(attributes&FILE_ATTRIBUTE_DIRECTORY) &&
           GetPrivateProfileStringA("kja",nullptr,"",keys,sizeof(keys),file)>0;
}
static bool profile_arrived(ULONGLONG& next) {
    if(!next || GetTickCount64()<next)return false;
    next=GetTickCount64()+2000;
    char file[MAX_OSPATH]{};
    return IniPath(file,sizeof(file)) && readable_profile(file);
}
static ULONGLONG next_profile=0;
static void Load() {
    char ini[MAX_OSPATH] = "";
    const bool have = IniPath(ini, sizeof(ini)) && readable_profile(ini);
    next_profile=have?0:GetTickCount64()+2000;
    const char* p = have ? ini : nullptr;
    const kja_cam02::Config d;
    const float cmU = 36.f / 100.f;  // centimetres -> JA units (36 u per metre)
    kja_cam02::Config k;
    k.enabled = Key(p, "cam02", 0.f, 1.f) != 0.f;
    k.combat.range_u = Key(p, "cam02_combat_range_cm", d.combat.range_u, cmU);
    k.combat.vert_u = Key(p, "cam02_combat_vert_cm", d.combat.vert_u, cmU);
    k.combat.side_u = Key(p, "cam02_combat_side_cm", d.combat.side_u, cmU);
    k.combat.cam_damp = Key(p, "cam02_cam_damp", d.combat.cam_damp, .001f);
    k.combat.target_damp = Key(p, "cam02_target_damp", d.combat.target_damp, .001f);
    k.vert_min_u = Key(p, "cam02_vert_min_cm", d.vert_min_u, cmU);
    k.explore_vert_min_u = Key(p, "cam02_explore_vert_min_cm", d.explore_vert_min_u, cmU);
    k.max_cam_h_u = Key(p, "cam02_max_cam_height_cm", d.max_cam_h_u, cmU);
    k.min_range_u = Key(p, "cam02_min_range_cm", d.min_range_u, cmU);
    k.margin_u = Key(p, "cam02_ceiling_margin_cm", d.margin_u, cmU);
    k.blend_in_s = Key(p, "cam02_blend_in_ms", d.blend_in_s, .001f);
    k.blend_out_s = Key(p, "cam02_blend_out_ms", d.blend_out_s, .001f);
    k.hold_s = Key(p, "cam02_hold_ms", d.hold_s, .001f);
    k.engage_m = Key(p, "cam02_engage_m", d.engage_m, 1.f);
    k.proxy_r_m = Key(p, "cam02_proxy_r_cm", d.proxy_r_m, .01f);
    k.proxy_h_m = Key(p, "cam02_proxy_h_cm", d.proxy_h_m, .01f);
    cfg = kja_cam02::sanitize(k);
    logMode = int(Key(p, "cam02_log", 1.f, 1.f));
    statusMs = std::max(1000, int(Key(p, "cam02_status_ms", 5000.f, 1.f)));
    logAspect = kja_cam02::clampf(Key(p, "cam02_log_aspect_x100", 16.f / 9.f, .01f), .5f, 4.f);  // default in final units (K2 viewport 16:9, FPV05 written_v)
    Q_strncpyz(iniUsed, have ? ini : "-", sizeof(iniUsed));
    loaded = true;
    if (logMode)
        gi.Printf("CAM02 config v001 enabled=%d ini=%s combat_range=%.2fm combat_vert=%.2fm side=%.2fm vert_min=%.2fm "
                  "explore_vert_min=%.2fm max_cam_h=%.2fm min_range=%.2fm margin=%.2fm cam_damp=%.3f target_damp=%.3f blend_in_ms=%d "
                  "blend_out_ms=%d hold_ms=%d engage=%.1fm proxy=%.2fx%.2fm log=%d\n",
                  int(cfg.enabled), iniUsed, cfg.combat.range_u / 36.f, cfg.combat.vert_u / 36.f, cfg.combat.side_u / 36.f,
                  cfg.vert_min_u / 36.f, cfg.explore_vert_min_u / 36.f, cfg.max_cam_h_u / 36.f, cfg.min_range_u / 36.f,
                  cfg.margin_u / 36.f, cfg.combat.cam_damp, cfg.combat.target_damp, int(cfg.blend_in_s * 1000.f + .5f),
                  int(cfg.blend_out_s * 1000.f + .5f), int(cfg.hold_s * 1000.f + .5f), cfg.engage_m, cfg.proxy_r_m, cfg.proxy_h_m, logMode);
}
static bool Owns() {
    return mapping.data && live && !follow && !frozen && kja::fresh(input) && input.player_owner == KJA_OWNER_JA
        && input.combat_mode == KJA_COMBAT_ACTION && !kja_script_blocked(&input) && !kja_droid_ja::active
        && cg.renderingThirdPerson && g_entities[0].client && g_entities[0].inuse;
}
// Combat signals: K2's own combat flag, a live hostile JA NPC within engage_m, or the player swinging/firing.
static const char* Engaged() {
    if (input.flags & KJA_K2_IN_COMBAT) return "k2";
    const gentity_t* self = &g_entities[0];
    const float r = cfg.engage_m * mapping.data->units_per_metre, r2 = r * r;
    for (int i = 1; i < ENTITYNUM_WORLD; ++i) {
        const gentity_t* e = &g_entities[i];
        if (!e->inuse || !e->client || e->health <= 0 || e->client->playerTeam != TEAM_ENEMY) continue;
        vec3_t d; VectorSubtract(e->currentOrigin, self->currentOrigin, d);
        if (DotProduct(d, d) < r2) return "ja_hostile";
    }
    const auto& ps = self->client->ps;
    if (ps.weaponTime > 0 && (self->client->usercmd.buttons & (BUTTON_ATTACK | BUTTON_ALT_ATTACK))) return "attack";
    return nullptr;
}
static void Status(bool force) {
    if (!logMode || !st.frames || (!force && cg.time - statusAt < statusMs && cg.time >= statusAt)) return;
    const float n = float(st.frames);
    gi.Printf("CAM02 status enabled=%d frames=%u combat_frames=%u c=%.2f pitch_avg=%.1f cam_h_avg=%.2fm cam_h_max=%.2fm "
              "dist_avg=%.2fm dist_min=%.2fm head_deg_avg=%.1f head_out=%u pelvis_out=%u pivot_drop=%u boom_short=%u "
              "ceiling_min=%.2fm proxy_limited=%u range=%.2fm vert=%.2fm camfix13p_actor_pullins_skipped=%u camfix13p_collisions=%u camfix13p_height_caps=%u\n",
              int(cfg.enabled), st.frames, st.combat, c, st.pitchSum / n, st.camH / n, st.camHMax, st.dist / n, st.distMin,
              st.headDeg / n, st.headOut, st.pelvisOut, st.drop, st.shorter, st.ceilMin < 1e8f ? st.ceilMin : -1.f, st.proxy,
              rangeEff / 36.f, vertEff / 36.f,camfix13p_ja::actorSkips,camfix13p_ja::worldHits,camfix13p_ja::capped);
    camfix13p_ja::actorSkips=camfix13p_ja::worldHits=camfix13p_ja::capped=0;
    st = Stats{}; st.distMin = st.ceilMin = 1e9f; statusAt = cg.time;
}
}  // namespace kja_cam02_ja

// Top of CG_OffsetThirdPersonView: decide whether CAM02 acts this frame and solve the boom.
void KJA_Cam02Frame() {
    using namespace kja_cam02_ja;
    const int reload = gi.cvar("kja_cam02_reload", "0", 0)->integer;
    if (!loaded || reload != lastReload || cg.time < lastTime || profile_arrived(next_profile)) { lastReload = reload; Load(); }
    const float dt = (cg.time - lastTime) * .001f;
    const bool disc = lastTime == 0 || dt < 0.f || dt > .25f;
    lastTime = cg.time;
    active = cfg.enabled && Owns();
    kja_duelcam13o::Frame(cg.time, active); // DUELCAM13O v001: duel state + the distance setting (off whenever CAM02 does not own the frame)
    if (!active) {
        if (c > 0.f && logMode) gi.Printf("CAM02 combat off reason=released c=%.2f\n", c);
        blend.reset(); vertS.reset(); rangeS.reset(); c = 0.f; engagedLast = false;
        return;
    }
    const char* why = Engaged();
    if (why && !engagedLast && logMode) { gi.Printf("CAM02 combat on reason=%s c=%.2f\n", why, c); engagedAt = cg.time; }
    if (!why && engagedLast && logMode) gi.Printf("CAM02 combat signal off after_ms=%d (hold %d ms, then blend out)\n", cg.time - engagedAt,
                                                   int(cfg.hold_s * 1000.f + .5f));
    engagedLast = why != nullptr; if (why) reasonLast = why;
    c = blend.step(why != nullptr, disc ? 0.f : dt, cfg);
    const kja_cam02::Profile explore{kja_duelcam13o::ExploreRange(cg_thirdPersonRange.value), kja_duelcam13o::ExploreVert(cg_thirdPersonVertOffset.value), 0.f, // DUELCAM13O: distance/height setting
                                     cg_thirdPersonCameraDamp.value, cg_thirdPersonTargetDamp.value};
    exploreRange = explore.range_u;
    prof = kja_cam02::mix(explore, cfg.combat, c);
    kja_duelcam13o::Adjust(prof.range_u, prof.vert_u, explore.range_u, cfg.combat.range_u, c); // DUELCAM13O: combat floor + duel ease-out/lift
    // Headroom: how far the camera cube's centre can rise straight up from the eye (0 = open within reach).
    if(camfix13p_ja::Frame()){
        const float scale=mapping.data->units_per_metre;
        const float eyeAboveFeet=mapping.data->feet_offset_units+cg.predicted_player_state.viewheight;
        prof.vert_u=camfix13p_ja::Focus()*scale-eyeAboveFeet+kja_duelcam13o::w*kja_duelcam13o::liftU;
        prof.range_u=std::max(prof.range_u,explore.range_u); // no combat zoom, even at a downward pitch
        prof.side_u=0.f; // player-centered pivot in exploration and combat; no proximity-driven shift
    }
    mdcam13s1_ja::profile(prof.range_u,prof.vert_u,prof.side_u); // after CAMFIX player-centered profile; before every world trace
    const float reach = prof.range_u + std::max(0.f, prof.vert_u) + 8.f;
    vec3_t eye, top, lo = {-4, -4, -4}, hi = {4, 4, 4};
    VectorCopy(cg.refdef.vieworg, eye); eye[2] += cg.predicted_player_state.viewheight;
    VectorCopy(eye, top); top[2] += reach;
    trace_t tr; CG_CamFix13pTrace(&tr, eye, lo, hi, top, cg.predicted_player_state.clientNum, MASK_SOLID);
    headroomU = (tr.startsolid || tr.allsolid || tr.fraction >= 1.f) ? 0.f : tr.fraction * reach;
    pitch = kja_cam02::clampf(cg.refdefViewAngles[PITCH] + cg_thirdPersonPitchOffset.value, -89.f, 89.f);
    const float eyeAboveFeet = mapping.data->feet_offset_units + cg.predicted_player_state.viewheight;
    const float riseCap = cfg.max_cam_h_u > 0.f ? cfg.max_cam_h_u - eyeAboveFeet : 0.f;
    const float riseEff = kja_duelcam13o::RiseCap(riseCap > 0.f ? kja_cam02::lerp(reach, riseCap, c) : 0.f); // DUELCAM13O cap=0: only a measured ceiling shortens the boom
    const float vertMin = kja_cam02::lerp(std::min(explore.vert_u, cfg.explore_vert_min_u), cfg.vert_min_u, c);
    const float solvePitch=camfix13p_ja::Frame()?kja_camfix13p::pitch(pitch,eyeAboveFeet/mapping.data->units_per_metre,prof.vert_u/mapping.data->units_per_metre,prof.range_u/mapping.data->units_per_metre,camfix13p_ja::Height()):pitch;
    const auto b = kja_cam02::solve(prof.vert_u, prof.range_u, solvePitch, headroomU, camfix13p_ja::Frame()?0.f:riseEff, cfg.margin_u, vertMin, cfg.min_range_u);
    vertEff = vertS.step(b.vert_u, dt, cfg.drop_tau_s, cfg.rise_tau_s, disc);
    rangeEff = rangeS.step(b.range_u, dt, cfg.drop_tau_s, cfg.rise_tau_s, disc);
    dropped = b.pivot_dropped; shortened = b.boom_shortened;
}
// CG_CalcIdealThirdPersonViewTarget, normal branch, after the stock "+ cg_thirdPersonVertOffset": the solved pivot height
// and the combat shoulder offset (the stock eye->pivot trace that follows still clips it against walls/ceilings).
float KJA_CamFix13pPitch(float requested) {
    using namespace kja_cam02_ja;
    if(!active||!camfix13p_ja::Frame())return requested;
    const float scale=mapping.data->units_per_metre;
    const float eye=(mapping.data->feet_offset_units+cg.predicted_player_state.viewheight)/scale;
    const float result=kja_camfix13p::pitch(requested,eye,vertEff/scale,rangeEff/scale,camfix13p_ja::Height());
    if(result<requested-.001f)++camfix13p_ja::capped;
    return result;
}
void KJA_Cam02Pivot(const vec3_t focus, vec3_t target, const vec3_t angles) {
    using namespace kja_cam02_ja;
    if (!active) return;
    target[2] = focus[2] + vertEff;
    kja_duelcam13o::Pivot(target); // DUELCAM13O: duel pivot toward the pair midpoint (JA's eye->pivot world trace clips it)
    if (prof.side_u != 0.f) {
        vec3_t yaw = {0.f, angles[YAW], 0.f}, right;
        AngleVectors(yaw, nullptr, right, nullptr);
        VectorMA(target, prof.side_u, right, target);
    }
}
float KJA_Cam02Range(float stock) { return kja_cam02_ja::active ? kja_cam02_ja::rangeEff : stock; }
float KJA_Cam02TargetDamp(float stock) { return camfix13p_ja::Follow()?1.f:(kja_cam02_ja::active ? kja_cam02_ja::prof.target_damp : stock); }
// The stock camera damp factor (cvar, pitch and yaw-stiffness terms) with the combat floor applied: the share of the
// remaining looseness the combat profile removes. Equal profiles leave it untouched.
float KJA_Cam02CameraDamp(float stockFactor) {
    using namespace kja_cam02_ja;
    if(camfix13p_ja::Follow())return 1.f; // immediate mouse orbit and player follow; collision recovery alone is damped
    if (!active) return stockFactor;
    const float base = cg_thirdPersonCameraDamp.value;
    if (!(base < 1.f) || !(prof.cam_damp > base)) return stockFactor;
    const float extra = (prof.cam_damp - base) / (1.f - base);
    return stockFactor + (1.f - stockFactor) * kja_cam02::clampf(extra, 0.f, 1.f);
}
// CAM01 creature proxies (camera-only K2 boxes): capped while CAM02 acts.
void KJA_Cam02Proxy(float& radius_m, float& height_m) { kja_cam02::proxy_caps(radius_m, height_m, kja_cam02_ja::cfg, kja_cam02_ja::active); }
void KJA_Cam02ProxyLimited() { ++kja_cam02_ja::st.proxy; }
// After CAM01's export in KJA_PublishView: what the K2 render camera actually got, for the status line.
void KJA_Cam02Observe(const kja_ja_block& out) {
    using namespace kja_cam02_ja;
    if (!loaded || !logMode || (!cfg.enabled && logMode < 2)) return;
    if (!(cfg.enabled ? active : Owns()) || out.fov_x_deg <= 0.f) { Status(false); return; }
    const kja_cam02::V3 cam{out.cam_pos_k2.x, out.cam_pos_k2.y, out.cam_pos_k2.z}, feet{out.feet_k2.x, out.feet_k2.y, out.feet_k2.z};
    const kja_cam02::V3 fwd{out.cam_forward.x, out.cam_forward.y, out.cam_forward.z}, up{out.cam_up.x, out.cam_up.y, out.cam_up.z};
    auto deg = [&](float h) {  // vertical angle of a body point from the view axis (negative = below the centre)
        const kja_cam02::V3 v = kja_cam02::sub(kja_cam02::add(feet, {0.f, 0.f, h}), cam);
        return std::atan2(kja_cam02::dot(v, up), std::max(1e-4f, kja_cam02::dot(v, fwd))) * 180.f / kja_cam02::kPi;
    };
    const float vhalf = std::atan(std::tan(out.fov_x_deg * kja_cam02::kPi / 360.f) / logAspect) * 180.f / kja_cam02::kPi;
    const float h = cam.z - feet.z, dist = std::hypot(cam.x - feet.x, cam.y - feet.y), head = deg(1.75f), pelvis = deg(.95f);
    if (st.frames == 0) { st.distMin = st.ceilMin = 1e9f; if (!statusAt) statusAt = cg.time; }
    ++st.frames; if (c > .5f) ++st.combat;
    st.pitchSum += out.view_pitch_deg; st.camH += h; st.camHMax = std::max(st.camHMax, h);
    st.dist += dist; st.distMin = std::min(st.distMin, dist); st.headDeg += head;
    if (head < -vhalf) ++st.headOut;
    if (pelvis < -vhalf) ++st.pelvisOut;
    if (dropped) ++st.drop;
    if (shortened) ++st.shorter;
    if (headroomU > 0.f) st.ceilMin = std::min(st.ceilMin, (headroomU + 4.f + mapping.data->feet_offset_units
                                                  + cg.predicted_player_state.viewheight) / mapping.data->units_per_metre);
    Status(false);
}

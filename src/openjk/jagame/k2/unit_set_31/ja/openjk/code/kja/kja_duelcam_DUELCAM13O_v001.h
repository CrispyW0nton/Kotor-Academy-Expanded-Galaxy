// GPL-2.0-only. DUELCAM13O v001 (Claude 2026-11-15): the duel stays in view; a camera-distance setting.
// Included by kja_game.cpp right BEFORE kja_camera_CAM02_v001.h. Hooks: KJA_Cam02Frame (Frame, ExploreRange/ExploreVert, Adjust,
// RiseCap), KJA_Cam02Pivot (Pivot) and CAM01's CameraTraceCAM01 / CameraExportCAM01 (WorldOnly, ProxyPass, NoteSkip).
//
// Director (13n, Nov 15): "it seems like the camera is zooming in, if anything the camera should zoom out a bit ... bring our camera back
// a little bit and add some tuneable settings in the options menu to change the camera distance ... (Without making it so the camera goes
// outside the map in small areas)" and "the camera gets messed up during the duel sequence still ... we just need to be able to see it better".
// Measured in the 13n live log (152 five-second third-person combat windows, open arena, ceiling_min=-1 = no ceiling in reach):
//  - CAM02's combat profile shortens the boom from the 3.19 m exploration range to 2.56 m whenever an enemy is within 12 m;
//  - CAM02's combat height cap (2.75 m above the feet) then lowers the pivot (pivot_drop 29-36 % of frames) and shortens the boom further
//    while the player looks down (boom_short 17-18 % of frames, range down to 1.19 m; looking down 25 deg costs 0.14 m, 40 deg 0.97 m);
//  - CAM01 pulls the camera in for every actor between the eye and the camera (admitted creature/humanoid meshes, K2 creature proxy boxes
//    capped to 0.8 x 2.0 m, mesh eye repair / endpoint resolve): dist_min 0.00 m, CAMSTAB13N passes 6.8-7.5 one-frame pull-ins of
//    more than 20 cm per window straight through (video t=99.2-100.3 s: the opponent flips over the player and the camera drops to his feet).
// What this does (third person, JA-owned camera only; first person and the K2 camera are untouched; the bridge still writes no camera):
//  1. Distance: the exploration boom comes from kja_duelcam13o_dist_cm (default 350 = 3.50 m; 13n 3.19 m) plus kja_duelcam13o_height_cm on
//     the pivot; the combat boom never drops below combat_floor_pct of it (default 100: no zoom-in when a fight starts; 13n 80 %).
//  2. kja_duelcam13o_cap 0: the combat height cap no longer lowers the pivot or shortens the boom; only a measured ceiling does (CAM02's
//     own headroom trace), and every world check of JA's camera and CAM01 still runs: walls pull the camera in, the 8/s boom eases it out.
//  3. Duel exchange (DUELFX lock with the player as one side): the boom eases out by duel_out_cm and the pivot lifts duel_lift_cm, the pivot
//     slides duel_center_pct of the way toward the pair midpoint (at most 0.8 m, through JA's own eye->pivot world trace), eased in over
//     in_ms and back over out_ms (smoothstep, no snaps); mouse look stays live (the view angles are never written).
//  4. kja_duelcam13o_actors 1: during the exchange and its ease-back only world geometry clips the camera (no actor meshes, proxies,
//     mesh eye repair or endpoint resolve). 2: additionally K2 creature proxy boxes never pull the camera in during third-person combat.
// Switches: kja_duelcam13o 0 restores the 13n camera exactly. The bridge (DUELCAM13O, Gameplay options "Camera Distance") pushes
// kja_duelcam13o_dist_cm with "set" through the existing EXEC slot; the value is persisted in swkotor2.ini [Kotor Academy] CameraDistance.
bool KJA_DuelCam13oPair(int* opponent); // duelfx02_ja_v002.inl via kja_duelcam_query_DUELCAM13O_v001.inl (unit kja_combat_impl_CB01_v001.cpp)

namespace kja_duelcam13o {
static cvar_t *cvOn = nullptr, *cvDist, *cvHeight, *cvFloor, *cvCap, *cvDuel, *cvOut, *cvLift, *cvCenter, *cvIn, *cvOutMs, *cvActors, *cvLog;
static bool on = false, active = false, wasDuel = false, proxyLogged = false;
static int lastTime = 0, frameTime = -1, opponent = -1, duelStart = 0, sig = 0x7fffffff;
static float raw = 0.f, w = 0.f, lastC = 0.f, distU = 126.f, heightU = 0.f, floorPct = 100.f, outU = 18.f, liftU = 9.f, centerPct = 35.f,
             inS = .3f, outS = .7f, lastRange = 0.f, lastVert = 0.f;
static int cap = 0, duel = 1, actors = 1, logOn = 1;
static uint32_t worldFrames = 0, skips = 0;
static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static void Cvars() {
    if (cvOn) return;
    cvOn = gi.cvar("kja_duelcam13o", "1", 0);
    cvDist = gi.cvar("kja_duelcam13o_dist_cm", "350", CVAR_ARCHIVE);   // the player's setting (bridge menu pushes it)
    cvHeight = gi.cvar("kja_duelcam13o_height_cm", "0", CVAR_ARCHIVE);
    cvFloor = gi.cvar("kja_duelcam13o_combat_floor_pct", "100", 0);
    cvCap = gi.cvar("kja_duelcam13o_cap", "0", 0);
    cvDuel = gi.cvar("kja_duelcam13o_duel", "1", 0);
    cvOut = gi.cvar("kja_duelcam13o_duel_out_cm", "50", 0);
    cvLift = gi.cvar("kja_duelcam13o_duel_lift_cm", "25", 0);
    cvCenter = gi.cvar("kja_duelcam13o_duel_center_pct", "35", 0);
    cvIn = gi.cvar("kja_duelcam13o_in_ms", "300", 0);
    cvOutMs = gi.cvar("kja_duelcam13o_out_ms", "700", 0);
    cvActors = gi.cvar("kja_duelcam13o_actors", "1", 0);
    cvLog = gi.cvar("kja_duelcam13o_log", "1", 0);
}
// Every value clamped to a safe range; a non-finite value falls back to the default.
static float Num(cvar_t* c, float def, float lo, float hi) { const float v = c ? c->value : def; return std::isfinite(v) ? clampf(v, lo, hi) : def; }
static void Read() {
    Cvars();
    on = cvOn && cvOn->integer != 0;
    const float cmU = 36.f / 100.f;
    distU = Num(cvDist, 350.f, 150.f, 600.f) * cmU; heightU = Num(cvHeight, 0.f, -30.f, 60.f) * cmU;
    floorPct = Num(cvFloor, 100.f, 50.f, 150.f); cap = cvCap && cvCap->integer ? 1 : 0; duel = cvDuel && cvDuel->integer && mdcam13s1_ja::duel() ? 1 : 0;
    outU = Num(cvOut, 50.f, 0.f, 150.f) * cmU; liftU = Num(cvLift, 25.f, 0.f, 80.f) * cmU; centerPct = Num(cvCenter, 35.f, 0.f, 50.f);
    inS = Num(cvIn, 300.f, 0.f, 3000.f) * .001f; outS = Num(cvOutMs, 700.f, 0.f, 5000.f) * .001f;
    actors = int(Num(cvActors, 1.f, 0.f, 2.f)); logOn = cvLog ? cvLog->integer : 1;
    const float vals[13] = {float(on), float(cap), float(duel), float(actors), distU, heightU, floorPct, outU, liftU, centerPct, inS * 1000.f,
                            outS * 1000.f, 0.f};
    unsigned h = 2166136261u;  // FNV-1a over the rounded values: log on change only
    for (float v : vals) { h ^= unsigned(int(std::floor(v * 100.f + .5f))); h *= 16777619u; }
    const int s = int(h & 0x7ffffffe);
    if (s != sig) {
        gi.Printf("DUELCAM13O %s v001 enabled=%d dist_m=%.2f height_m=%.2f combat_floor_pct=%.0f cap=%d duel=%d out_m=%.2f lift_m=%.2f "
                  "center_pct=%.0f in_ms=%.0f out_ms=%.0f actors=%d (13n: explore 3.19 m, combat 2.56 m, height cap 2.75 m)\n",
                  sig == 0x7fffffff ? "config" : "setting", int(on), distU / 36.f, heightU / 36.f, floorPct, cap, duel, outU / 36.f,
                  liftU / 36.f, centerPct, inS * 1000.f, outS * 1000.f, actors);
        sig = s;
    }
}
// Top of KJA_Cam02Frame, after CAM02 decided whether it owns this frame (third person, JA-owned, Action mode, not a droid).
static void Frame(int now, bool owns) {
    Read();
    const float dt = (now - lastTime) * .001f;
    const bool disc = lastTime == 0 || dt < 0.f || dt > .25f;
    lastTime = now; frameTime = now; active = owns && on;
    int opp = -1;
    const bool inDuel = active && duel && KJA_DuelCam13oPair(&opp);
    if (!active) { raw = 0.f; w = 0.f; wasDuel = false; opponent = -1; return; }
    if (inDuel) opponent = opp;
    const float span = inDuel ? inS : outS;
    const float step = disc ? 0.f : (span > 1e-4f ? dt / span : 1.f);
    raw = clampf(raw + (inDuel ? step : -step), 0.f, 1.f);
    if (inDuel && !disc && span <= 1e-4f) raw = 1.f;
    w = raw * raw * (3.f - 2.f * raw);
    if (inDuel && !wasDuel) {
        duelStart = now; worldFrames = 0; skips = 0;
        if (logOn) gi.Printf("DUELCAM13O duel on opponent=%d range_target_m=%.2f lift_m=%.2f center_pct=%.0f world_only=%d\n", opp,
                             (lastRange > 0.f ? lastRange : distU) / 36.f + outU / 36.f, liftU / 36.f, centerPct, int(actors >= 1));
    }
    wasDuel = inDuel;
    if (!inDuel && raw <= 0.f && opponent >= 0) {
        if (logOn) gi.Printf("DUELCAM13O duel off after_ms=%d world_only_frames=%u actor_pullins_skipped=%u range_m=%.2f vert_m=%.2f\n",
                             now - duelStart, worldFrames, skips, lastRange / 36.f, lastVert / 36.f);
        opponent = -1;
    }
}
static float ExploreRange(float stock) { return on && active ? distU : stock; }
static float ExploreVert(float stock) { return on && active ? stock + heightU : stock; }
// After CAM02's mix(explore, combat, c): combat never closer than the floor; the duel eases out and lifts.
static void Adjust(float& range_u, float& vert_u, float explore_range_u, float combat_range_u, float c) {
    lastC = c;
    if (!on || !active) return;
    const float floorU = explore_range_u * floorPct * .01f;
    if (combat_range_u < floorU) range_u += (floorU - combat_range_u) * clampf(c, 0.f, 1.f);
    range_u += w * outU; vert_u += w * liftU;
    lastRange = range_u; lastVert = vert_u;
}
static float RiseCap(float rise) { return on && active && cap == 0 ? 0.f : rise; }
// KJA_Cam02Pivot, after the pivot height: slide toward the pair midpoint (horizontal, capped); JA's eye->pivot trace clips it.
static void Pivot(vec3_t target) {
    if(camfix13p_ja::Frame())return; // stable player pivot: nearby characters never displace it
    if (!on || !active || !duel || w <= 0.f || centerPct <= 0.f || opponent <= 0 || opponent >= ENTITYNUM_WORLD) return;
    const gentity_t* a = &g_entities[0]; const gentity_t* b = &g_entities[opponent];
    if (!a->inuse || !a->client || !b->inuse || !b->client) return;
    float dx = (b->currentOrigin[0] - a->currentOrigin[0]) * .5f, dy = (b->currentOrigin[1] - a->currentOrigin[1]) * .5f;
    const float k = w * centerPct * .01f, len = std::sqrt(dx * dx + dy * dy) * k, capU = 28.8f;  // 0.8 m
    if (!std::isfinite(len) || len < 1e-3f) return;
    const float s = len > capU ? capU / len : 1.f;
    target[0] += dx * k * s; target[1] += dy * k * s;
}
// CAM01: only world geometry may clip the camera this frame (duel exchange or its ease-back, third person, fresh this frame).
static bool WorldOnly() {
    static int counted = -1;
    const bool v = KJA_CamFix13pWorldOnly() || (on && active && actors >= 1 && w > 0.f && frameTime == cg.time && cg.renderingThirdPerson);
    if (v && counted != cg.time) { counted = cg.time; ++worldFrames; }
    return v;
}
static void NoteSkip() { ++skips; }
// CAM01 creature proxies (K2 boxes without a mesh): actors=2 lets them never pull the camera in during third-person combat.
static bool ProxyPass() {
    const bool v = on && active && actors >= 2 && lastC > 0.f && frameTime == cg.time && cg.renderingThirdPerson;
    if (v != proxyLogged) { proxyLogged = v; if (logOn) gi.Printf("DUELCAM13O proxy_pass=%d combat_c=%.2f\n", int(v), lastC); }
    return v;
}
}  // namespace kja_duelcam13o

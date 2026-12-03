/* CAM03 v003 JA view hold (Claude 2026-10-08, round 19 / c010 lane cam01). GPL-2.0-only.
 * Pure decisions used by the JA glue (ja/openjk/code/kja/kja_camera_CAM03_v003.h: FollowPlayer / KJA_ClientThink /
 * KJA_PrepareView / KJA_PublishView), by the bridge glue (k2/v004/camera_k2match_CAM03_v003.h: which aim the K2 camera
 * rule uses) and by the offline test (k2/v004/tests_CAM03_v003.cpp). No engine types, no min/max macros, no PITCH/YAW names.
 *
 * Why (CAM03 v002 verify, MEDIUM): v002 wrote K2's camera yaw/pitch INTO JA's view (FollowPlayer in third person and the
 * Live rising edge). JA's third-person body rule (cg_players.cpp CG_G2PlayerAngles -> CG_PlayerLegsYawFromMovement, always
 * face, legs within 60 deg of the view, turning up to 10 deg per frame) then turned the hidden body toward the camera, and
 * KJA_PublishView published that body (ps.legsYaw) to K2: the body turned at the follow-to-Live handoff, unlike v013.
 * LOW: on the PARTY02 hold path (follow=false + FollowPlayer) v002's publication restore was latched off.
 *
 * v003 rule: CAM03 never writes JA's view while it only wants the camera to match K2. JA's view, legs and every field of the
 * main view packet stay exactly v013's (FollowPlayer keeps v013's angles: pitch 0, K2 body yaw). The K2-matched camera aim
 * (v002's seeded view: K2's own camera yaw / elevation plus the mouse motion since) is the JA view plus a HOLD offset and is
 * sent to the bridge in the CAM03 JA block (KJA_CAM03_JA_AIM, two reserved words; ABI unchanged). The offset is folded into
 * JA's real view (one SetClientViewAngle) only when the player first acts in Live: a command with movement, a button other
 * than walk, or a generic command - right before that command runs, so the action goes where the camera looks (as in v002) -
 * or when the hold cannot stay hidden (first person, a JA special camera, the Classic cursor). From then on JA's own
 * third-person rule turns the body, which is what K2 does when the player starts moving with the camera turned.
 */
#ifndef KJA_CAMERA_HOLD_CAM03_V003_H
#define KJA_CAMERA_HOLD_CAM03_V003_H
#include <cmath>
#include <cstring>
#include "kja_camera_wire_CAM03_v001.h"

/* Additive JA-block flag (kja_camera_wire_CAM03_v001.h uses 1..32): reserved[0] = aim yaw (protocol radians, CCW from +X,
 * the kja_ja_block.view_yaw_k2 convention), reserved[1] = aim pitch (JA degrees, + down, the view_pitch_deg convention),
 * both as raw float bits. Older bridges ignore the reserved words (camera = JA's view = v013 view while the hold lasts);
 * older JA builds never set the flag (bridge = JA's view, v001/v002 behaviour). */
#define KJA_CAM03_JA_AIM 64u

namespace kja_cam03_hold {
/* JA's view-angle arithmetic (q_shared.h:613-614 ANGLE2SHORT / SHORT2ANGLE, as PM_UpdateViewAngles uses them). */
inline int to_short(float x) { return int(x * 65536 / 360) & 65535; }
inline float from_short(int t) { return float(short(t) * (360.0 / 65536)); }
/* PM_UpdateViewAngles (bg_pangles.cpp): the player's default pitch range is [-75, 75], applied in 16-bit units:
 * pitchClampMax = ANGLE2SHORT(75) = 13653 -> 74.998 deg. */
const float kJaPitchLimit = 13653.f * (360.f / 65536.f);

struct Hold {
    bool active = false;
    bool commanded = false;                   /* a JA command (PM_UpdateViewAngles) ran since the latch */
    float base_pitch = 0.f, base_yaw = 0.f;   /* JA's view when latched (FollowPlayer: v013's angles) */
    float aim_pitch0 = 0.f, aim_yaw0 = 0.f;   /* the K2 camera aim at that moment (JA pitch = -elevation) */
    int off_pitch = 0, off_yaw = 0;           /* aim - view in JA's 16-bit angle units (the difference of the two
                                                 delta_angles SetClientViewAngle would set); off_pitch shrinks at a limit */
};

struct Follow {
    bool seed_available;     /* fresh CAM03 K2 block with SEED + K2CAM_VALID and finite angles */
    bool third_person;       /* JA renders third person this frame (KJA: cg_thirdPerson && !zoom) */
    bool classic_cursor;     /* Classic cursor branch: JA keeps its own angles (v013) */
    float body_yaw_deg;      /* K2 body yaw (input.player_yaw_k2), JA degrees */
    float k2_cam_yaw_deg;    /* K2's own camera yaw, protocol convention (JA yaw) */
    float k2_cam_elev_deg;   /* K2's own camera elevation, + up */
    float view_pitch_deg;    /* JA's current view (Classic keeps it) */
    float view_yaw_deg;
};

inline void latch(Hold& h, float view_pitch, float view_yaw, float k2_yaw, float k2_elev) {
    h.active = true; h.commanded = false;
    h.base_pitch = view_pitch; h.base_yaw = view_yaw;
    h.aim_pitch0 = -k2_elev; h.aim_yaw0 = k2_yaw;
    h.off_pitch = (to_short(h.aim_pitch0) - to_short(view_pitch)) & 0xffff; h.off_yaw = (to_short(k2_yaw) - to_short(view_yaw)) & 0xffff;
}
inline void drop(Hold& h) { h.active = false; }
/* Every JA command that runs PM_UpdateViewAngles while the hold is active (KJA_ClientThink, not frozen). */
inline void on_command(Hold& h) { if (h.active) h.commanded = true; }

/* FollowPlayer view angles: ALWAYS v013's (Classic: JA's own angles; otherwise pitch 0, K2 body yaw). Third person with a
 * K2 camera latches the hold (returns true); first person / no K2 block drops it (v013 exactly, v002 P1 kept). The Classic
 * branch never latches; the glue folds an active hold before it reads JA's angles (fold_for_classic). */
inline bool follow_latch(Hold& h, const Follow& f, float& out_pitch, float& out_yaw) {
    if (f.classic_cursor) { out_pitch = f.view_pitch_deg; out_yaw = f.view_yaw_deg; return false; }   /* v013 */
    out_pitch = 0.f; out_yaw = f.body_yaw_deg;                                                          /* v013 */
    if (!f.third_person || !f.seed_available) { drop(h); return false; }
    latch(h, out_pitch, out_yaw, f.k2_cam_yaw_deg, f.k2_cam_elev_deg);
    return true;
}
/* Live rising edge (v002's edge_seed condition: third person, not Classic, a K2 camera, not within 100 ms of a follow
 * latch): latch the hold on JA's CURRENT view instead of writing K2's camera into it. */
inline bool edge_condition(bool live, bool live_was, int ms_since_follow_latch, bool seed_available, bool classic_cursor, bool third_person) {
    return live && !live_was && ms_since_follow_latch > 100 && seed_available && !classic_cursor && third_person;
}

/* The camera aim for this frame. Until a command runs, JA's view is still exactly the latched one and the aim is the
 * latched K2 camera bit for bit. After a command JA's view is SHORT2ANGLE(cmd + delta_angles); v002's seeded view was the
 * same with delta_angles larger by the latched offset, so the aim is SHORT2ANGLE(ANGLE2SHORT(view) + offset): v002's view,
 * bit for bit, for the same commands. Pitch is limited to [lo, hi] in 16-bit units exactly as PM_UpdateViewAngles clamps
 * (pitchClampMin/Max = ANGLE2SHORT(limit)); meeting a limit consumes the offset as PM consumes delta_angles, so reversing
 * the mouse moves the aim at once. Known limit (ASSUMED rare): while JA's own (v013) pitch sits at ITS +-75 limit the aim
 * cannot follow further mouse motion that way, until the hold ends. */
inline void aim(Hold& h, float view_pitch, float view_yaw, float lo, float hi, float& aim_pitch, float& aim_yaw) {
    if (!h.active) { aim_pitch = view_pitch; aim_yaw = view_yaw; return; }
    aim_yaw = !h.commanded && view_yaw == h.base_yaw ? h.aim_yaw0 : from_short(to_short(view_yaw) + h.off_yaw);
    const short smin = short(to_short(lo)), smax = short(to_short(hi));
    if (!h.commanded && view_pitch == h.base_pitch) {
        float p = h.aim_pitch0;
        if (p > hi || p < lo) { p = p > hi ? from_short(smax) : from_short(smin); h.off_pitch = (to_short(p) - to_short(view_pitch)) & 0xffff; h.base_pitch = NAN; }
        aim_pitch = p;
        return;
    }
    const int v = to_short(view_pitch);
    short t = short(v + h.off_pitch);
    if (t > smax) { t = smax; h.off_pitch = (smax - v) & 0xffff; h.base_pitch = NAN; }
    else if (t < smin) { t = smin; h.off_pitch = (smin - v) & 0xffff; h.base_pitch = NAN; }
    aim_pitch = from_short(t);
}
/* A Live command that ends the hold: movement, any button but walk, or a generic command (Force power, item, ...). */
inline bool input_folds(int forwardmove, int rightmove, int upmove, unsigned buttons, unsigned walking_bit, int generic_cmd) {
    return forwardmove != 0 || rightmove != 0 || upmove != 0 || (buttons & ~walking_bit) != 0 || generic_cmd != 0;
}
/* Fold: the angles JA's view must take (SetClientViewAngle) so the camera does not move; the hold ends. */
inline bool fold(Hold& h, float view_pitch, float view_yaw, float lo, float hi, float& out_pitch, float& out_yaw) {
    if (!h.active) return false;
    aim(h, view_pitch, view_yaw, lo, hi, out_pitch, out_yaw);
    h.active = false;
    return true;
}

/* CAM03 JA block: the aim the bridge's K2 camera rule should use. */
inline void put_aim(kja_cam03_ja& b, float yaw_rad, float pitch_deg) {
    if (!std::isfinite(yaw_rad) || !std::isfinite(pitch_deg)) return;
    std::memcpy(&b.reserved[0], &yaw_rad, 4); std::memcpy(&b.reserved[1], &pitch_deg, 4);
    b.flags |= KJA_CAM03_JA_AIM;
}
/* Bridge: the JA block's aim when flagged and finite (the block was already checked fresh and paired with this packet),
 * else JA's view from the main packet (v002). */
inline void select_aim(bool paired, const kja_cam03_ja& b, float view_yaw_rad, float view_pitch_deg, float& yaw_rad, float& pitch_deg) {
    yaw_rad = view_yaw_rad; pitch_deg = view_pitch_deg;
    if (!paired || !(b.flags & KJA_CAM03_JA_AIM)) return;
    float y, p; std::memcpy(&y, &b.reserved[0], 4); std::memcpy(&p, &b.reserved[1], 4);
    if (std::isfinite(y) && std::isfinite(p)) { yaw_rad = y; pitch_deg = p; }
}
}  /* namespace kja_cam03_hold */
#endif

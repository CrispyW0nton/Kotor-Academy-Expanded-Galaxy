//  GPL-2.0-only. Included by player_wrist_rocket_peer.inl in the SP game TU.
#pragma once
#include <cstdlib>
#include <cstring>
#include <tuple>

namespace player_rocket_target {
constexpr int defaultCone = 6;
constexpr float lockRange = 4096.f;

inline int coneDegrees() {
    // Same bridge INI location as the peer camera settings.
    char path[MAX_OSPATH]{};
    gi.Cvar_VariableStringBuffer("kja_modules_ini", path, sizeof(path));
    const char* filename = "kja_bridge.ini";
    char* slash = std::strrchr(path, '\\');
    char* forwardSlash = std::strrchr(path, '/');
    if (forwardSlash && (!slash || forwardSlash > slash)) slash = forwardSlash;
    if (!slash || std::strlen(filename) >= sizeof(path) - (slash + 1 - path)) return defaultCone;
    Q_strncpyz(slash + 1, filename, int(sizeof(path) - (slash + 1 - path)));

    char value[32]{};
    const auto count = GetPrivateProfileStringA("trackrocket243", "player_cone_deg", "", value, sizeof(value), path);
    if (!count || count >= sizeof(value) - 1) return defaultCone;
    char* end = nullptr;
    const long degrees = std::strtol(value, &end, 10);
    if (end == value || *end) return defaultCone;
    return int(std::clamp(degrees, 0L, 30L));
}

inline bool readCamera(const kja_shared* shared, kja_ja_block& view) {
    if (!shared) return false;
    const auto& packet = shared->ja;
    for (int tryRead = 0; tryRead < 8; ++tryRead) {
        const auto seq = packet.seq;
        MemoryBarrier();
        if (seq & 1u) continue;
        std::memcpy(&view, &packet, sizeof(view));
        MemoryBarrier();
        if (packet.seq != seq) continue;

        const auto now = kja::now();
        constexpr unsigned required = KJA_JA_RUNNING | KJA_JA_INPUT_LIVE;
        constexpr unsigned blocked = KJA_JA_DEAD | KJA_JA_FOLLOWING | KJA_JA_PAUSED;
        return view.frame && view.qpc && view.qpc <= now && now - view.qpc <= kja::frequency() * 150 / 1000 &&
            (view.flags & required) == required && !(view.flags & blocked) &&
            std::isfinite(view.fov_x_deg) && view.fov_x_deg > 0.f &&
            kja::finite(view.cam_pos_k2) && kja::finite(view.cam_forward);
    }
    return false;
}

struct Choice {
    trackrocket243::Identity id{};
    int entity = -1;
    double angleOrder = 0, rayDistanceSquared = 0, rangeSquared = 0;
    bool direct = false;
};

inline Choice select(gentity_t* owner, const vec3_t wrist, const vec3_t camera, vec3_t forward, int cone) {
    using namespace trackrocket243;
    // coneDegrees admits integer angles from 0 through 30. Each entry is the exact
    // x64 UCRT double result for tan(degrees * 0.017453292519943295).
    static constexpr double slopes[] = {
        0x0.0p+0, 0x1.1dfbd9410a422p-6, 0x1.1e12295d61fc2p-5,
        0x1.ad53144273e73p-5, 0x1.1e6b93a693204p-4, 0x1.665a8349d55e1p-4,
        0x1.ae81c75231d98p-4, 0x1.f6ecf19881d32p-4, 0x1.1fd3df8664fe5p-3,
        0x1.445f0fbb1cf91p-3, 0x1.691e1ebc5cbbcp-3, 0x1.8e174375dceb6p-3,
        0x1.b350dac76234cp-3, 0x1.d8d16c1491594p-3, 0x1.fe9fae1181f54p-3,
        0x1.126145e9ecd56p-2, 0x1.25a0951873b22p-2, 0x1.391176b8feb5bp-2,
        0x1.4cb7bfb4961aep-2, 0x1.60976af8c1613p-2, 0x1.74b49cf3902d4p-2,
        0x1.8913a75259d06p-2, 0x1.9db90d0ac0d40p-2, 0x1.b2a986b66229fp-2,
        0x1.c7ea074a90a0ep-2, 0x1.dd7fc13699ab1p-2, 0x1.f3702bf455cf4p-2,
        0x1.04e0850c1dd5cp-1, 0x1.103c37f7ebedcp-1, 0x1.1bce655fbb9bfp-1,
        0x1.279a74590331cp-1
    };
    const double coneSlope = slopes[std::clamp(cone, 0, 30)];
    const int limit = std::min(globals.num_entities, ENTITYNUM_WORLD);
    if (!finite(point(wrist)) || !finite(point(camera)) || !finite(point(forward)) ||
        !finite(point(owner->client->ps.origin)) || !(VectorNormalize(forward) > .5f)) return {};

    vec3_t cameraToPlayer, end;
    VectorSubtract(owner->client->ps.origin, camera, cameraToPlayer);
    const float playerDepth = DotProduct(cameraToPlayer, forward);
    VectorMA(camera, std::max(0.f, playerDepth) + lockRange, forward, end);
    trace_t crosshair{};
    gi.trace(&crosshair, camera, nullptr, nullptr, end, owner->s.number, MASK_SHOT, G2_NOCOLLIDE, 0);
    if (crosshair.startsolid || crosshair.allsolid) return {};

    Choice best{};
    const auto consider = [&](int entity, bool direct) {
        if (entity < 0 || entity >= limit || entity == owner->s.number) return;
        auto* body = &g_entities[entity];
        const auto id = identity(body);
        if (!id || !KJA_CompOpponents(owner, body) || !KJA_StealthAllows(owner, body)) return;

        vec3_t centre, playerToCentre;
        bodyCenter(body, centre);
        VectorSubtract(centre, owner->client->ps.origin, playerToCentre);
        if (!finite(point(centre)) || !(DotProduct(playerToCentre, forward) > 0.f) ||
            !(DistanceSquared(wrist, centre) <= lockRange * lockRange)) return;

        const double x = double(centre[0]) - camera[0], y = double(centre[1]) - camera[1];
        const double z = double(centre[2]) - camera[2];
        const double depth = x*forward[0] + y*forward[1] + z*forward[2];
        if (!(depth > 0.)) return;
        const double cx = y*forward[2] - z*forward[1], cy = z*forward[0] - x*forward[2];
        const double cz = x*forward[1] - y*forward[0];
        const double side2 = cx*cx + cy*cy + cz*cz;
        const double angleOrder = side2 / (depth * depth); // tan(angle)^2 for forward targets
        const double range2 = x*x + y*y + z*z;
        if (!direct && (angleOrder > coneSlope * coneSlope ||
            (best.id && std::tie(angleOrder, side2, range2) >=
                        std::tie(best.angleOrder, best.rayDistanceSquared, best.rangeSquared)))) return;
        if (!sight(owner, wrist, centre, entity, MASK_SHOT) ||
            (!direct && !sight(owner, camera, centre, entity, MASK_SHOT))) return;
        best = {id, entity, angleOrder, side2, range2, direct};
    };

    if (crosshair.fraction < 1.f && !(crosshair.surfaceFlags & SURF_NOIMPACT)) {
        consider(crosshair.entityNum, true);
        if (best.id) return best;
    }
    if (cone > 0) {
        for (int entity = 0; entity < limit; ++entity) consider(entity, false);
    }
    return best;
}

inline void lockAtLaunch(trackrocket243::Guidance& guide, gentity_t* owner, const vec3_t wrist,
                         const kja_shared* shared, uint32_t cue, uint32_t serial) {
    const int cone = coneDegrees();
    Choice choice{};
    kja_ja_block view{};
    const bool haveView = owner && owner->client && readCamera(shared, view) &&
        std::isfinite(shared->units_per_metre) && shared->units_per_metre > 0.f;
    if (haveView) {
        const float scale = shared->units_per_metre;
        const vec3_t camera = {view.cam_pos_k2.x * scale, view.cam_pos_k2.y * scale, view.cam_pos_k2.z * scale};
        vec3_t forward = {view.cam_forward.x, view.cam_forward.y, view.cam_forward.z};
        choice = select(owner, wrist, camera, forward, cone);
    }
    guide.target = choice.id;
    guide.entity = choice.entity;
    const char* method = !haveView ? "no_view" : !choice.id ? "none" : choice.direct ? "direct" : "cone";
    gi.Printf("TRACKROCKET273 select host=%s cue=%u serial=%u camera_frame=%u method=%s cone_deg=%d target=%08x generation=%u entity=%d\n",
        trackrocket243::k1Peer ? "K1" : "K2", cue, serial, haveView ? view.frame : 0u,
        method, cone, choice.id.id, choice.id.generation, choice.entity);
}
}

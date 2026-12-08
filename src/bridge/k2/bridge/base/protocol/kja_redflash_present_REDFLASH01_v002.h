// Performance-bounded warning commands, independent of the host renderer.
#pragma once
#include "kja_redflash_REDFLASH01_v001.h"

namespace kja_redflash {
constexpr float Pi = 3.14159265358979323846f;
constexpr unsigned GroundEdges = 24; // One line strip, plus its closing vertex.
constexpr Tick HitEdgeMs = 160;
constexpr float EdgeInset = 0.12f;
constexpr float LimbMin = 0.09f, LimbMax = 0.70f;
constexpr float LimbScale = 0.23f;
constexpr float BodyMin = 0.20f, BodyMax = 5.25f;
constexpr float InitialGlow = 0.28f, FinalGlow = 0.92f;
constexpr float HitAlpha = 0.30f;
constexpr Vec Warm{1.0f, 0.10f, 0.06f};
constexpr Vec Cream{1.0f, 0.85f, 0.64f};
constexpr Vec Ink{0.16f, 0.013f, 0.018f};

struct CameraPoint {
    float right = 0, up = 0, forward = 0;
};
struct ScreenEdge {
    bool show = false;
    float x = 0, y = 0, bearing = 0;
};

inline ScreenEdge arrow(CameraPoint p) {
    if (!std::isfinite(p.right) || !std::isfinite(p.up) || !std::isfinite(p.forward)) return {};
    if (p.forward > 0 && std::abs(p.right) <= p.forward && std::abs(p.up) <= p.forward) return {};
    if (std::abs(p.right) < 0.0001f && std::abs(p.up) < 0.0001f) return {true, 0, -0.88f, -Pi * 0.5f};
    const float largest = std::abs(p.right) > std::abs(p.up) ? std::abs(p.right) : std::abs(p.up);
    const float distance = (1 - EdgeInset) / largest;
    return {true, p.right * distance, p.up * distance, std::atan2(p.up, p.right)};
}

struct WarningDraw {
    bool active = false, final_flash = false, ground = false, needs_authored_ground = false;
    Key key{};
    Vec center{}, limb{};
    float limb_radius = 0, rim_radius = 0, amount = 0;
    ScreenEdge edge{};
    unsigned points = 0;
    Vec outline[GroundEdges + 1]{};
};

// about 24 paired cos/sin calls at the locked warning pose. Cache the footprint by key on the adapter. For Authored,
// supply the exact row's matching footprint.
inline unsigned ground_outline(const Shape& s, Vec (&points)[GroundEdges + 1]) {
    if (!shape_ok(s) || s.kind == ShapeKind::Authored) return 0;
    const float bearing = std::atan2(s.b.y - s.a.y, s.b.x - s.a.x);
    constexpr unsigned half = GroundEdges / 2;
    for (unsigned i = 0; i < GroundEdges; ++i) {
        const bool second = i >= half;
        const float angle = s.kind == ShapeKind::Disc
                                ? 2 * Pi * float(i) / float(GroundEdges)
                                : bearing + Pi * (float(i % half) / float(half - 1) - 0.5f + (second ? 1.0f : 0.0f));
        const Vec base = s.kind == ShapeKind::Disc || second ? s.a : s.b;
        points[i] = {base.x + s.radius * std::cos(angle), base.y + s.radius * std::sin(angle), s.bottom};
    }
    points[GroundEdges] = points[0];
    return GroundEdges + 1;
}

inline WarningDraw layout(const Warning& tell, Vec center, Vec limb, CameraPoint projection) {
    WarningDraw draw{};
    if (!tell.move || !finite(center) || !finite(limb)) return draw;
    draw.active = true;
    draw.key = tell.move->key;
    draw.final_flash = tell.final_flash;
    draw.amount = InitialGlow + (FinalGlow - InitialGlow) * tell.buildup * tell.buildup;
    draw.limb = limb;
    draw.center = center;
    draw.rim_radius = clamp(tell.move->bounds_radius, BodyMin, BodyMax);
    draw.limb_radius = clamp(tell.move->bounds_radius * LimbScale, LimbMin, LimbMax);
    draw.ground = tell.move->ground_mark;
    draw.needs_authored_ground = draw.ground && tell.move->shape.kind == ShapeKind::Authored;
    if (draw.ground && !draw.needs_authored_ground) draw.points = ground_outline(tell.move->shape, draw.outline);
    draw.edge = arrow(projection);
    return draw;
}

enum class Sound : std::uint8_t { None, NormalStart, LargeStart, NormalPeak, LargePeak, Hit, Evade };
inline const char* sample(Sound sound) {
    switch (sound) {
        case Sound::NormalStart: return "sound/kja/redflash/a_normal_start.wav";
        case Sound::LargeStart: return "sound/kja/redflash/a_large_start.wav";
        case Sound::NormalPeak: return "sound/kja/redflash/a_normal_peak.wav";
        case Sound::LargePeak: return "sound/kja/redflash/a_large_peak.wav";
        case Sound::Hit: return "sound/kja/redflash/hit.wav";
        case Sound::Evade: return "sound/kja/redflash/evade.wav";
        default: return nullptr;
    }
}

// Called after Warning, then every draw snapshot. A late first update coalesces start and accent into the accent. Loss
// of warning invalidates the latch.
struct Audio {
    Key key{};
    bool started = false, accented = false;
    Sound step(const Warning& tell) {
        if (!tell.move) {
            *this = Audio{};
            return Sound::None;
        }
        if (!(key == tell.move->key)) {
            *this = Audio{};
            key = tell.move->key;
        }
        const bool large = tell.move->family == Family::Large || tell.move->family == Family::Droid;
        if (tell.final_flash && !accented) {
            started = accented = true;
            return large ? Sound::LargePeak : Sound::NormalPeak;
        }
        if (!started) {
            started = true;
            return large ? Sound::LargeStart : Sound::NormalStart;
        }
        return Sound::None;
    }
};
inline float hit_edge(Tick now, Tick hit_at) {
    if (now < hit_at || now - hit_at >= HitEdgeMs) return 0;
    return HitAlpha * (1 - float(now - hit_at) / float(HitEdgeMs));
}
} // namespace kja_redflash

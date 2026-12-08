#pragma once
// Bounded front-half rings; pure policy used by production and CPU fixtures.
namespace kja_consolefix2 {
struct SearchStats {
    unsigned candidates = 0;
    int ring = -1, angle = 0, rim = -1;
    float distance = 0;
    const char* probe = "none";
    kja_vec3 point{};
};
template <class Ground>
bool find_place(const kja_vec3& player, float yaw, float radius, const kja_vec3* placed, int count, Ground ground,
                kja_vec3& out, SearchStats& stats) {
    const float first = std::max(3.f, 2.f * radius + 1.f), spacing = 2.f * radius + 1.f;
    // Centre, then alternating sides. All candidates are in front, <=25 m.
    const int angles[] = {0, -15, 15, -30, 30, -45, 45, -60, 60, -75, 75};
    for (int ring = 0;; ++ring) {
        const float distance = std::min(25.f, first + float(ring) * 2.f);
        for (int degrees : angles) {
            const float a = yaw + float(degrees) * float(kja_pose::pi) / 180.f;
            kja_vec3 q{player.x + cosf(a) * distance, player.y + sinf(a) * distance, player.z}, centre{};
            ++stats.candidates;
            stats.ring = ring;
            stats.angle = degrees;
            stats.distance = distance;
            stats.rim = -1;
            stats.point = q;
            bool separate = true;
            for (int n = 0; n < count; ++n)
                if (hypotf(q.x - placed[n].x, q.y - placed[n].y) < spacing) {
                    separate = false;
                    break;
                }
            if (!separate) {
                stats.probe = "batch_spacing";
                continue;
            }
            if (!ground(q, centre, stats.probe)) {
                stats.point = q;
                continue;
            }
            bool clear = true;
            for (int k = 0; k < 16; ++k) {
                const float t = float(k) * float(kja_pose::pi) * .125f;
                kja_vec3 rim{centre.x + cosf(t) * radius, centre.y + sinf(t) * radius, centre.z}, g{};
                stats.rim = k;
                stats.point = rim;
                if (!ground(rim, g, stats.probe)) {
                    clear = false;
                    break;
                }
                if (fabsf(g.z - centre.z) > .35f) {
                    stats.probe = "rim_height_delta_gt_0.35m";
                    clear = false;
                    break;
                }
            }
            if (clear) {
                out = centre;
                stats.probe = "clear";
                stats.point = centre;
                return true;
            }
        }
        if (distance >= 25.f) break;
    }
    return false;
}
}

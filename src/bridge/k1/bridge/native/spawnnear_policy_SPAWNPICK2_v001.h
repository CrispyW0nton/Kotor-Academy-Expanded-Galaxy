#pragma once
// Continuous triangle-union clearance. Shared by the runtime and installed-WOK CPU proof.
namespace kja_spawnnear {
struct V {
    float x = 0, y = 0, z = 0;
};
struct Face {
    unsigned v[3]{};
    bool walk = false;
};
struct Edge {
    unsigned a = 0, b = 0, face = 0, side = 0;
};
struct Body {
    V p;
    float r;
    unsigned id = 0;
};
inline bool finite(V p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
inline float cross(V a, V b, V c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}
inline float dist2(V a, V b) {
    float x = a.x - b.x, y = a.y - b.y;
    return x * x + y * y;
}
inline float edge2(V p, V a, V b) {
    float d = dist2(a, b);
    float t = d > 1e-12f ? std::clamp(((p.x - a.x) * (b.x - a.x) + (p.y - a.y) * (b.y - a.y)) / d, 0.f, 1.f) : 0;
    return dist2(p, {a.x + t * (b.x - a.x), a.y + t * (b.y - a.y), 0});
}
inline bool intersects(V a, V b, V c, V d) {
    float x = cross(a, b, c), y = cross(a, b, d), u = cross(c, d, a), v = cross(c, d, b);
    return ((x > 0 && y < 0) || (x < 0 && y > 0)) && ((u > 0 && v < 0) || (u < 0 && v > 0));
}
inline float segment2(V a, V b, V c, V d) {
    if (intersects(a, b, c, d)) return 0;
    return std::min(std::min(edge2(a, c, d), edge2(b, c, d)), std::min(edge2(c, a, b), edge2(d, a, b)));
}
struct Mesh {
    std::vector<V> vertices;
    std::vector<Face> faces;
    std::vector<int> links;
    std::vector<unsigned char> region;
    std::vector<Edge> boundary;
    bool build() {
        if (vertices.empty() || vertices.size() > 65536 || faces.empty() || faces.size() > 65536) return false;
        std::vector<Edge> edges;
        links.assign(faces.size() * 3, -1);
        for (unsigned i = 0; i < faces.size(); ++i) {
            auto& f = faces[i];
            for (unsigned v : f.v)
                if (v >= vertices.size() || !finite(vertices[v])) return false;
            const auto a = vertices[f.v[0]], b = vertices[f.v[1]], c = vertices[f.v[2]];
            const float area = fabsf(cross(a, b, c));
            if (area < 1e-7f) f.walk = false;
            // Vertical/nonwalk faces and slopes steeper than a walkable 45 degrees are boundaries.
            if (f.walk) {
                float nx = (b.y - a.y) * (c.z - a.z) - (b.z - a.z) * (c.y - a.y),
                      ny = (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z);
                if (nx * nx + ny * ny > area * area) f.walk = false;
            }
            if (f.walk)
                for (unsigned k = 0; k < 3; ++k) {
                    unsigned a = f.v[k], b = f.v[(k + 1) % 3];
                    edges.push_back({std::min(a, b), std::max(a, b), i, k});
                }
        }
        std::sort(edges.begin(), edges.end(),
                  [](const Edge& a, const Edge& b) { return a.a == b.a ? a.b < b.b : a.a < b.a; });
        for (size_t i = 0; i < edges.size();) {
            size_t j = i + 1;
            while (j < edges.size() && edges[j].a == edges[i].a && edges[j].b == edges[i].b) ++j;
            if (j == i + 2) {
                const auto& a = edges[i];
                const auto& b = edges[i + 1];
                links[a.face * 3 + a.side] = int(b.face);
                links[b.face * 3 + b.side] = int(a.face);
            }
            i = j;
        }
        return true;
    }
    int locate(V p, V& out, bool selected = false) const {
        int best = -1;
        float delta = .351f;
        for (unsigned i = 0; i < faces.size(); ++i) {
            const auto& f = faces[i];
            if (!f.walk || (selected && (region.size() != faces.size() || !region[i]))) continue;
            const auto a = vertices[f.v[0]], b = vertices[f.v[1]], c = vertices[f.v[2]];
            float d = cross(a, b, c);
            if (fabsf(d) < 1e-7f) continue;
            float u = cross(p, b, c) / d, v = cross(a, p, c) / d, w = 1 - u - v;
            if (u < -.00001f || v < -.00001f || w < -.00001f) continue;
            float z = u * a.z + v * b.z + w * c.z, err = fabsf(z - p.z);
            if (err < delta) {
                delta = err;
                best = int(i);
                out = {p.x, p.y, z};
            }
        }
        return best;
    }
    bool select(V p) {
        V floor{};
        int first = locate(p, floor);
        if (first < 0) return false;
        region.assign(faces.size(), 0);
        std::vector<unsigned> queue{unsigned(first)};
        region[first] = 1;
        for (size_t q = 0; q < queue.size(); ++q)
            for (int k = 0; k < 3; ++k) {
                int n = links[queue[q] * 3 + k];
                if (n >= 0 && !region[n]) {
                    region[n] = 1;
                    queue.push_back(unsigned(n));
                }
            }
        boundary.clear();
        for (unsigned i : queue)
            for (unsigned k = 0; k < 3; ++k) {
                int n = links[i * 3 + k];
                if (n < 0 || !region[n]) boundary.push_back({faces[i].v[k], faces[i].v[(k + 1) % 3], i, k});
            }
        return !boundary.empty();
    }
    bool disc(V p, float r, V& floor) const {
        if (!finite(p) || !std::isfinite(r) || r <= 0 || locate(p, floor, true) < 0) return false;
        for (const auto& e : boundary)
            if (edge2(floor, vertices[e.a], vertices[e.b]) < (r + .1f) * (r + .1f)) return false;
        // Reject projected overlap with a different level in this connected component. A path up stairs may reach it, but
        // placement still cannot jump floors.
        return true;
    }
    bool path(V player, V point, float radius) const {
        for (const auto& e : boundary)
            if (segment2(player, point, vertices[e.a], vertices[e.b]) < (radius + .1f) * (radius + .1f)) return false;
        const int steps = std::max(1, int(std::ceil(std::sqrt(dist2(player, point)) / .2f)));
        V prev = player;
        for (int k = 1; k <= steps; ++k) {
            float t = float(k) / steps;
            V floor{}, sample{player.x + (point.x - player.x) * t, player.y + (point.y - player.y) * t, prev.z};
            if (locate(sample, floor, true) < 0 || fabsf(floor.z - prev.z) > .25f || fabsf(floor.z - player.z) > .35f)
                return false;
            prev = floor;
        }
        return fabsf(prev.z - point.z) <= .1f;
    }
    // Continuous walkable line across room seams and open doors (no wall distance).
    bool walk(V player, V point, V& floor) const {
        const int steps = std::max(1, int(std::ceil(std::sqrt(dist2(player, point)) / .2f)));
        V prev = player;
        for (int k = 1; k <= steps; ++k) {
            float t = float(k) / steps;
            V f{}, sample{player.x + (point.x - player.x) * t, player.y + (point.y - player.y) * t, prev.z};
            if (locate(sample, f, false) < 0 || fabsf(f.z - prev.z) > .25f || fabsf(f.z - player.z) > .6f) return false;
            prev = f;
        }
        floor = prev;
        return true;
    }
};
inline bool free_bodies(V p, float radius, const std::vector<Body>& bodies, unsigned ignore = 0) {
    for (const auto& b : bodies)
        if (b.id != ignore || !ignore)
            if (dist2(p, b.p) < (radius + b.r + .15f) * (radius + b.r + .15f)) return false;
    return true;
}
inline float gap(float r) {
    return 2.5f + std::max(0.f, r - .5f);
}
template <class Clear>
bool find_arc_strict(const Mesh& mesh, V player, float yaw, float playerRadius, float radius, float maximum, int count,
                     const std::vector<Body>& bodies, Clear clear, V* out, unsigned& tries, const char*& reason) {
    if (count < 1 || count > 7) {
        reason = "invalid_count";
        return false;
    }
    const float start = playerRadius + radius + gap(radius);
    const int order[] = {0, 1, -1, 2, -2, 3, -3};
    for (float ring = start; ring <= maximum + .0001f; ring += .75f) {
        auto occupied = bodies;
        int made = 0;
        for (int k : order) {
            ++tries;
            float a = yaw + float(k) * .3926990817f;
            V p{player.x + cosf(a) * ring, player.y + sinf(a) * ring, player.z}, floor{};
            reason = "footprint_boundary_or_floor";
            if (!mesh.disc(p, radius, floor)) continue;
            reason = "wall_door_drop_or_other_floor";
            if (!mesh.path(player, floor, playerRadius)) continue;
            reason = "creature_or_party_overlap";
            if (!free_bodies(floor, radius, occupied)) continue;
            reason = "native_obstruction";
            if (!clear(floor)) continue;
            out[made++] = floor;
            occupied.push_back({floor, radius, 0});
            if (made == count) {
                reason = "clear";
                return true;
            }
        }
        // No member is created until a complete, mutually clear arc fits on one ring.
    }
    return false;
}
// Strict rule first, then smaller footprints all around, then any place reachable on a walkable line.
template <class Clear>
bool find_arc(const Mesh& mesh, V player, float yaw, float playerRadius, float radius, float maximum, int count,
              const std::vector<Body>& bodies, Clear clear, V* out, unsigned& tries, const char*& reason) {
    if (find_arc_strict(mesh, player, yaw, playerRadius, radius, maximum, count, bodies, clear, out, tries, reason))
        return true;
    if (count < 1 || count > 7) return false;
    const int order[] = {0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6, -6, 7, -7, 8};
    for (int pass = 0; pass < 3; ++pass) {
        const float r = pass == 0 ? std::max(.35f, radius * .6f) : .35f;
        for (float ring = playerRadius + r + 1.4f; ring <= maximum + .0001f; ring += .6f) {
            auto occupied = bodies;
            int made = 0;
            for (int k : order) {
                ++tries;
                float a = yaw + float(k) * .3926990817f;
                V p{player.x + cosf(a) * ring, player.y + sinf(a) * ring, player.z}, floor{};
                if (pass < 2) {
                    if (!mesh.disc(p, r, floor) || !mesh.path(player, floor, .2f)) continue;
                } else if (!mesh.walk(player, p, floor))
                    continue;
                if (!free_bodies(floor, r, occupied)) continue;
                if (pass < 2 && !clear(floor)) continue;
                out[made++] = floor;
                occupied.push_back({floor, std::min(radius, .8f), 0});
                if (made == count) {
                    reason = "clear_relaxed";
                    return true;
                }
            }
        }
    }
    return false;
}
}

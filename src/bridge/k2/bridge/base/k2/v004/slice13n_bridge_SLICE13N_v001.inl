// Glowing saber slice lines on the bodies of creatures and enemies (never the player or a party member). Included once
// in the sole compiled x86 root, after the SABERVFX03 cut bridge. No new detour, no native write, no roll, damage,
// object or K2 state: presentation only, drawn by the bridge in the existing HUD02 overlay chain.
//
// Route (why): the hidden JA renders nothing and K2 has no projected-decal API the bridge can drive, so the line is a
// bridge-drawn strip that is CONFORMED to the real hit surface and SKINNED like the DISM cap points.
//  1. On every K2-accepted damaging saber hit (combat_stream.saber_feedback, chained after SABERVFX01's verdict, same
//     arguments), the exact MESHCOLL01 receipt of that session/sequence/attacker/epoch gives the hit triangle +
//     barycentrics on the posed surface snapshot the hit was tested against; the MESHCOLL contact metadata of the same
//     sequence gives the blade quad (old a..b, new c..d), whose motion at the hit point, projected onto the surface, is
//     the sweep direction (blade axis when the blade did not move, e.g. a stab).
//  2. From the hit point the centreline is walked both ways along the sweep (parallel-transported onto each new
//     triangle) and every sample is re-projected onto that snapshot with MESHCOLL's own BVH (Surface::segment_query);
//     the walk stops where the surface folds away (> ~70 deg), jumps, or reaches a dangly (dynamic) mesh. A strip (left
//     / centre / right rows, lifted 3 mm) is built around it.
//  3. Every strip vertex is mapped into the BIND pose of its own triangle (affine map posed -> rest + rest normal) and
//     stored as up to 4 skin influences (bone name hash, bone-local position = inverse bind x rest point, weight =
//     barycentric blend of the three vertices' K2 weights). This is pose-independent, so no capture/animation stamp has
//     to match, and the line keeps working after MESHCOLL stops capturing the actor (2 s) and on the corpse.
//  4. Each frame the live PartTRS chain of the bound Gob is walked (Gob scale and cumulative Part scales composed
//     exactly like MESHCOLL01 / SABERVFX03), so the line moves and bends with the animation: attached to the hit bone
//     (and its skin neighbours).
//  The hit that dismembers draws NO line (its DISM04 entry already exists when the verdict arrives: CB01 after_saber_kill runs
//  before saber_feedback) - the stump cap owns that spot. Earlier lines on a cut body follow the visible copies: a line whose dominant
//  bone lies in the severed subtree (an ancestor named like the profile joint, DISM04's own distal rule) rides the flying limb piece.
//  the others move to the body copy (or stay on the native corpse for the subtree route). Lines on the head Gob of a cut target retire.
//  Late route: the first hit on an actor MESHCOLL had not captured yet has no receipt (MESHCOLL01 result=pending_native_draw, 64 of
//  206 hits in the 13m log); its blade quad is kept for up to 0.35 s and tested with Surface::blade_query against the first capture.
//  Look: original procedural textures (slice13n_policy_SLICE13N_v001.h): white-hot onset 0.25 s, orange-white core cooling over
//  ~10 s with ember flicker, dark ragged scorch for the rest of the life (default 25 s, unpaused seconds), polygon offset like the
//  cap faces, depth tested, no depth write. At most 8 per body (oldest replaced), 64 in all. Cleared on area / host-epoch change.
//  when the body's object or Gob identity is gone (cleanup), or after 30 unreadable frames. Untextured per-vertex fallback.
//  First person unchanged: nothing is drawn on the player, no camera / viewmodel / HUD layout change.
// Switches: [kja] slice13n (default 1; 0 = every path below returns before doing anything), slice13n_life_s,
// slice13n_per_body, slice13n_length_cm, slice13n_width_cm, slice13n_glow_gain, slice13n_scorch_gain,
// slice13n_kill_scale, slice13n_lift_mm.
#include "slice13n_policy_SLICE13N_v001.h"
namespace slice13n {
using namespace kja_slice13n;
using MV = kja_mesh::V;
using PV = kja_pose::V;
typedef void (*Feedback)(uint32_t, uint32_t, kja_vec3, unsigned, int, bool, uint32_t, unsigned, uint32_t);
inline float length_of(MV v) {
    return std::sqrt(kja_mesh::dot(v, v));
}
Config cfg{};
bool hooked = false, fault = false, tex_ready = false;
kja_int03_hud::Overlay previous = nullptr;
Feedback previous_feedback = nullptr;
uint8_t tex_scorch[tex_w * tex_h * 4]{}, tex_glow[tex_w * tex_h * 4]{};
struct Inf {
    uint8_t bone = 0xff;
    float w = 0;
    float l[3]{};
};
struct Vert {
    Inf inf[max_inf];
    uint8_t n = 0;
};
struct Line {
    bool used = false, killed = false, drawable = false;
    uint64_t order = 0;
    uint32_t session = 0, seq = 0, target = 0, generation = 0;
    unsigned sel = 0;
    uintptr_t cc = 0, gob = 0, model = 0, root = 0; // native source binding (MESHCOLL component)
    uint32_t bone[max_bones]{};
    unsigned bones = 0;
    uint8_t dom = 0; // bone name hashes; dom = dominant bone at the hit
    uint8_t cached[max_bones]{};
    uintptr_t cached_gob = 0; // node index per bone in the last bound tree
    uint32_t chain[max_chain]{};
    unsigned chain_n = 0; // dominant bone + ancestors (DISM04 distal test)
    unsigned samples = 0;
    Vert v[max_samples][3];
    float s[max_samples]{};
    PV world[max_samples][3];
    float age = 0, life = 25;
    uint32_t seed = 0;
    unsigned misses = 0;
    char bone_name[33]{}, model_name[33]{};
};
Line lines[pool_cap];
struct Pending {
    bool used = false, killed = false;
    uint32_t session = 0, seq = 0, target = 0, generation = 0, attacker = 0, epoch = 0;
    uint64_t born = 0;
    kja_mesh_wire::Contact c{};
};
Pending pending[pending_cap];
struct NodeW {
    uint32_t hash = 0;
    int parent = -1;
    bool visible = true;
    kja_pose::T pose{};
    double scale = 1;
};
struct TreeCache {
    uintptr_t gob = 0;
    uint32_t serial = 0;
    bool ok = false;
    unsigned count = 0;
    kja_pose::T world{};
    NodeW nodes[256];
};
TreeCache trees[6];
unsigned tree_next = 0;
uint64_t order_next = 1, last_qpc = 0, log_window = 0;
uint32_t serial = 0, last_session = 0, last_seq = 0, scope_area = 0, scope_epoch = 0;
bool scoped = false;
unsigned log_count = 0, log_suppressed = 0;
int draw_route = -1;
char skip_last[48]{}, retire_last[48]{};

void skip(const char* why, uint32_t target, uint32_t seq) {
    if (!strcmp(why, skip_last)) return;
    strncpy_s(skip_last, why, _TRUNCATE); // log on change of reason only
    log("SLICE13N skip v001 reason=%s target=%08x seq=%u", why, target, seq);
}
void retire(Line& l, const char* why) {
    if (strcmp(why, retire_last)) {
        strncpy_s(retire_last, why, _TRUNCATE);
        log("SLICE13N retire v001 reason=%s target=%08x seq=%u age_s=%.1f", why, l.target, l.seq, l.age);
    }
    l = Line{};
}
void clear() {
    for (auto& l : lines) l = Line{};
    for (auto& p : pending) p = Pending{};
    for (auto& t : trees) t.gob = 0, t.ok = false;
    last_qpc = 0;
}
bool any_line() {
    for (const auto& l : lines)
        if (l.used) return true;
    for (const auto& p : pending)
        if (p.used) return true;
    return false;
}
void scope() {
    const auto& st = combat_stream.state;
    if (scoped && st.area_id == scope_area && st.host_epoch == scope_epoch) return;
    if (scoped && any_line())
        log("SLICE13N retire v001 reason=area_or_epoch area=%08x epoch=%u", st.area_id, st.host_epoch);
    clear();
    scope_area = st.area_id;
    scope_epoch = st.host_epoch;
    scoped = true;
}
// DISM04 ----
const kja_dism4::Entry* dism_entry(uint32_t target, uint32_t generation) {
    for (const auto& e : kja_dism4_native::runtime.entries)
        if (e.id.target == target && e.id.generation == generation) return &e;
    return nullptr;
}
// The cut of THIS hit (cut sequence = hit sequence + 1 in CB01/DISM01) already exists when the verdict arrives.
bool dismembered_here(uint32_t target, uint32_t generation, uint32_t seq) {
    const auto& rt = kja_dism4_native::runtime;
    for (const auto& e : rt.entries)
        if (e.id.target == target && e.id.generation == generation && (e.sequence == seq + 1 || e.sequence == seq))
            return true;
    return rt.pending_active && rt.pending.id.target == target && rt.pending.id.generation == generation &&
           (rt.pending.sequence == seq + 1 || rt.pending.sequence == seq);
}
// build -----
const kja_mesh_native::Mesh* mesh_of(const kja_mesh_native::Model& m, uint32_t vertex) {
    for (const auto& mesh : m.meshes)
        if (vertex >= mesh.start && vertex < mesh.start + mesh.count) return &mesh;
    return nullptr;
}
int bone_slot(Line& l, uint32_t hash) {
    for (unsigned i = 0; i < l.bones; ++i)
        if (l.bone[i] == hash) return int(i);
    if (l.bones >= max_bones) return -1;
    l.bone[l.bones] = hash;
    return int(l.bones++);
}
// Posed point X near triangle tri of the snapshot -> bind-pose point of that triangle's mesh + skin influences.
bool rest_vertex(const kja_mesh_native::Model& m, const kja_mesh::Surface& s, uint32_t tri, MV x, Line& l, Vert& out,
                 int& dominant) {
    using namespace kja_mesh;
    const auto& t = s.triangles[tri];
    const uint32_t ix[3] = {t.a, t.b, t.c};
    const auto* mesh = mesh_of(m, t.a);
    if (!mesh || mesh->dynamic || mesh_of(m, t.b) != mesh || mesh_of(m, t.c) != mesh) return false;
    for (uint32_t i : ix)
        if (i >= s.vertices.size() || i >= m.vertices.size()) return false;
    const MV p0 = s.vertices[t.a], p1 = s.vertices[t.b], p2 = s.vertices[t.c];
    const MV r0 = m.vertices[t.a].position, r1 = m.vertices[t.b].position, r2 = m.vertices[t.c].position;
    const MV e1 = p1 - p0, e2 = p2 - p0, np = cross(e1, e2), f1 = r1 - r0, f2 = r2 - r0, nr = cross(f1, f2);
    const float nn = dot(np, np), rr = dot(nr, nr);
    if (!(nn > 1e-14f) || !(rr > 1e-14f)) return false;
    const MV d = x - p0;
    const float h = dot(d, np) / std::sqrt(nn);
    const MV dp = d - np * (dot(d, np) / nn);
    const float e11 = dot(e1, e1), e12 = dot(e1, e2), e22 = dot(e2, e2), den = e11 * e22 - e12 * e12;
    if (!(std::fabs(den) > 1e-20f)) return false;
    const float d1 = dot(dp, e1), d2 = dot(dp, e2), al = (d1 * e22 - d2 * e12) / den, be = (d2 * e11 - d1 * e12) / den;
    const float scale = std::sqrt(std::sqrt(nn) / std::sqrt(rr)); // world metres per bind unit (uniform-scale estimate)
    if (!std::isfinite(scale) || scale <= 1e-4f || scale > 1e4f) return false;
    const MV rest = r0 + f1 * al + f2 * be + unit(nr) * (h / scale);
    if (!finite(rest)) return false;
    float lam[3] = {std::max(0.f, 1 - al - be), std::max(0.f, al), std::max(0.f, be)};
    const float ls = lam[0] + lam[1] + lam[2];
    if (!(ls > 1e-6f)) return false;
    for (float& v : lam) v /= ls;
    uint16_t bones[12]{};
    float weights[12]{};
    unsigned n = 0;
    for (unsigned k = 0; k < 3; ++k) {
        const auto& vx = m.vertices[ix[k]];
        for (unsigned j = 0; j < 4; ++j) {
            const float w = vx.weight[j] * lam[k];
            if (!(w > 0)) continue;
            unsigned q = 0;
            while (q < n && bones[q] != vx.bone[j]) ++q;
            if (q == n) {
                if (n >= 12) continue;
                bones[n] = vx.bone[j];
                weights[n++] = 0;
            }
            weights[q] += w;
        }
    }
    out = Vert{};
    float total = 0;
    for (unsigned pick = 0; pick < max_inf; ++pick) {
        int best = -1;
        for (unsigned q = 0; q < n; ++q)
            if (weights[q] > .01f && (best < 0 || weights[q] > weights[best])) best = int(q);
        if (best < 0) break;
        const uint16_t b = bones[best];
        const float w = weights[best];
        weights[best] = 0;
        if (b >= m.names.size()) return false;
        MV local = rest;
        if (mesh->skin) {
            if (b >= mesh->bind.size()) return false;
            local = kja_mesh_native::apply(mesh->bind[b], rest);
        } else if (b != mesh->node)
            continue; // a rigid mesh vertex is weighted only to its own node
        const int slot = bone_slot(l, fnv_lower(m.names[b].c_str()));
        if (slot < 0) continue;
        auto& f = out.inf[out.n++];
        f.bone = uint8_t(slot);
        f.w = w;
        f.l[0] = local.x;
        f.l[1] = local.y;
        f.l[2] = local.z;
        total += w;
        if (pick == 0) dominant = int(b);
    }
    if (!out.n || !(total > 1e-6f)) return false;
    for (unsigned i = 0; i < out.n; ++i) out.inf[i].w /= total;
    return true;
}
struct Sample {
    MV p{}, n{};
    uint32_t tri = 0;
};
// Build the conformed, skinned strip from one triangle hit of a captured component. Dir = world sweep (not yet
// projected).
bool build(Line& l, const kja_mesh_native::Component& c, uint32_t tri, float u, float v, MV outward, MV sweep, MV axis,
           const char*& kind, const char*& why) {
    using namespace kja_mesh;
    if (!c.asset || tri >= c.surface.triangles.size()) {
        why = "triangle";
        return false;
    }
    const auto& m = *c.asset;
    const auto& s = c.surface;
    const auto& t = s.triangles[tri];
    if (t.a >= s.vertices.size() || t.b >= s.vertices.size() || t.c >= s.vertices.size()) {
        why = "triangle";
        return false;
    }
    const MV a = s.vertices[t.a], b = s.vertices[t.b], cc = s.vertices[t.c];
    const MV p = a * (1 - u - v) + b * u + cc * v;
    MV n = unit(cross(b - a, cc - a));
    if (!finite(p) || dot(n, n) < .5f) {
        why = "triangle";
        return false;
    }
    if (dot(n, outward) < 0) n = n * -1;
    MV d = sweep - n * dot(n, sweep);
    kind = "sweep";
    if (dot(d, d) < 1e-6f) {
        d = axis - n * dot(n, axis);
        kind = "axis";
    } // stab / still blade: along the blade
    if (dot(d, d) < 1e-8f) {
        d = cross(n, std::fabs(n.z) < .9f ? MV{0, 0, 1} : MV{1, 0, 0});
        kind = "tangent";
    }
    d = unit(d);
    const float length = cfg.length_cm * .01f * (l.killed ? cfg.kill_scale : 1.f);
    const unsigned half = walk_samples / 2;
    const float step = length / float(walk_samples - 1), probe = std::max(.02f, 1.5f * step);
    Sample smp[max_samples];
    const unsigned mid = half;
    smp[mid] = {p, n, tri};
    unsigned lo = mid, hi = mid;
    for (int side = -1; side <= 1; side += 2) {
        MV prev = p, pn = n, dir = d * float(side);
        for (unsigned k = 1; k <= half; ++k) {
            MV dk = dir - pn * dot(dir, pn);
            if (dot(dk, dk) < 1e-8f) break;
            dk = unit(dk);
            const MV q = prev + dk * step;
            const auto h = s.segment_query(q + pn * probe, q - pn * probe);
            if (!h.hit || h.triangle >= s.triangles.size()) break;
            MV hn = h.normal;
            if (dot(hn, hn) < .5f) break;
            if (dot(hn, pn) < 0) hn = hn * -1;
            if (dot(hn, pn) < .35f || length_of(h.point - prev) > 2.5f * step)
                break; // folds away or jumps to another part
            const auto* mesh = mesh_of(m, s.triangles[h.triangle].a);
            if (!mesh || mesh->dynamic) break;
            const unsigned at = side < 0 ? mid - k : mid + k;
            smp[at] = {h.point, hn, h.triangle};
            if (side < 0)
                lo = at;
            else
                hi = at;
            prev = h.point;
            pn = hn;
            dir = dk;
        }
    }
    if (hi - lo < 2) {
        why = "surface";
        return false;
    }
    l.samples = hi - lo + 1;
    float arc[max_samples]{};
    for (unsigned k = 1; k < l.samples; ++k) arc[k] = arc[k - 1] + length_of(smp[lo + k].p - smp[lo + k - 1].p);
    if (!(arc[l.samples - 1] > .01f)) {
        why = "surface";
        return false;
    }
    const float hw = cfg.width_cm * .005f, lift = cfg.lift_mm * .001f;
    int dominant = -1;
    for (unsigned k = 0; k < l.samples; ++k) {
        const auto& sk = smp[lo + k];
        l.s[k] = arc[k] / arc[l.samples - 1];
        const MV ahead = smp[lo + std::min(k + 1, l.samples - 1)].p, behind = smp[lo + (k ? k - 1 : 0)].p;
        const MV tg = unit(ahead - behind);
        MV across = cross(sk.n, tg);
        if (dot(across, across) < 1e-8f) {
            why = "degenerate";
            return false;
        }
        across = unit(across);
        const MV up = sk.n * lift;
        const MV pos[3] = {sk.p - across * hw + up, sk.p + up, sk.p + across * hw + up};
        for (unsigned j = 0; j < 3; ++j) {
            int dom = -1;
            if (!rest_vertex(m, s, sk.tri, pos[j], l, l.v[k][j], dom)) {
                why = "skin";
                return false;
            }
            if (k == mid - lo && j == 1) dominant = dom;
        }
    }
    if (dominant < 0 || unsigned(dominant) >= m.names.size()) {
        why = "skin";
        return false;
    }
    const uint32_t dh = fnv_lower(m.names[unsigned(dominant)].c_str());
    for (unsigned i = 0; i < l.bones; ++i)
        if (l.bone[i] == dh) l.dom = uint8_t(i);
    l.chain_n = 0;
    for (int j = dominant; j >= 0 && l.chain_n < max_chain && unsigned(j) < m.names.size();
         j = unsigned(j) < m.parents.size() ? m.parents[unsigned(j)] : -1)
        l.chain[l.chain_n++] = fnv_lower(m.names[unsigned(j)].c_str());
    strncpy_s(l.bone_name, m.names[unsigned(dominant)].c_str(), _TRUNCATE);
    strncpy_s(l.model_name, m.name.c_str(), _TRUNCATE);
    return true;
}
Line* slot_for(uint32_t target, uint32_t generation, unsigned& body_lines) {
    Line *oldest_body = nullptr, *oldest = nullptr, *free_slot = nullptr;
    body_lines = 0;
    for (auto& l : lines) {
        if (!l.used) {
            if (!free_slot) free_slot = &l;
            continue;
        }
        if (!oldest || l.order < oldest->order) oldest = &l;
        if (l.target == target && l.generation == generation) {
            ++body_lines;
            if (!oldest_body || l.order < oldest_body->order) oldest_body = &l;
        }
    }
    if (body_lines >= cfg.per_body && oldest_body) {
        --body_lines;
        return oldest_body;
    }
    return free_slot ? free_slot : oldest;
}
void announce(const Line& l, const char* kind, const char* route, unsigned body_lines) {
    const uint64_t now = GetTickCount64();
    if (!log_window || now - log_window >= 1000) {
        log_window = now;
        log_count = 0;
    }
    if (log_count >= 4) {
        ++log_suppressed;
        return;
    }
    ++log_count;
    unsigned used = 0;
    for (const auto& x : lines) used += x.used ? 1u : 0u;
    log("SLICE13N line v001 seq=%u target=%08x model=%s bone=%s samples=%u dir=%s route=%s killed=%d body_lines=%u pool=%u/%u life_s=%.0f suppressed=%u",
        l.seq, l.target, l.model_name, l.bone_name, l.samples, kind, route, int(l.killed), body_lines, used, pool_cap,
        l.life, log_suppressed);
    log_suppressed = 0;
}
// Commit a hit on component part of actor a (sel = part index 0 body / 1 head).
bool commit(const kja_mesh_native::Actor& a, unsigned sel, uint32_t tri, float u, float v, MV outward,
            const kja_mesh_wire::Contact& c, uint32_t session, uint32_t seq, bool killed, const char* route) {
    const auto& part = a.parts[sel];
    if (sel > 1 || tri >= part.surface.triangles.size()) {
        skip("triangle", a.id, seq);
        return false;
    }
    {
        const auto& t0 = part.surface.triangles[tri];
        const size_t nv = part.surface.vertices.size();
        if (t0.a >= nv || t0.b >= nv || t0.c >= nv) {
            skip("triangle", a.id, seq);
            return false;
        }
    }
    const MV A{c.a.x, c.a.y, c.a.z}, B{c.b.x, c.b.y, c.b.z}, C{c.c.x, c.c.y, c.c.z}, D{c.d.x, c.d.y, c.d.z};
    const auto& t = part.surface.triangles[tri];
    const auto& sv = part.surface.vertices;
    const MV hit = sv[t.a] * (1 - u - v) + sv[t.b] * u + sv[t.c] * v;
    const MV axis = D - C;
    const float al = kja_mesh::dot(axis, axis);
    const float w = al > 1e-10f ? kja_slice13n::clampf(kja_mesh::dot(hit - C, axis) / al, 0, 1) : 0;
    const MV sweep = (C + (D - C) * w) - (A + (B - A) * w);
    Line l{};
    l.killed = killed;
    l.session = session;
    l.seq = seq;
    l.target = a.id;
    l.generation = a.generation;
    l.sel = sel;
    l.cc = a.cc;
    l.gob = part.gob;
    l.model = part.model;
    l.root = part.root;
    l.life = cfg.life_s;
    l.seed = seq * 2654435761u ^ a.id;
    const char* kind = "sweep";
    const char* why = "-";
    if (!build(l, part, tri, u, v, outward, sweep, axis, kind, why)) {
        skip(why, a.id, seq);
        return false;
    }
    l.sel = sel;
    unsigned body_lines = 0;
    Line* slot = slot_for(l.target, l.generation, body_lines);
    if (!slot) return false;
    l.used = true;
    l.order = order_next++;
    *slot = l;
    skip_last[0] = 0;
    announce(*slot, kind, route, body_lines + 1);
    return true;
}
bool read_contact(uint32_t session, uint32_t seq, uint32_t attacker, kja_mesh_wire::Contact& c) {
    auto& map = kja_mesh_native::contact_map;
    if (!map.data || !seq) return false;
    if (!kja_mesh_wire::read(map.data->contacts[(seq - 1) % KJA_CB_EVENTS], c)) return false;
    if (c.session != session || c.epoch != combat_stream.state.host_epoch || c.sequence != seq ||
        c.attacker != attacker || c.kind != KJA_CB_SABER || c.shape != kja_mesh_wire::Blade || c.reserved)
        return false;
    for (const auto& p : {c.a, c.b, c.c, c.d})
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return false;
    return true;
}
kja_mesh_native::Actor* actor_of(uint32_t target, uint32_t generation) {
    for (auto& a : kja_mesh_native::actors)
        if (a.id == target && a.generation == generation) return &a;
    return nullptr;
}
void create(uint32_t session, uint32_t seq, bool killed, uint32_t source) {
    if (!sabervfx01::live() || !kja_mesh_native::allowed()) return;
    if (session == last_session && seq == last_seq) return;
    last_session = session;
    last_seq = seq;
    scope();
    const auto& st = combat_stream.state;
    const auto& r = kja_mesh_native::receipts[seq % KJA_CB_EVENTS];
    const bool exact =
        r.session == session && r.sequence == seq && r.attacker == source && r.epoch == st.host_epoch && r.hit.hit;
    kja_mesh_wire::Contact c{};
    const bool contact = read_contact(session, seq, source, c);
    const uint32_t target = exact     ? r.target
                            : contact ? c.target
                                      : 0,
                   generation = exact     ? r.generation
                                : contact ? c.generation
                                          : 0;
    if (!target || target == KJA_ITEM_NONE) {
        skip("no_receipt_or_contact", 0, seq);
        return;
    }
    if (target == st.player_id || kja_companion::party(st, target)) {
        skip("party_target", target, seq);
        return;
    }
    if (dismembered_here(target, generation, seq)) {
        skip("dismembered_here_stump_cap_owns", target, seq);
        return;
    }
    if (!contact || c.target != target || c.generation != generation || (exact && c.qpc != r.qpc)) {
        skip("contact_metadata", target, seq);
        return;
    }
    if (exact) {
        if (auto* a = actor_of(target, generation)) {
            const auto now = kja_cb::now();
            for (unsigned i = 0; i < 2; ++i) {
                const auto& part = a->parts[i];
                if (!part.ready || !part.asset || part.asset->name != r.model ||
                    r.hit.triangle >= part.surface.triangles.size() ||
                    part.surface.triangles[r.hit.triangle].node != r.hit.node || now < part.qpc ||
                    now - part.qpc > 2 * kja_mesh_native::mesh_age_ticks())
                    continue;
                commit(*a, i, r.hit.triangle, r.hit.u, r.hit.v, r.hit.normal, c, session, seq, killed, "receipt");
                return;
            }
        }
    }
    // Late route: no receipt yet (first contact on an uncaptured actor) or its snapshot is gone: test the blade quad
    // later.
    Pending* slot = nullptr;
    for (auto& p : pending)
        if (!p.used) {
            slot = &p;
            break;
        }
    if (!slot) {
        slot = &pending[0];
        for (auto& p : pending)
            if (p.born < slot->born) slot = &p;
    }
    *slot = Pending{};
    slot->used = true;
    slot->killed = killed;
    slot->session = session;
    slot->seq = seq;
    slot->target = target;
    slot->generation = generation;
    slot->attacker = source;
    slot->epoch = st.host_epoch;
    slot->born = kja_cb::now();
    slot->c = c;
}
void resolve_pending() {
    if (!kja_mesh_native::allowed()) return;
    const auto now = kja_cb::now(), freq = kja_cb::frequency();
    for (auto& p : pending) {
        if (!p.used) continue;
        const bool expired = !freq || now < p.born || double(now - p.born) / double(freq) > late_window_s;
        if (p.epoch != combat_stream.state.host_epoch) {
            p = Pending{};
            continue;
        }
        auto* a = actor_of(p.target, p.generation);
        if (a) {
            const MV A{p.c.a.x, p.c.a.y, p.c.a.z}, B{p.c.b.x, p.c.b.y, p.c.b.z}, C{p.c.c.x, p.c.c.y, p.c.c.z},
                D{p.c.d.x, p.c.d.y, p.c.d.z};
            kja_mesh::Hit best;
            unsigned sel = 0;
            for (unsigned i = 0; i < 2; ++i) {
                const auto& part = a->parts[i];
                if (!part.ready || !part.asset || now < part.qpc ||
                    now - part.qpc > 2 * kja_mesh_native::mesh_age_ticks())
                    continue;
                auto h = part.surface.blade_query(A, B, C, D);
                if (h.hit && h.triangle < part.surface.triangles.size() && (!best.hit || h.t < best.t)) {
                    best = h;
                    sel = i;
                }
            }
            if (best.hit) {
                const auto& part = a->parts[sel];
                const auto& t = part.surface.triangles[best.triangle];
                const auto& sv = part.surface.vertices;
                kja_mesh::barycentric(best, sv[t.a], sv[t.b], sv[t.c]);
                const float u = kja_slice13n::clampf(best.u, 0, 1), v = kja_slice13n::clampf(best.v, 0, 1 - u);
                if (!dismembered_here(p.target, p.generation, p.seq))
                    commit(*a, sel, best.triangle, u, v, best.normal, p.c, p.session, p.seq, p.killed, "late");
                else
                    skip("dismembered_here_stump_cap_owns", p.target, p.seq);
                p = Pending{};
                continue;
            }
        }
        if (expired) {
            skip(a ? "late_blade_miss" : "late_not_captured", p.target, p.seq);
            p = Pending{};
        }
    }
}
// draw ------
bool walk(uintptr_t g, uintptr_t part, int parent, unsigned depth, TreeCache& out, double gs) {
    using kja_mesh_native::field;
    if (!part || depth >= 128 || out.count >= 256 || field<uintptr_t>(part, 0x40) != g) return false;
    const uintptr_t node = field<uintptr_t>(part, 4);
    if (!node) return false;
    const auto raw = reinterpret_cast<const char*(__thiscall*)(uintptr_t)>(0x44b350)(node);
    if (!raw) return false;
    char name[65]{};
    bool terminated = false;
    for (unsigned i = 0; i < 64; ++i) {
        if (!kja_mesh_native::read(uintptr_t(raw) + i, name + i, 1)) return false;
        if (!name[i]) {
            terminated = true;
            break;
        }
    }
    if (!terminated || !name[0]) return false;
    kja_pose::PartTRS trs{};
    if (!kja_mesh_native::read(part + 8, &trs, sizeof trs) || !kja_pose::unit_trs(trs) || !(trs.scale > 0))
        return false;
    const unsigned index = out.count++;
    auto& n = out.nodes[index];
    n.hash = fnv_lower(name);
    n.parent = parent;
    n.visible = field<uint8_t>(part, 0x2c) != 0 && (parent < 0 || out.nodes[parent].visible);
    auto local = kja_pose::from_native(trs);
    if (parent < 0) {
        local.p = local.p * gs;
        n.pose = local;
        n.scale = double(trs.scale) * gs;
    } else {
        const auto& up = out.nodes[parent];
        local.p = local.p * up.scale;
        n.pose = kja_pose::mul(up.pose, local);
        n.scale = double(trs.scale) * up.scale;
    }
    if (!std::isfinite(n.scale) || n.scale <= 0 || n.scale > 100 || !kja_pose::finite(n.pose.p)) return false;
    const unsigned count = field<unsigned>(part, 0x34);
    const auto children = field<uintptr_t>(part, 0x30);
    if (count > 128 || (!children && count)) return false;
    for (unsigned k = 0; k < count; ++k) {
        const auto child = field<uintptr_t>(children, 4 * k);
        if (!child || field<uintptr_t>(child, 0x3c) != part || !walk(g, child, int(index), depth + 1, out, gs))
            return false;
    }
    return true;
}
const TreeCache* tree_of(uintptr_t g) {
    using kja_mesh_native::field;
    for (auto& t : trees)
        if (t.gob == g && t.serial == serial) return t.ok ? &t : nullptr;
    auto& t = trees[tree_next++ % 6];
    t.gob = g;
    t.serial = serial;
    t.ok = false;
    t.count = 0;
    const float gs = field<float>(g, 0x1e0);
    if (!std::isfinite(gs) || gs <= 0 || gs > 100) return nullptr; // same bound as MESHCOLL01
    float q[4]{};
    kja_mesh::V gp{};
    if (!kja_mesh_native::read(g + 0xb0, q, 16) || !kja_mesh_native::read(g + 0xa4, &gp, 12)) return nullptr;
    const double norm = double(q[0]) * q[0] + double(q[1]) * q[1] + double(q[2]) * q[2] + double(q[3]) * q[3];
    if (!std::isfinite(norm) || std::abs(norm - 1) > .02 || !kja_mesh::finite(gp)) return nullptr;
    t.world = kja_mesh_native::transform(q, gp);
    if (!walk(g, field<uintptr_t>(g, 0x98), -1, 0, t, double(gs)) || !t.count) return nullptr;
    t.ok = true;
    return &t;
}
// Which Gob shows this line now. Gone != nullptr: retire now; 0 without gone: transient miss. Hidden=true: an
// unpublished DISM04 copy (Gob+0x192 == 0 until DISM04 publishes it): keep the line, draw nothing this frame.
uintptr_t bind_gob(const Line& l, const char*& gone, bool& hidden) {
    using kja_mesh_native::field;
    gone = nullptr;
    hidden = false;
    if (const auto* e = dism_entry(l.target, l.generation)) {
        if (l.sel != 0) {
            gone = "dism_head_gob";
            return 0;
        }
        bool distal = false;
        if (e->profile) {
            const uint32_t j = fnv_lower(e->profile->joint.c_str());
            for (unsigned i = 0; i < l.chain_n; ++i)
                if (l.chain[i] == j) distal = true;
        }
        if (distal) {
            if (!e->part) {
                gone = "dism_distal_no_piece";
                return 0;
            }
            const auto g = kja_dism4_native::visual_gob(e->part);
            hidden = g && !field<uint8_t>(g, 0x192);
            return g;
        }
        if (e->body) {
            const auto g = kja_dism4_native::visual_gob(e->body);
            hidden = g && !field<uint8_t>(g, 0x192);
            return g;
        }
        // subtree route: the native corpse keeps drawing the kept bones
    }
    const auto cc = kja_mesh_native::client(l.target);
    if (!cc || cc != l.cc) {
        gone = "object";
        return 0;
    }
    const auto g = kja_mesh_native::gob(cc, l.sel ? 0xfeu : 0xffu);
    if (g != l.gob || field<uintptr_t>(g, 0x84) != l.model || field<uintptr_t>(g, 0x98) != l.root) {
        gone = "gob_identity";
        return 0;
    }
    return g;
}
bool map_bones(Line& l, uintptr_t g, const TreeCache& t) {
    if (l.cached_gob != g) {
        memset(l.cached, 0xff, sizeof l.cached);
        l.cached_gob = g;
    }
    for (unsigned b = 0; b < l.bones; ++b) {
        const unsigned k = l.cached[b];
        if (k < t.count && t.nodes[k].hash == l.bone[b]) continue;
        l.cached[b] = 0xff;
        for (unsigned n = 0; n < t.count && n < 255; ++n)
            if (t.nodes[n].hash == l.bone[b]) {
                l.cached[b] = uint8_t(n);
                break;
            }
        if (l.cached[b] == 0xff) return false;
    }
    return true;
}
void miss(Line& l) {
    if (++l.misses >= miss_limit) retire(l, "misses");
}
void prepare_impl() {
    for (auto& l : lines) {
        if (!l.used) continue;
        l.drawable = false;
        const char* gone = nullptr;
        bool hidden = false;
        const auto g = bind_gob(l, gone, hidden);
        if (gone) {
            retire(l, gone);
            continue;
        }
        if (!g) {
            miss(l);
            continue;
        }
        if (hidden) {
            l.misses = 0;
            continue;
        }
        const auto* t = tree_of(g);
        if (!t || !map_bones(l, g, *t)) {
            miss(l);
            continue;
        }
        if (!t->nodes[l.cached[l.dom]].visible) {
            l.misses = 0;
            continue;
        } // hidden bone (stealth / DISM pass): keep, do not draw
        bool ok = true;
        for (unsigned k = 0; k < l.samples && ok; ++k)
            for (unsigned j = 0; j < 3 && ok; ++j) {
                const auto& vx = l.v[k][j];
                PV acc{};
                double ws = 0;
                for (unsigned i = 0; i < vx.n; ++i) {
                    const auto& f = vx.inf[i];
                    const auto& nd = t->nodes[l.cached[f.bone]];
                    const PV local{double(f.l[0]) * nd.scale, double(f.l[1]) * nd.scale, double(f.l[2]) * nd.scale};
                    acc = acc + (kja_pose::rotate(nd.pose, local) + nd.pose.p) * double(f.w);
                    ws += f.w;
                }
                if (!(ws > 1e-6))
                    ok = false;
                else {
                    acc = acc * (1 / ws);
                    l.world[k][j] = kja_pose::rotate(t->world, acc) + t->world.p;
                    ok = kja_pose::finite(l.world[k][j]);
                }
            }
        if (!ok) {
            miss(l);
            continue;
        }
        l.misses = 0;
        l.drawable = true;
    }
}
bool prepare() {
    __try {
        prepare_impl();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
void strip(const Line& l, float r, float g, float b, float a, float widen, bool textured) {
    glBegin(GL_QUADS);
    for (unsigned k = 0; k + 1 < l.samples; ++k)
        for (unsigned half = 0; half < 2; ++half) {
            const unsigned order[4][2] = {{k, half}, {k + 1, half}, {k + 1, half + 1}, {k, half + 1}};
            for (const auto& o : order) {
                const unsigned kk = o[0], j = o[1];
                const PV c = l.world[kk][1];
                const PV p = j == 1 ? c : c + (l.world[kk][j] - c) * double(widen);
                if (textured) {
                    glColor4f(r, g, b, a);
                    glTexCoord2f(l.s[kk], j * .5f);
                } else
                    glColor4f(r, g, b, j == 1 ? a * taper(l.s[kk]) : 0.f);
                glVertex3d(p.x, p.y, p.z);
            }
        }
    glEnd();
}
void draw_lines(bool textured) {
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1.f, -2.f); // as the SABERVFX03 cap faces (JKA marks use polygonOffset)
    if (textured)
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, GLsizei(tex_w), GLsizei(tex_h), 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     tex_scorch);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (const auto& l : lines) {
        if (!l.used || !l.drawable) continue;
        const float a = std::min(1.f, scorch(l.age, l.life) * cfg.scorch_gain);
        if (a > .003f) strip(l, .05f, .035f, .03f, a, 1.f, textured);
    }
    if (textured)
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, GLsizei(tex_w), GLsizei(tex_h), 0, GL_RGBA, GL_UNSIGNED_BYTE, tex_glow);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    for (const auto& l : lines) {
        if (!l.used || !l.drawable) continue;
        float r = 1, g = .5f, b = .1f;
        heat_colour(l.age, r, g, b);
        const float level = glow(l.age) * flicker(l.age, l.seed) * cfg.glow_gain * (l.killed ? 1.15f : 1.f);
        for (float left = level; left > .01f; left -= 1) strip(l, r, g, b, std::min(1.f, left), 1.f, textured);
        const float o = onset(l.age) * std::min(2.f, cfg.glow_gain);
        if (o > 0) strip(l, 1, .97f, .88f, std::min(1.f, o), 1.7f, textured);
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
}
void overlay(uintptr_t mi, float dt) {
    if (previous) previous(mi, dt);
    if (GetCurrentThreadId() != game_thread) return;
    if (!cfg.enabled || fault) return;
    scope();
    if (!any_line()) return;
    if (!sabervfx01::live()) {
        last_qpc = 0;
        return;
    } // pause / menu / dialogue: keep the lines, do not age them
    const auto now = kja_cb::now(), freq = kja_cb::frequency();
    const float step =
        last_qpc && freq && now > last_qpc ? float(std::min(.1, double(now - last_qpc) / double(freq))) : 0.f;
    last_qpc = now;
    ++serial;
    resolve_pending();
    bool draw = false;
    for (auto& l : lines) {
        if (!l.used) continue;
        l.age += step;
        if (l.age >= l.life) {
            l = Line{};
            continue;
        }
        draw = true;
    }
    if (!draw || !wglGetCurrentContext()) return;
    if (!prepare()) {
        fault = true;
        clear();
        log("SLICE13N fault v001 where=prepare feature_disabled=1");
        return;
    }
    unsigned drawable = 0;
    for (const auto& l : lines) drawable += l.used && l.drawable ? 1u : 0u;
    if (!drawable) return;
    GLint vp[4]{};
    glGetIntegerv(GL_VIEWPORT, vp);
    kja_fpmuzzle::Camera cam{};
    if (!gunworld01::camera(vp[2], vp[3], cam)) return;
    const bool textured = kja_sabervfx05_gl::render(cam, [&](kja_sabervfx05_gl::Texture& texture) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, texture.id);
        draw_lines(true);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);
    });
    if (!textured) {
        GLint mode = GL_MODELVIEW;
        glGetIntegerv(GL_MATRIX_MODE, &mode);
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadMatrixd(cam.clip.m);
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();
        glDisable(GL_LIGHTING);
        glDisable(GL_FOG);
        glDisable(GL_TEXTURE_2D);
        glDisable(GL_CULL_FACE);
        glDisable(GL_ALPHA_TEST);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        draw_lines(false);
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(mode);
        glPopAttrib();
    }
    if (draw_route != int(textured)) {
        draw_route = int(textured);
        log("SLICE13N draw v001 route=%s lines=%u", textured ? "textured_scoped" : "untextured_fallback", drawable);
    }
}
void feedback(uint32_t session, uint32_t seq, kja_vec3 p, unsigned result, int damage, bool killed, uint32_t source,
              unsigned hand, uint32_t target) {
    if (previous_feedback)
        previous_feedback(session, seq, p, result, damage, killed, source, hand,
                          target); // SABERVFX01 verdict first, unchanged
    if (!cfg.enabled || fault || GetCurrentThreadId() != game_thread) return;
    __try {
        create(session, seq, killed, source);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
        clear();
        log("SLICE13N fault v001 where=create feature_disabled=1");
    }
}
float number(const wchar_t* ini, const wchar_t* key, const wchar_t* fallback, float lo, float hi) {
    wchar_t text[48]{};
    GetPrivateProfileStringW(L"kja", key, fallback, text, 48, ini);
    return clampf(float(wcstod(text, nullptr)), lo, hi);
}
void configure(const wchar_t* ini) {
    cfg = Config{};
    cfg.enabled = GetPrivateProfileIntW(L"kja", L"slice13n", 1, ini) != 0;
    cfg.per_body = unsigned(std::clamp<int>(int(GetPrivateProfileIntW(L"kja", L"slice13n_per_body", 8, ini)), 1, 16));
    cfg.life_s = number(ini, L"slice13n_life_s", L"25", 5, 60);
    cfg.length_cm = number(ini, L"slice13n_length_cm", L"16", 6, 30);
    cfg.width_cm = number(ini, L"slice13n_width_cm", L"3", 1, 6);
    cfg.glow_gain = number(ini, L"slice13n_glow_gain", L"1", 0, 2);
    cfg.scorch_gain = number(ini, L"slice13n_scorch_gain", L"1", 0, 2);
    cfg.kill_scale = number(ini, L"slice13n_kill_scale", L"1.3", 1, 2);
    cfg.lift_mm = number(ini, L"slice13n_lift_mm", L"3", 1, 10);
    if (!tex_ready) {
        build_scorch(tex_scorch);
        build_glow(tex_glow);
        tex_ready = true;
    }
    fault = false;
    clear();
    scoped = false;
    skip_last[0] = retire_last[0] = 0;
    draw_route = -1;
    last_session = last_seq = 0;
    if (!hooked) {
        previous = kja_hud02::runtime.overlay;
        kja_hud02::runtime.overlay = overlay;
        hooked = true;
    }
    if (combat_stream.saber_feedback != feedback) {
        previous_feedback = combat_stream.saber_feedback;
        combat_stream.saber_feedback = feedback;
    }
    log("SLICE13N config v001 enabled=%d life_s=%.1f per_body=%u length_cm=%.1f width_cm=%.1f glow=%.2f scorch=%.2f kill_scale=%.2f lift_mm=%.1f pool=%u route=bridge_strip_conformed_skinned attach=hit_bone_skin_influences source=meshcoll_receipt+blade_quad late=%.2fs dism=stump_cap_owns_hit,limb_follows tex=procedural_%ux%u first_person=unchanged chained_after=%s",
        int(cfg.enabled), cfg.life_s, cfg.per_body, cfg.length_cm, cfg.width_cm, cfg.glow_gain, cfg.scorch_gain,
        cfg.kill_scale, cfg.lift_mm, pool_cap, late_window_s, tex_w, tex_h,
        previous_feedback ? "SABERVFX01_verdict" : "none");
}
}

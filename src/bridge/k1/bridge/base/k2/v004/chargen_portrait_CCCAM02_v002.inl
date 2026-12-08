// Included inside kja_chargen5, after the qualified portrait GUI and model accessors.
namespace camera_math = kja_cccam02;
using camera_math::V3;
using camera_math::Q4;

inline uintptr_t attach_translate(uintptr_t cam) {
    const auto fn = at<uintptr_t>(at<uintptr_t>(cam), 0x80);
    return fn == va(0x481a40) ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(fn)(cam, 0x3ea) : 0;
}
inline bool hook_pose(uintptr_t follow, V3& pos, Q4& q) {
    const auto part = follow ? at<uintptr_t>(follow, 0x18) : 0;
    if (!part) return false;
    const auto fn = at<uintptr_t>(at<uintptr_t>(part), 0xc);
    if (fn != va(0x457510)) return false;
    reinterpret_cast<void(__thiscall*)(uintptr_t, V3*, Q4*)>(fn)(part, &pos, &q);
    return camera_math::finite(pos) && camera_math::normalize(q);
}
inline uintptr_t preview_gob(uintptr_t cc, int slot) {
    if (!cc || at<uintptr_t>(at<uintptr_t>(cc), 0x98) != va(0x7747d0)) return 0;
    return preview_model_slot(cc, slot, 0); // read only, never force a pending appearance
}
inline bool named_point(uintptr_t gob, const char* name, V3& p) {
    if (!gob) return false;
    const auto fn = at<uintptr_t>(at<uintptr_t>(gob), 0x98);
    return fn == va(0x462b90) &&
           reinterpret_cast<int(__thiscall*)(uintptr_t, const char*, V3*, Q4*)>(fn)(gob, name, &p, nullptr) &&
           camera_math::finite(p);
}
// 0045D030/0045C810 walk Gob+98 and Part+30/+34. Stock vertex bounds map a GL
// buffer and skip some part types. Use the loaded PC MDL mesh boxes for skins as well as regular meshes. Sample the
// current Part poses before portrait Draw so same-Gob hair swaps, references and idle motion do not reuse a stale box.
// 00513620 relocates the CPU float3 vertex array (+1A0) and 32-byte MDL faces
// (+58). Cache directional extrema of face-referenced vertices at an appearance change. Boxes still protect framing
// when a model has no usable inline vertices.
struct MeshSupport {
    uintptr_t node = 0, vertices = 0, faces = 0;
    unsigned count = 0, triangles = 0;
    V3 point[50]{};
    bool ready = false;
};
struct SupportCache {
    uintptr_t panel = 0;
    uint64_t generation = 0;
    MeshSupport meshes[64]{};
    unsigned used = 0;
    void reset(uintptr_t p, uint64_t g) {
        panel = p;
        generation = g;
        used = 0;
    }
};
inline SupportCache support_cache;
inline const std::array<V3, 50>& support_directions() {
    static const auto dirs = []() {
        std::array<V3, 50> a{};
        for (int i = 0; i < 24; ++i) {
            float angle = i * 15.f * camera_math::deg;
            a[i] = {std::cos(angle), std::sin(angle), 0};
            if (i < 12) {
                angle *= 2.f;
                const float x = .30f * std::cos(angle), y = .30f * std::sin(angle);
                a[24 + i] = {x, y, 1};
                a[36 + i] = {x, y, -1};
            }
        }
        a[48] = {0, 0, 1};
        a[49] = {0, 0, -1};
        return a;
    }();
    return dirs;
}
inline bool read_support(MeshSupport& m, camera_math::Box box) {
    if (!m.vertices || !m.faces || !m.count || m.count > 32767 || !m.triangles || m.triangles > 100000) return false;
    const auto& dirs = support_directions();
    __try {
        uint32_t seen[1024]{};
        float best[50];
        std::fill_n(best, 50, -1e30f);
        for (unsigned t = 0; t < m.triangles; ++t)
            for (unsigned j = 0; j < 3; ++j) {
                const unsigned k = at<uint16_t>(m.faces, t * 32 + 26 + j * 2);
                if (k >= m.count) return false;
                const uint32_t bit = 1u << (k % 32);
                if (seen[k / 32] & bit) continue;
                seen[k / 32] |= bit;
                const auto p = at<V3>(m.vertices, k * sizeof(V3));
                if (!camera_math::finite(p) || p.x < box.lo.x - .01f || p.y < box.lo.y - .01f ||
                    p.z < box.lo.z - .01f || p.x > box.hi.x + .01f || p.y > box.hi.y + .01f || p.z > box.hi.z + .01f)
                    return false;
                for (unsigned i = 0; i < 50; ++i) {
                    const float s = camera_math::dot(p, dirs[i]);
                    if (s > best[i]) {
                        best[i] = s;
                        m.point[i] = p;
                    }
                }
            }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline const MeshSupport* mesh_support(uintptr_t node, camera_math::Box box) {
    const auto verts = at<uintptr_t>(node, 0x1a0), faces = at<uintptr_t>(node, 0x58);
    const unsigned count = at<uint16_t>(node, 0x180), triangles = at<uint32_t>(node, 0x5c);
    for (unsigned i = 0; i < support_cache.used; ++i) {
        const auto& m = support_cache.meshes[i];
        if (m.node == node && m.vertices == verts && m.faces == faces && m.count == count && m.triangles == triangles)
            return m.ready ? &m : nullptr;
    }
    if (support_cache.used >= 64) return nullptr;
    auto& m = support_cache.meshes[support_cache.used++];
    m = {node, verts, faces, count, triangles};
    m.ready = read_support(m, box);
    return m.ready ? &m : nullptr;
}
struct PartBounds {
    camera_math::Outline outline, visible;
    unsigned visited = 0;
    bool missing_support = false;
    bool visit(uintptr_t part, float parent_scale, unsigned depth) {
        if (!part || depth >= 64 || ++visited > 2048) return false;
        const auto vt = at<uintptr_t>(part), node = at<uintptr_t>(part, 4);
        if (at<uintptr_t>(vt, 0x10) != va(0x455800)) return false;
        const float scale = parent_scale * at<float>(part, 0x24);
        if (!std::isfinite(scale) || std::fabs(scale) > 16.f) return false;
        const auto flags = node ? at<uint16_t>(node) : 0;
        if ((flags & 0x21) == 0x21 && at<uint8_t>(node, 0x189) && at<uint16_t>(node, 0x180) &&
            at<uint32_t>(node, 0x5c)) {
            const camera_math::Box local{at<V3>(node, 0x64), at<V3>(node, 0x70)};
            const auto size = camera_math::sub(local.hi, local.lo);
            if (!camera_math::finite(size) || size.x < 0 || size.y < 0 || size.z < 0) return false;
            V3 pos{};
            Q4 q{};
            const auto pose = at<uintptr_t>(vt, 0xc);
            if (pose != va(0x457510)) return false;
            reinterpret_cast<void(__thiscall*)(uintptr_t, V3*, Q4*)>(pose)(part, &pos, &q);
            if (!camera_math::finite(pos) || !camera_math::normalize(q)) return false;
            const auto* support = mesh_support(node, local);
            if (!support) missing_support = true;
            for (unsigned i = 0; i < 8; ++i) {
                const auto v = camera_math::mul(camera_math::corner(local, i), scale);
                const auto world = camera_math::add(pos, camera_math::rotate(q, v));
                if (!camera_math::finite(world)) return false;
                outline.add_point(world);
                if (!support) visible.add_point(world);
            }
            if (support)
                for (auto p : support->point)
                    visible.add_point(camera_math::add(pos, camera_math::rotate(q, camera_math::mul(p, scale))));
        }
        if ((flags & 0x11) == 0x11 && vt == va(0x98b1ac)) {
            // CreateReferenceGobsRecursive 00461EF0 attaches the child Gob at PartReference+4C.
            const auto ref = at<uintptr_t>(part, 0x4c);
            if (ref && !visit(at<uintptr_t>(ref, 0x98), at<float>(ref, 0x1e0), depth + 1)) return false;
        }
        const int count = at<int>(part, 0x34);
        const auto children = at<uintptr_t>(part, 0x30);
        if (count < 0 || count > 512 || (count && !children)) return false;
        for (int i = 0; i < count; ++i)
            if (!visit(at<uintptr_t>(children, unsigned(i) * 4), scale, depth + 1)) return false;
        return true;
    }
    bool model(uintptr_t gob) { return gob && visit(at<uintptr_t>(gob, 0x98), at<float>(gob, 0x1e0), 0); }
};
inline bool body_framed(uintptr_t panel) {
    const auto c = controls_for(panel);
    return c && c->camera.body;
}
inline const char* spin_anchor(uintptr_t cc, bool body, V3 root, V3& pivot) {
    const auto model = preview_gob(cc, 0xff);
    const char* source = "rootdummy";
    bool found = false;
    if (!body) {
        source = "headhook";
        found = named_point(model, source, pivot);
        if (!found) {
            source = "neck_g";
            found = named_point(preview_gob(cc, 0xfe), source, pivot);
        }
        if (!found) {
            source = "head_g";
            found = named_point(model, source, pivot);
        }
    }
    if (!found) {
        source = "rootdummy";
        found = named_point(model, source, pivot);
    }
    if (!found || std::hypot(pivot.x - root.x, pivot.y - root.y) > .6f) {
        pivot = root;
        source = "root";
    }
    pivot.z = root.z;
    return source;
}
// Mirror the scene re-add in Draw 00918730 before it can reset the offset inside the render. Resolve current objects
// before every call. Never attach a non-portrait camera or cache a write target.
inline bool sync_scene(uintptr_t cc, uintptr_t gob, uintptr_t p) {
    const auto scene = at<uintptr_t>(p, panel::view + 0x74);
    if (!scene) return false;
    const auto get = at<uintptr_t>(at<uintptr_t>(gob), 0x104);
    if (get != va(0x459930)) return false;
    auto current = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(get);
    if (current(gob) != scene) {
        const auto set = at<uintptr_t>(at<uintptr_t>(cc), 0x94);
        if (set != va(0x77d840)) return false;
        reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t)>(set)(cc, scene);
    }
    return current(gob) == scene;
}
inline void apply_shot(uintptr_t cam, uintptr_t follow, V3 offset, V3 pos, Q4 q, float fov) {
    at<V3>(follow, 0x3c) = offset;
    at<uint32_t>(follow, 0x48) = 1;
    const auto vt = at<uintptr_t>(cam);
    V3 tmp{};
    Q4 rot{};
    reinterpret_cast<V3*(__thiscall*)(uintptr_t, V3*, V3)>(at<uintptr_t>(vt, 0x18))(cam, &tmp, pos);
    reinterpret_cast<Q4*(__thiscall*)(uintptr_t, Q4*, Q4)>(at<uintptr_t>(vt, 0x1c))(cam, &rot, q);
    reinterpret_cast<void(__thiscall*)(uintptr_t, float)>(at<uintptr_t>(vt, 0x44))(cam, fov);
}
inline bool owns_camera(uintptr_t p, const CameraSave& s) {
    if (!s.cam || at<uintptr_t>(p) != va(addr::portrait_vt) || at<uintptr_t>(p, panel::camera) != s.cam ||
        at<uintptr_t>(p, panel::creature) != s.cc || at<uint32_t>(s.cc, creature::actor) != s.actor)
        return false;
    return attach_translate(s.cam) == s.follow;
}
inline bool restore_native_shot(uintptr_t p, const CameraSave& s) {
    if (s.active && owns_camera(p, s)) {
        // Native Draw/RefreshPortraitPreview use (0,current CAMERAHOOK height,0) in local space. Rebuild this exact
        // current pose; a snapshot from another appearance could be stale.
        const float h = reinterpret_cast<float(__thiscall*)(uintptr_t)>(at<uintptr_t>(at<uintptr_t>(s.cc), 0xd8))(s.cc);
        V3 hp{};
        Q4 q{};
        if (std::isfinite(h) && hook_pose(s.follow, hp, q)) {
            const V3 local{0, h, 0}, offset = camera_math::rotate(q, local);
            apply_shot(s.cam, s.follow, offset, camera_math::add(hp, offset), q, s.lens);
            at<V3>(s.follow, 0x3c) = local;
            at<uint32_t>(s.follow, 0x48) = 0;
            return true;
        }
    }
    return false;
}
inline void release_shot(uintptr_t p, CameraSave& s) {
    restore_native_shot(p, s);
    s = CameraSave{};
}
inline camera_math::Rect frame_rect(uintptr_t c) {
    const auto r = rect_of(c);
    return {r.x, r.y, r.w, r.h};
}
inline bool refresh_shot(uintptr_t p, CameraSave& s) {
    // A combined-body descriptor can stay unchanged when focus switches, so a cached successful preview need not call
    // NativeIO::framing at all.
    const bool view_body =
        Session::body_axis(session.focus) || (session.extra_host && session.extra_host->body(session.focus));
    if (s.view.request(view_body)) s.report = true;
    s.body = view_body;
    const auto cc = at<uintptr_t>(p, panel::creature), cam = at<uintptr_t>(p, panel::camera);
    if (!cc || !cam || at<uintptr_t>(cam) != va(0x98c45c)) return false;
    const auto follow = attach_translate(cam);
    V3 hook{};
    Q4 q{};
    if (!follow || !hook_pose(follow, hook, q)) return false;

    const uint32_t actor = at<uint32_t>(cc, creature::actor);
    if (s.cam != cam || s.cc != cc || s.actor != actor || s.follow != follow) {
        const bool body = s.body;
        const auto view = s.view;
        s = CameraSave{};
        s.body = body;
        s.view = view;
        s.requested = true;
        const auto fn = at<uintptr_t>(at<uintptr_t>(cam), 0x48);
        s.lens = reinterpret_cast<float(__thiscall*)(uintptr_t)>(fn)(cam);
        if (!std::isfinite(s.lens) || std::fabs(s.lens - camera_math::native_fov) > .1f) return false;
        s.cam = cam;
        s.cc = cc;
        s.actor = actor;
        s.follow = follow;
    }
    const auto body = preview_gob(cc, 0xff), head = preview_gob(cc, 0xfe);
    if (!body || !sync_scene(cc, body, p)) return false;
    if (s.dirty || body != s.main || head != s.head || support_cache.panel != p ||
        support_cache.generation != controls_for(p)->generation) {
        support_cache.reset(p, controls_for(p)->generation);
        s.main = body;
        s.head = head;
        s.dirty = false;
        s.report = true;
    }
    const auto view = frame_rect(p + panel::view);
    camera_math::Window w{};
    if (!camera_math::window(view, frame_rect(p + panel::bevel_t), frame_rect(p + panel::bevel_b), w)) return false;
    PartBounds bounds;
    if ((s.body && !bounds.model(body)) || (head && !bounds.model(head))) return false;
    bounds.outline.finish();
    bounds.visible.finish();
    // Do not let an unavailable support array silently restore an inflated box fit. Retain the last qualified shot, or
    // fail open to native framing.
    if (bounds.missing_support || !bounds.visible.count || !camera_math::valid(bounds.visible.bounds)) return false;
    // Some released native heads have zero-inflated stored boxes. Actual face-referenced support points must own both
    // target and fitting extent.
    const auto& box = bounds.visible.bounds;
    V3 target = camera_math::mul(camera_math::add(box.lo, box.hi), .5f);
    if (s.body) {
        const V3 root = at<V3>(cc, 0x24);
        V3 axis{};
        spin_anchor(cc, true, root, axis);
        target.x = axis.x;
        target.y = axis.y;
    }
    const auto e = bounds.visible.extent(target);
    if (s.report && !s.body) {
        const float height =
            reinterpret_cast<float(__thiscall*)(uintptr_t)>(at<uintptr_t>(at<uintptr_t>(cc), 0xd8))(cc);
        const V3 native = camera_math::add(hook, camera_math::rotate(q, {0, height, 0}));
        s.head_depth = camera_math::dot(camera_math::sub(target, native), camera_math::rotate(q, {0, 0, -1}));
    }
    camera_math::Shot shot{};
    const float aspect = float(view.w) / view.h;
    // Auto-fit once on entry to a head/body mode. Model refresh, yaw and idle motion may recenter the silhouette but
    // must not change its zoom.
    if (!s.view.fitted) {
        if (!camera_math::frame(target, q, w, aspect, s.lens, e, s.body ? 0.f : s.head_depth, shot)) return false;
    } else if (!camera_math::frame_distance(target, q, w, aspect, s.lens, s.view.distance, shot))
        return false;
    if (!camera_math::centre_outline(shot, bounds.visible, q, w, aspect, s.lens)) return false;
    if (!s.view.fitted && !s.view.fit(shot.distance)) return false;
    const V3 offset = camera_math::sub(shot.camera, hook);
    apply_shot(cam, follow, offset, shot.camera, q, s.lens);
    s.offset = offset;
    s.applied_body = s.body;
    s.applied_distance = shot.distance;
    if (s.report || s.refused)
        notef(
            "CCCAM02 v003 frame mode=%s actor=%u window=(%.4f %.4f %.4f %.4f) target=(%.4f %.4f %.4f) depth=%.4f lens=%.4f",
            s.body ? "body" : "head", actor, w.cx, w.cy, w.wf, w.hf, target.x, target.y, target.z, shot.distance,
            s.lens);
    s.active = true;
    s.report = false;
    s.refused = false;
    return true;
}
inline bool update_shot_raw(uintptr_t p) {
    auto c = controls_for(p);
    if (!c || at<uintptr_t>(p) != va(addr::portrait_vt)) return true;
    auto& s = c->camera;
    if (!s.requested) return true;
    if (session.phase != Phase::previewing || session.original.identity.panel != p ||
        session.original.identity.generation != c->generation ||
        session.original.identity.creature != at<uintptr_t>(p, panel::creature) ||
        !session.original.identity.creature ||
        session.original.identity.actor != at<uint32_t>(session.original.identity.creature, creature::actor)) {
        release_shot(p, s);
        return true;
    }
    if (!refresh_shot(p, s)) {
        bool held = false;
        // A rejected close wheel step or transient model rebuild retains the last qualified shot in EITHER view. A
        // genuine mode switch still refits.
        if (s.active && s.applied_body == s.body && s.view.fitted && owns_camera(p, s)) {
            s.view.distance = s.applied_distance;
            V3 hook{};
            Q4 q{};
            if (hook_pose(s.follow, hook, q)) {
                apply_shot(s.cam, s.follow, s.offset, camera_math::add(hook, s.offset), q, s.lens);
                held = true;
            }
        }
        bool restored = false;
        // A mode change may have re-added the same combined model to the scene. Native Draw then need not reset our
        // absolute follow offset. Restore the CURRENT qualified native pose before yielding to native framing. Keep
        // view intent so the requested mode can retry on the next Draw.
        if (!held && s.active && owns_camera(p, s)) {
            restored = restore_native_shot(p, s);
            if (restored) {
                s.active = false;
                s.offset = {};
                s.applied_distance = 0;
            } else
                held = true; // Do not claim a native fallback we could not restore.
        }
        if (!s.refused)
            notef("CCCAM02 v003 framing refused; retained=%d native-restored=%d; retry on next portrait Draw",
                  int(held), int(restored));
        s.refused = true;
        // The model can still belong to another scene during a rebuild. With a retained body shot, draw the panel
        // directly this frame so 00918730 cannot replace the offset with a close-up between validation and paint.
        return !held;
    }
    return true;
}
inline bool update_shot(uintptr_t p) {
    if (!on_thread()) return true;
    __try {
        return update_shot_raw(p);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (auto c = controls_for(p))
            if (!c->camera.refused) {
                c->camera.refused = true;
                note("CCCAM02 v002 portrait read refused by SEH");
            }
        return true;
    }
}

// Included by FPWEAP02 after its live-state and arm-length helpers.
kja_fpv01::Root fpv01_root(uintptr_t gob);
extern bool fpclip53_pass;
namespace fpads57 {
using namespace kja_fpads57;
using kja_fpweap02::Camera;

bool enabled = false, zoom_audition = false;
struct Sample {
    uintptr_t gob = 0, model = 0, root = 0;
    uint32_t epoch = 0, object = 0, seen = 0;
    Optic optic{};
    bool stable = false;
} sample;
struct View {
    Camera cam{};
    double aspect = 0, near_m = 0, fov = 0, blend = 0;
    uint32_t frame = 0, peer = 0;
    bool valid = false, pose_applied = false;
} view;
uint64_t ready_ms = 0;
uint32_t ready_object = 0;

void configure(const wchar_t* ini) {
    enabled = GetPrivateProfileIntW(L"fp_ads", L"enabled", 1, ini) != 0;
    zoom_audition = enabled && GetPrivateProfileIntW(L"fp_ads", L"zoom_audition", 0, ini) != 0;
}

bool part_pose(uintptr_t gob, const char* name, T& pose) {
    using namespace kja_vfx_native;
    kja_vec3 p{};
    float q[4]{};
    if (!vf<int(__thiscall*)(void*, const char*, kja_vec3*, float*)>(gob, 0x98)(ptr(gob), name, &p, q)) return false;
    const double n = double(q[0]) * q[0] + double(q[1]) * q[1] + double(q[2]) * q[2] + double(q[3]) * q[3];
    if (!kja::finite(p) || !std::isfinite(n) || std::abs(n - 1) > .02) return false;
    pose = quaternion(q[1], q[2], q[3], q[0]);
    pose.p = {p.x, p.y, p.z};
    return true;
}

void measure() {
    if (!enabled || !fpweap02_live() || !root_gob || pose_stream.cache.gob != root_gob || !pose_stream.state ||
        (strcmp(pose_stream.state, "written") && strcmp(pose_stream.state, "blended")))
        return;
    const auto object = fpweap02.axis_object[1];
    if (!object || object != polled_equipment.right.object_id || !fpweap02.axis[1].valid) return;
    Sample next{};
    __try {
        using namespace kja_vfx_native;
        const auto cc = creature(client());
        kja_vec3 muzzle_pos{};
        const char* hook = nullptr;
        next.gob = muzzle(cc, object, false, muzzle_pos, hook, nullptr, true);
        if (!next.gob) return;
        const auto gr = fpv01_root(next.gob);
        if (!gr.model || !gr.part || !gr.node) return;
        next.model = gr.model;
        next.root = gr.part;
        T live_eye, reticle;
        if (!part_pose(next.gob, "kja_adseye", live_eye)) return;
        if (part_pose(next.gob, "kja_scope_reticle", reticle))
            next.optic.sight = Sight::scope;
        else if (part_pose(next.gob, "kja_holo", reticle))
            next.optic.sight = Sight::holo;
        else if (part_pose(next.gob, "kja_iron_rear", reticle))
            next.optic.sight = Sight::iron;
        else
            return;
        T hand;
        const int end = pose_stream.arm_end(1);
        if (end < 0 || !pose_stream.live_model(end, hand)) return;
        const auto& p = *reinterpret_cast<const kja_vec3*>(root_gob + 0xa4);
        const auto* q = reinterpret_cast<const float*>(root_gob + 0xb0);
        const double n = double(q[0]) * q[0] + double(q[1]) * q[1] + double(q[2]) * q[2] + double(q[3]) * q[3];
        if (!kja::finite(p) || !std::isfinite(n) || std::abs(n - 1) > .02) return;
        T body = quaternion(q[1], q[2], q[3], q[0]);
        body.p = {p.x, p.y, p.z};
        const T ih = inverse(mul(body, hand));
        const T eye_local = mul(ih, live_eye);
        next.optic.eye = eye_local.p;
        next.optic.forward = rotate(eye_local, {0, 1, 0});
        next.optic.up = rotate(eye_local, {0, 0, 1});
        next.optic.reticle = mul(ih, reticle).p;
        if (!valid(next.optic)) return;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    next.epoch = module_rt.epoch;
    next.object = object;
    next.seen = frame;
    const bool same = next.gob == sample.gob && next.model == sample.model && next.root == sample.root &&
                      next.epoch == sample.epoch && next.object == sample.object &&
                      next.optic.sight == sample.optic.sight;
    if (same && next.seen == sample.seen) return;
    next.stable = same && next.seen - sample.seen <= 2u && length(next.optic.eye - sample.optic.eye) <= .003 &&
                  length(next.optic.reticle - sample.optic.reticle) <= .003 &&
                  dot(next.optic.forward, sample.optic.forward) > .9999 && dot(next.optic.up, sample.optic.up) > .9999;
    if (next.stable && sample.stable) next.optic = sample.optic; // hold calibrated eye relief
    if (next.stable && !sample.stable)
        log("FPADS57 live eye object=%08x class=%u relief_m=%.4f", object, unsigned(next.optic.sight),
            dot(next.optic.reticle - next.optic.eye, next.optic.forward));
    sample = next;
}

float prepare(const kja_ja_block& j, kja_vec3 eye, float base, float aspect, float near_m, bool first) {
    view = {};
    const bool fresh = frame - sample.seen <= 2u;
    const bool ready = enabled && first && fpweap02_live() && fpweap02.frame == frame &&
                       fpweap02_reason == kja_fpweap02::Gate::ok && input02_drawn && !fpclip53_pass &&
                       !kja_freelook_bridge02::enabled && fpweap02.pres.base == kja_fpweap02::State::ready &&
                       fpweap02.solve_out.weight >= .999 && sample.stable && fresh && sample.epoch == module_rt.epoch &&
                       sample.object == fpweap02.axis_object[1] && sample.object == polled_equipment.right.object_id &&
                       kja_ads57::aim_weapon_class() == polled_equipment.right.weapon_class;
    if (!ready) {
        ready_ms = 0;
        ready_object = 0;
        return base;
    }
    const auto now = GetTickCount64();
    if (!ready_ms || ready_object != sample.object) {
        ready_ms = now;
        ready_object = sample.object;
    }
    const double blend = std::min(weight(kja_ads57::aim_weight()), weight(double(now - ready_ms) / 120));
    if (blend <= 0) return base;
    const auto& c = fpweap02.view;
    const Camera camera{{eye.x, eye.y, eye.z}, c.fwd, c.left, c.up};
    if (!kja_fpweap02::valid(camera) || !(aspect > 0)) return base;
    const float fov = float(lens(base, sample.optic.sight, blend, zoom_audition));
    view = {camera, aspect, near_m, fov, blend, frame, j.frame, true};
    return fov;
}

void apply(kja_pose::ArmOverride& arms, uint32_t render_frame, uint32_t peer) {
    if (!view.valid || view.frame != render_frame || view.peer != peer || !arms.use[1] || !arms.rotate[1]) return;
    T original, next;
    if (!frame_to_frame(arms.barrel[1], arms.up[1], arms.aim[1], arms.aim_up[1], original)) return;
    original.p = arms.hand[1];
    const auto& c = view.cam;
    if (!hand_target(sample.optic, c.pos, c.fwd, c.up, original, view.blend, view.near_m, next)) return;
    const double reach = fpweap02_arm_length(1);
    if (!(reach > 0) || length(next.p - arms.root[1]) > reach * std::clamp(arms.reach, .5, .999)) return;
    if (arms.use[0] && kja_fpweap02::two_handed(fpweap02.pres.shown.family)) {
        const T delta = mul(next, inverse(original));
        arms.hand[0] = delta.p + rotate(delta, arms.hand[0]);
        arms.aim[0] = rotate(delta, arms.aim[0]);
        arms.aim_up[0] = rotate(delta, arms.aim_up[0]);
    }
    arms.hand[1] = next.p;
    arms.aim[1] = rotate(next, arms.barrel[1]);
    arms.aim_up[1] = rotate(next, arms.up[1]);
    view.pose_applied = true;
}

// Appended mount roots only. The mask is temporary and tied to the native draw/shadow stack frame. Copies of unmodified
// weapons have no marker or roots. FPADS57 square holo: its additive reticle is a separate top-level node, masked like
// the frame. The K1 round-optic pistol's own parts. Its frame hides with the other sight parts; its stock stays drawn
// except in the aimed colour pass, where the world shows through the optic.
constexpr const char* mounts[] = {"kja_iron_rear", "kja_iron_front", "kja_holo",     "kja_scope_reticle",
                                  "kja_holo_ret",  "kja_p57_frame",  "kja_p57_stock"};
constexpr unsigned mount_count = sizeof(mounts) / sizeof(mounts[0]);
constexpr unsigned sight_count = 5, pistol_frame = 5, pistol_stock = 6;
const char* reticle_name(Sight sight) {
    return sight == Sight::scope ? "kja_scope_reticle" : sight == Sight::holo ? "kja_holo" : "kja_iron_rear";
}
struct DrawMask {
    uintptr_t gob = 0, root = 0, model = 0, bp = 0;
    uintptr_t parts[mount_count]{}, nodes[mount_count]{};
    uint8_t saved[mount_count]{}, written[mount_count]{};
};
DrawMask masks[2][8]{};
uintptr_t optic_pass = 0; // The aimed colour pass whose round-optic stock is masked
bool optic_shown = false;
uintptr_t owned_mount(uintptr_t root, uintptr_t gob, unsigned index) {
    const auto part = find_part(root, mounts[index], 0);
    return part && *reinterpret_cast<const uintptr_t*>(part + 0x40) == gob ? part : 0;
}
uint8_t& mount_visibility(uintptr_t part) {
    return *reinterpret_cast<uint8_t*>(part + 0x2c);
}
void mask_write(DrawMask& tx, unsigned index, uintptr_t part, uint8_t next) {
    auto& visibility = mount_visibility(part);
    if (visibility == next) return;
    tx.nodes[index] = *reinterpret_cast<const uintptr_t*>(part + 4);
    tx.parts[index] = part;
    tx.saved[index] = visibility;
    tx.written[index] = next;
    visibility = next;
}

void mask_begin(uintptr_t gob, uintptr_t bp, bool shadow) {
    if (!gob || !bp) return;
    __try {
        const auto root = fpv01_root(gob);
        if (!root.model || !root.part) return;
        const auto* name = reinterpret_cast<const char*>(root.model + 8);
        if ((name[0] != 'w' && name[0] != 'W') || name[1] != '_' || !find_part(root.part, "kja_adseye", 0)) return;
        // Only the K1 round-optic pistol carries kja_p57 parts (pinned by model name, as in the K1 GAME790 unit).
        const bool pistol = !_stricmp(name, "w_blstrpstl_001");
        const auto stock = pistol ? owned_mount(root.part, gob, pistol_stock) : 0;
        const auto frame_part = pistol ? owned_mount(root.part, gob, pistol_frame) : 0;
        const bool candidate = stock || frame_part;
        if (!enabled && !candidate) return; // fp_ads off: other weapons untouched; the optic frame still hides
        if (enabled && !shadow && view.pose_applied && view.frame == frame && sample.gob == gob &&
            sample.root == root.part && sample.model == root.model && view.blend > .02) {
            T actual;
            const auto& c = view.cam;
            if (part_pose(gob, reticle_name(sample.optic.sight), actual) &&
                on_screen(actual.p, c.pos, c.fwd, c.left, c.up, view.fov, view.aspect, view.near_m)) {
                if (!candidate) return;
                // Looking through the round optic (reticle centred): mask only the stock, keep frame + reticle.
                const auto delta = actual.p - c.pos;
                const double depth = dot(delta, c.fwd);
                const auto reticle = owned_mount(root.part, gob, 3);
                if (!optic_pass && stock && frame_part && reticle && mount_visibility(stock) &&
                    mount_visibility(frame_part) && mount_visibility(reticle) && sample.optic.sight == Sight::scope &&
                    view.blend >= .999 && depth > 0 && std::abs(dot(delta, c.left)) <= depth * .018 &&
                    std::abs(dot(delta, c.up)) <= depth * .018 && fpweap02_live() && sample.stable &&
                    sample.epoch == module_rt.epoch && frame - sample.seen <= 2u &&
                    sample.object == polled_equipment.right.object_id && sample.object == fpweap02.axis_object[1]) {
                    for (auto& tx : masks[0])
                        if (!tx.bp) {
                            tx.gob = gob;
                            tx.root = root.part;
                            tx.model = root.model;
                            tx.bp = bp;
                            mask_write(tx, pistol_stock, stock, 0);
                            optic_pass = bp;
                            if (!optic_shown) {
                                optic_shown = true;
                                log("K1OPTIC60 optic pass begin model=w_blstrpstl_001 object=%08x", sample.object);
                            }
                            return;
                        }
                }
            }
        }
        if (candidate && !shadow && optic_shown) {
            optic_shown = false;
            log("K1OPTIC60 optic pass end");
        }
        for (auto& tx : masks[shadow])
            if (!tx.bp) {
                tx.gob = gob;
                tx.root = root.part;
                tx.model = root.model;
                tx.bp = bp;
                for (unsigned i = 0; i < (pistol ? pistol_stock : sight_count);
                     ++i) { // The pistol adds its frame, never its stock
                    const auto part = owned_mount(root.part, gob, i);
                    if (part) mask_write(tx, i, part, 0);
                }
                // A shadow pass nested inside the aimed colour pass sees the stock (restored for that pass only).
                if (shadow && stock && !mount_visibility(stock)) {
                    const auto node = *reinterpret_cast<const uintptr_t*>(stock + 4);
                    for (const auto& color : masks[0])
                        if (color.bp && color.bp == optic_pass && color.gob == gob && color.root == root.part &&
                            color.model == root.model && color.parts[pistol_stock] == stock &&
                            color.nodes[pistol_stock] == node) {
                            mask_write(tx, pistol_stock, stock, color.saved[pistol_stock]);
                            break;
                        }
                }
                return;
            }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

void mask_end(uintptr_t bp, bool shadow) {
    if (!bp) return;
    if (!shadow && optic_pass == bp) optic_pass = 0;
    for (auto& tx : masks[shadow])
        if (tx.bp == bp) {
            __try {
                const auto root = fpv01_root(tx.gob);
                if (root.part == tx.root && root.model == tx.model) {
                    for (unsigned i = 0; i < mount_count; ++i)
                        if (tx.parts[i]) {
                            const auto part = owned_mount(root.part, tx.gob, i);
                            if (part != tx.parts[i] || *reinterpret_cast<const uintptr_t*>(part + 4) != tx.nodes[i])
                                continue;
                            auto& visibility = mount_visibility(part);
                            if (visibility == tx.written[i]) visibility = tx.saved[i]; // Undo only what this pass wrote
                        }
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) {}
            tx = {};
            return;
        }
}
}

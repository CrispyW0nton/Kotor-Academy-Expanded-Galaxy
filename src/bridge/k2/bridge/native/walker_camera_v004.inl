// Included by JR01 immediately after the existing SPEEDER41 camera writer.

namespace walker_telos_camera {
struct Shot {
    kja_vec3 eye, forward, up;
    float horizontal_fov, near_clip;
};
// Frames 61 and 85, dialogue E4 and E5.
constexpr Shot shots[] = {
    {{504.585846f, 255.063675f, 113.333321f}, {0.223079f, -0.973906f, -0.041745f},
     {0.009320f, -0.040691f, 0.999128f}, 59.000001f, 0.07999999821186066f},
    {{503.923920f, 262.436157f, 112.089996f}, {0.127982f, -0.990802f, -0.043957f},
     {0.005631f, -0.043595f, 0.999034f}, 74.999999f, 0.07999999821186066f},
};
struct Pose {
    kja_vec3 eye;
    float rotation[4];
};
static_assert(sizeof(Pose) == 28);
static kja_vec3 cross(kja_vec3 a, kja_vec3 b) {
    return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}
static kja_vec3 unit(kja_vec3 a) {
    const float length = std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z);
    return {a.x/length, a.y/length, a.z/length};
}
static Pose pose(const Shot& shot) {
    kja_ja_block basis{};
    basis.cam_forward = unit(shot.forward);
    basis.cam_left = unit(cross(shot.up, basis.cam_forward));
    basis.cam_up = cross(basis.cam_forward, basis.cam_left);
    Pose result{};
    result.eye = shot.eye;
    camera_quat(basis, result.rotation);
    return result;
}
static bool same(const Pose& a, const Pose& b) {
    return std::memcmp(&a, &b, sizeof(a)) == 0;
}
struct View {
    uintptr_t module, camera;
    uint32_t area, visit;
    Pose* local;
    float* fov;
    float* near_clip;
    kja_vec3* override_eye;
    float* override_rotation;
    volatile uint32_t* override_flag;
};
struct Lease {
    uintptr_t module = 0, camera = 0;
    uint32_t area = 0, visit = 0;
    Pose local_before{}, global_before{}, written{};
    float fov_before = 0.f, near_before = 0.f, written_fov = 0.f, written_near = 0.f;
    uint64_t version = 0;
    uint32_t flag_before = 0;
    bool override_before = false;
    int cut = -1;

    bool same_view(const View& view) const {
        return camera && camera == view.camera && module == view.module &&
               area == view.area && visit == view.visit;
    }
    bool owns_override(const View& view) const {
        return camera && version == camera_override_version && *view.override_flag == 1 &&
               !std::memcmp(view.override_eye, &written.eye, sizeof(written.eye)) &&
               !std::memcmp(view.override_rotation, written.rotation, sizeof(written.rotation));
    }
    void release(const View& view) {
        if (!camera) return;
        const bool same_camera = same_view(view);
        if (same_camera) {
            if (same(*view.local, written)) *view.local = local_before;
            if (*view.fov == written_fov) *view.fov = fov_before;
            if (*view.near_clip == written_near) *view.near_clip = near_before;
        }
        if (owns_override(view)) {
            if (same_camera) {
                *view.override_eye = global_before.eye;
                std::memcpy(view.override_rotation, global_before.rotation, sizeof(global_before.rotation));
            }
            MemoryBarrier();
            *view.override_flag = same_camera ? flag_before : 0;
            override_on = same_camera && override_before;
            ++camera_override_version;
        }
        *this = {};
    }
    void publish(const View& view, const Pose& next, float fov, float near_clip, int next_cut) {
        const bool holding = same_view(view);
        if (!holding || !same(*view.local, written)) local_before = *view.local;
        if (!holding || *view.fov != written_fov) fov_before = *view.fov;
        if (!holding || *view.near_clip != written_near) near_before = *view.near_clip;
        if (!owns_override(view)) {
            global_before.eye = *view.override_eye;
            std::memcpy(global_before.rotation, view.override_rotation, sizeof(global_before.rotation));
            flag_before = *view.override_flag;
            override_before = override_on;
        }
        module = view.module;
        camera = view.camera;
        area = view.area;
        visit = view.visit;
        cut = next_cut;
        written = next;
        written_fov = fov;
        written_near = near_clip;
        version = ++camera_override_version;
        *view.local = written;
        *view.fov = written_fov;
        *view.near_clip = written_near;
        *view.override_eye = written.eye;
        std::memcpy(view.override_rotation, written.rotation, sizeof(written.rotation));
        MemoryBarrier();
        *view.override_flag = 1;
        override_on = true;
    }
};

static void render() {
    namespace classic = kja_bhabil_classic;
    namespace scene = classic::walkseq57;
    static Lease lease;
    static bool fault = false;
    if (!initialized || failed || GetCurrentThreadId() != game_thread) return;
    const int cut = fault ? -1 : scene::approved_camera_cut();
    { // (log only): the camera K2 draws 1 s into each dialogue phase, presented by E4/E5 or not
        static int phase63 = -99; static uint64_t due63 = 0; static unsigned n63 = 0;
        const int st = int(scene::state);
        const bool dlg = scene::camera_dialogue_phase(st) && !_stricmp(classic::module, "233tel");
        if (!dlg) { phase63 = -99; due63 = 0; }
        else if (st != phase63) { phase63 = st; due63 = GetTickCount64() + 1000; }
        else if (due63 && GetTickCount64() >= due63 && n63 < 24) {
            due63 = 0; ++n63;
            __try {
                const uintptr_t m63 = cam_module();
                const uintptr_t c63 = m63 ? *reinterpret_cast<uintptr_t*>(m63+0x40) : 0;
                const uintptr_t vt63 = c63 ? *reinterpret_cast<uintptr_t*>(c63) : 0;
                if (vt63 == 0x98c45c) {
                    const Pose p63 = *reinterpret_cast<const Pose*>(c63+0xa8);
                    log("WALKCAM63 v002 view state=%d presented=%d cut=%d eye=(%.3f,%.3f,%.3f) rot=(%.4f,%.4f,%.4f,%.4f) vfov=%.2f cam_vt=%08x",
                        st, int(lease.camera != 0), cut, double(p63.eye.x), double(p63.eye.y), double(p63.eye.z),
                        double(p63.rotation[0]), double(p63.rotation[1]), double(p63.rotation[2]), double(p63.rotation[3]),
                        double(*reinterpret_cast<const float*>(c63+0x204)), unsigned(vt63));
                } else log("WALKCAM63 v002 view state=%d presented=%d cut=%d cam_vt=%08x (not the K2 camera)", st, int(lease.camera != 0), cut, unsigned(vt63));
            } __except(EXCEPTION_EXECUTE_HANDLER) { log("WALKCAM63 v002 view read fault"); }
        }
    }
    if (cut < 0 && !lease.camera) return;
    __try {
        const uintptr_t mod = cam_module();
        uintptr_t cam = mod ? *reinterpret_cast<uintptr_t*>(mod+0x40) : 0;
        if (cam && *reinterpret_cast<uintptr_t*>(cam) != 0x98c45c) cam = 0;
        const View view{mod, cam, classic::area, classic::visit,
            reinterpret_cast<Pose*>(cam+0xa8), reinterpret_cast<float*>(cam+0x204),
            reinterpret_cast<float*>(cam+0x210), reinterpret_cast<kja_vec3*>(0xa32a58),
            reinterpret_cast<float*>(0xa32a70), reinterpret_cast<volatile uint32_t*>(0xa32a54)};
        if (lease.camera && !lease.same_view(view)) {
            lease.release(view);
            // Never transfer this pass to a replacement camera.
            return;
        }
        const auto dialog = cut >= 0 ? kja_script::read() : kja_script::Sample{};
        { // (log only): why a wanted E4/E5 cut is not presented, logged when the reason changes
            static unsigned last63 = ~0u, n63 = 0;
            if (cut < 0) last63 = ~0u;
            else {
                unsigned m = 0;
                if (!cam) m |= 1u; if (dialog.fault) m |= 2u; if (dialog.no_world) m |= 4u; if (dialog.loading) m |= 8u;
                if (dialog.movie) m |= 0x10u; if (dialog.party) m |= 0x20u; if (dialog.pause) m |= 0x40u;
                if (!dialog.client_dialogue) m |= 0x80u; if (!dialog.server_dialogue) m |= 0x100u;
                if (dialog.player_id != classic::player) m |= 0x200u;
                if (m != last63 && n63 < 40) {
                    ++n63;
                    const uintptr_t raw = mod ? *reinterpret_cast<uintptr_t*>(mod+0x40) : 0;
                    log("WALKCAM63 v002 render cut=%d reject=%03x cam_vt=%08x mode=%u pause_mask=%02x player=%08x/%08x",
                        cut, m, unsigned(raw ? *reinterpret_cast<uintptr_t*>(raw) : 0), unsigned(dialog.mode),
                        unsigned(dialog.pause_mask), unsigned(dialog.player_id), unsigned(classic::player));
                }
                last63 = m;
            }
        }
        if (cut < 0 || !cam || dialog.fault || dialog.no_world || dialog.loading ||
            dialog.movie || dialog.party || dialog.pause || !dialog.client_dialogue ||
            !dialog.server_dialogue || dialog.player_id != classic::player) {
            if (lease.camera) log("WALKCAM57 released area=%08x visit=%u", lease.area, lease.visit);
            lease.release(view);
            return;
        }
        const int width = *reinterpret_cast<int*>(cam+0x220);
        const int height = *reinterpret_cast<int*>(cam+0x224);
        const Shot& shot = shots[cut];
        float aspect63 = width > 0 && height > 0 ? float(width)/height : 0.f;
        if (!(aspect63 > .25f && aspect63 < 6.f)) { // viewport unreadable here: CAM03's default aspect instead of a silent exit
            static unsigned n63v = 0;
            if (n63v < 20) { ++n63v; log("WALKCAM63 v003 viewport w=%d h=%d unusable; aspect fallback 16:9 cut=%d", width, height, cut); }
            aspect63 = 16.f/9.f;
        }
        const float vfov = kja_cam::vertical_fov(shot.horizontal_fov, aspect63);
        if (!(vfov > 1.f && vfov < 170.f)) {
            static unsigned n63r = 0;
            if (n63r < 20) { ++n63r; log("WALKCAM63 v003 vfov reject cut=%d w=%d h=%d hfov=%.2f vfov=%.2f", cut, width, height, double(shot.horizontal_fov), double(vfov)); }
            lease.release(view);
            return;
        }
        if (cut != lease.cut)
            log("WALKCAM57 E%d area=%08x visit=%u viewport=%dx%d hfov=%.3f vfov=%.3f",
                4+cut, view.area, view.visit, width, height, double(shot.horizontal_fov), double(vfov));
        lease.publish(view, pose(shot), vfov, shot.near_clip, cut);
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        if (!fault) log("WALKCAM57 native camera fault; camera slice disabled until restart");
        fault = true;
    }
}
}

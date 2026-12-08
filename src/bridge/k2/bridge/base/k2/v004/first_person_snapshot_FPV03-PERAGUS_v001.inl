// Included inside the bridge namespace AFTER first_person_native_FPV02_v001.inl. The bridge declares `bool
// fpv03p_snapshot(kja_fpv02::Snapshot&)` and defines KJA_FPV02_SNAPSHOT to it before that include, so fpv02_current
// (and through it the FPV02 transaction, IO re-resolution and release) uses this dispatcher. Same contract as
// fpv02_snapshot: false = the walk itself failed (root-only fallback); true with arms=false = hide the whole body; true
// with arms=true = mask hide0/hide1, keep left/right. Part+2C is per-instance; Node+189 and Part+44 are READ ONLY here.
// No material/texture is written: the arm skins keep the Gob's own materials, so a chargen palette (TEX<letter> -> kjp
// prefix, applied by K2 to every Part material of the body Gob) renders on the first-person arms exactly as on the
// third-person body.
unsigned fpv03p_table_walks = 0, fpv03p_table_refusals = 0;
// Diagnostic only: do the kept arm skins and the masked torso currently share one primary texture object? 1 yes, 0 no,
// -1 unreadable. Never gates rendering.
int fpv03p_texture_shared(const kja_fpv02::Snapshot& s) {
    __try {
        auto tex = [](uintptr_t part) -> uintptr_t {
            const auto m = *reinterpret_cast<uintptr_t*>(part + 0x44);
            return m ? *reinterpret_cast<uintptr_t*>(m) : 0;
        };
        if (!s.left.address || !s.right.address || !s.torso.address) return -1;
        const auto l = tex(s.left.address), r = tex(s.right.address), t = tex(s.torso.address);
        if (!l || !r || !t) return -1;
        return l == r && l == t ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
void fpv03p_note(const kja_fpv02::Snapshot& s, const kja_fpv03p::Body& b, const char* why) {
    static uintptr_t last_model = 0, last_gob = 0;
    static uint32_t last_generation = 0;
    static int last_arms = -1;
    static const char* last_why = nullptr;
    static const kja_fpv03p::Body* last_body = nullptr;
    if (last_model == s.owner.model && last_gob == s.owner.gob && last_generation == s.owner.generation &&
        last_arms == int(s.arms) && last_why == why && last_body == &b)
        return;
    last_model = s.owner.model;
    last_gob = s.owner.gob;
    last_generation = s.owner.generation;
    last_arms = int(s.arms);
    last_why = why;
    last_body = &b;
    log("FPV03P body=%s arms=%d reason=%s keep=%s,%s hide=%s%s%s texture=%s texture_shared=%d paused=%d walks=%u refusals=%u",
        b.model, int(s.arms), why, b.nodes[b.left].name, b.nodes[b.right].name, b.nodes[b.hide0].name,
        b.hide1 >= 0 ? "," : "", b.hide1 >= 0 ? b.nodes[b.hide1].name : "", b.texture,
        s.arms ? fpv03p_texture_shared(s) : -1, int(fpv03_paused()), fpv03p_table_walks, fpv03p_table_refusals);
}
bool fpv03p_table_snapshot(kja_fpv02::Snapshot& s, const kja_fpv03p::Body& b) {
    const auto mod = cam_module(), g = cam_player_body();
    if (!mod || !g || mod != fpv01_module || g != fpv01_body) return false;
    s = {};
    s.owner.module = mod;
    s.owner.gob = g;
    s.owner.model = *reinterpret_cast<uintptr_t*>(g + 0x84);
    s.owner.root = *reinterpret_cast<uintptr_t*>(g + 0x98);
    s.owner.actor = polled_equipment.player_id;
    s.owner.area = kja_target02::area;
    s.owner.epoch = pose_stream.packet.ownership_epoch;
    s.owner.generation = pose_stream.packet.entity_generation;
    if (!s.owner.model || !s.owner.root) return false;
    ++fpv03p_table_walks;
    const bool paused = fpv03_paused();
    // Deterministic NATIVE PREORDER walk (children in array order), compared POSITIONALLY with the table row, so
    // duplicate node names (PFBCM's second left-hand chain) are legal and every parent link is exact.
    uintptr_t todo[256]{};
    int16_t todo_parent[256]{};
    unsigned pending = 0, count = 0;
    uintptr_t addr[256]{};
    kja_fpv02::Part parts[256]{};
    todo[pending] = s.owner.root;
    todo_parent[pending++] = -1;
    bool shape = true;
    unsigned renderable = 0;
    const char* why = "ok";
    const unsigned expected_renderable = b.hide1 >= 0 ? 4u : 3u;
    while (pending) {
        const auto p = todo[--pending];
        const int parent = todo_parent[pending];
        if (!p || count == 256) return false;
        for (unsigned i = 0; i < count; ++i)
            if (addr[i] == p) return false;
        if (*reinterpret_cast<uintptr_t*>(p + 0x40) != g) return false;
        kja_fpv02::Part n{};
        n.address = p;
        n.node = *reinterpret_cast<uintptr_t*>(p + 4);
        n.vtable = *reinterpret_cast<uintptr_t*>(p);
        n.parent = *reinterpret_cast<uintptr_t*>(p + 0x3c);
        n.children = *reinterpret_cast<uintptr_t*>(p + 0x30);
        n.count = *reinterpret_cast<uint32_t*>(p + 0x34);
        n.visible = *reinterpret_cast<uint8_t*>(p + 0x2c);
        if (!n.node || !n.vtable || n.count > 128 || pending + n.count > 256 || (n.count && !n.children)) return false;
        if (n.parent != (parent < 0 ? 0u : addr[parent])) return false; // reciprocal link to the preorder parent
        const char* raw = fpv01_name(n.node);
        char name[65]{};
        if (!raw) return false;
        bool terminated = false;
        for (unsigned i = 0; i < 65; ++i) {
            name[i] = raw[i];
            if (!name[i]) {
                terminated = true;
                break;
            }
        }
        if (!terminated) return false;
        if (!n.count && kja_fpj::reserved(name))
            continue; // fpj_ leaves take no table index (name read moved up, unchanged)
        const unsigned index = count;
        addr[count] = p;
        parts[count++] = n;
        if (index == 0) s.root = n;
        if (index >= b.count) {
            shape = false;
            why = "node_count";
        } else if (b.nodes[index].parent != parent || !kja_fpv03p::ieq(name, b.nodes[index].name)) {
            shape = false;
            why = "topology";
        }
        if (shape && !paused) {
            const auto& h = pose_stream.cache.h[index];
            if (h.part != p || h.node != n.node || h.parent != n.parent || h.children != n.children ||
                h.count != n.count) {
                shape = false;
                why = "pose_handle";
            }
        }
        // Qualified vanilla AsMesh functions; never call an unknown vtable.
        const auto asmesh = *reinterpret_cast<uintptr_t*>(n.vtable + 0x2c);
        if (asmesh == 0x458940) {
            if (*reinterpret_cast<uint8_t*>(n.node + 0x189)) {
                ++renderable;
                const int role = index < b.count ? kja_fpv03p::slot(b, index) : 0;
                if (!role) {
                    shape = false;
                    why = "extra_renderable";
                }
            }
        } else if (asmesh != 0x4558a0) {
            shape = false;
            why = "unknown_part_class";
        }
        for (unsigned i = n.count; i > 0; --i) {
            const auto child = *reinterpret_cast<uintptr_t*>(n.children + (i - 1) * 4);
            if (!child || *reinterpret_cast<uintptr_t*>(child + 0x3c) != p) return false;
            todo[pending] = child;
            todo_parent[pending++] = int16_t(index);
        }
    }
    if (shape && count != b.count) {
        shape = false;
        why = "node_count";
    }
    if (shape) {
        s.left = parts[b.left];
        s.right = parts[b.right];
        s.torso = parts[b.hide0];
        if (b.hide1 >= 0) s.cape = parts[b.hide1];
    }
    // Not paused: the pose stream must own this exact tree (same Gob/model/root/generation) through a map with the same
    // preorder layout. Paused: pose ownership cleared the cache; the static row alone qualifies (as FPV02).
    bool cache_ok = paused;
    if (!paused) {
        const auto& cache = pose_stream.cache;
        cache_ok = fpv02_body_pose_ready(g) && cache.gob == g && cache.model == s.owner.model &&
                   cache.root == s.owner.root && cache.generation == s.owner.generation && cache.map &&
                   kja_fpv03p::same_layout(*cache.map, b) && cache.identity();
        if (shape && !cache_ok) why = "pose_cache";
    }
    if (shape && renderable != expected_renderable) why = "renderable_count";
    s.arms = shape && count == b.count && renderable == expected_renderable && cache_ok &&
             s.torso.parent == s.root.address && s.left.parent == s.root.address && s.right.parent == s.root.address &&
             !s.torso.count && !s.left.count && !s.right.count &&
             (b.hide1 < 0 || (s.cape.parent == s.root.address && !s.cape.count));
    if (!s.arms) ++fpv03p_table_refusals;
    fpv03p_note(s, b, s.arms ? "ok" : why);
    return true;
}
// Dispatcher used by fpv02_current through KJA_FPV02_SNAPSHOT.
bool fpv03p_snapshot(kja_fpv02::Snapshot& s) {
    if (kja_fpv03p::level < 1) return fpv02_snapshot(s);
    const auto g = cam_player_body();
    if (!g) return fpv02_snapshot(s);
    const auto model = *reinterpret_cast<uintptr_t*>(g + 0x84);
    if (!model) return fpv02_snapshot(s);
    char name[33]{};
    memcpy(name, reinterpret_cast<const void*>(model + 8), 32);
    const auto* b = kja_fpv03p::find(name);
    // PMBEM/PMBOM (accepted) and every unlisted body keep the exact FPV02 path (unlisted -> whole-body hide).
    return b ? fpv03p_table_snapshot(s, *b) : fpv02_snapshot(s);
}

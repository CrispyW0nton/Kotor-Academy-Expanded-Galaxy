// Temporarily expose the stowed model to its native first-person shadow traversal. An equipped hand model can have a
// separately attached hilt. Mask both when stowed.
namespace holster355_shadow {
struct Scope {
    uintptr_t frame = 0, body = 0, module = 0;
    kja_fpv01::Root actor_root{}, root{};
    uint8_t written = 0;
};
Scope scopes[6]{};

void begin(uintptr_t gob, uintptr_t bp) {
    if (!gob || !bp || !fpv01_render || !holster13s1::enabled) return;
    for (const auto& active : scopes)
        if (active.frame && active.root.gob == gob) return; // recursive Part traversal
    for (auto& a : holster13s1::actors) {
        if (!a.seen || !a.state.controlled || a.body != fpv01_body || a.state.drawn) continue;
        for (unsigned h = 0; h < 2; ++h) {
            const auto carry = a.registry.rec[h].child;
            if (!a.shown[h] || !carry) continue;
            const bool stowed = gob == carry;
            if (!stowed && gob != a.shadow_hand[h] && gob != a.shadow_hilt[h]) continue;
            if (!holster13s1::current(a) || !a.registry.mine(a.body, carry)) return;
            if (!stowed && (!a.io.listed(a.body, a.shadow_hand[h]) ||
                            (gob != a.shadow_hand[h] && !a.io.listed(a.shadow_hand[h], gob))))
                return;
            const auto root = kja_holster01_native::root(gob);
            uintptr_t part = 0;
            if (!root.part || !kja_pose::copy_read(bp + 8, &part, sizeof(part)) || part != root.part) return;
            if (!fpv01_boundary()) return;
            const uint8_t desired = uint8_t(stowed);
            if (root.visible == desired) return;
            for (auto& slot : scopes)
                if (!slot.frame) {
                    if (kja_pose::copy_write(root.part + 0x2c, &desired, sizeof(desired)))
                        slot = {bp, a.body, fpv01_module, a.identity, root, desired};
                    return;
                }
            return;
        }
    }
}

void end(uintptr_t bp) {
    for (auto& slot : scopes)
        if (slot.frame && slot.frame == bp) {
            const Scope saved = slot;
            slot = {};
            if (cam_module() != saved.module || cam_player_body() != saved.body ||
                !kja_holster01_native::root(saved.body).same(saved.actor_root))
                return;
            kja_holster01_native::Graph graph{};
            if (!kja_holster01_native::graph(saved.body, graph) || graph.find(saved.root.gob) <= 0) return;
            const auto live = kja_holster01_native::root(saved.root.gob);
            if (live.part && live.same(saved.root) && live.visible == saved.written)
                kja_pose::copy_write(live.part + 0x2c, &saved.root.visible, sizeof(saved.root.visible));
            return;
        }
}
}

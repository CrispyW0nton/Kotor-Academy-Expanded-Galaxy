// The saved byte belongs to one live player body. Native callbacks can replace that body or detach a child between the
// render, cull and skin hooks.
namespace crash354_player {
static uint32_t actor_id = KJA_ITEM_NONE;
static uintptr_t actor_ptr = 0;
static kja_fpv01::Root bound{};

static bool same_root(uintptr_t live) {
    return live && live == cull_gob && bound.part && bound.same(kja_holster01_native::root(live));
}

static bool adopt(uint32_t id, uintptr_t actor, uintptr_t body) {
    const auto next = kja_holster01_native::root(body);
    if (!next.part || !next.model) {
        static uintptr_t last_refused = 0;
        if (last_refused != body) log("CRASH354 player_cull_unresolved id=%08x body=%p", id, (void*)body);
        last_refused = body;
        root_gob = 0;
        return false;
    }
    if (cull_gob == body && actor_id == id && actor_ptr == actor && bound.same(next)) return true;
    if (cull_gob) {
        // Resolve the former owner before reading its body. A numeric address alone does not authorize restoring a byte
        // after an equipment rebuild.
        const uintptr_t old_actor = kja_enemy_native::creature(actor_id);
        const uintptr_t old_body = old_actor && old_actor == actor_ptr
                                       ? kja_enemy_native::gob_of(kja_enemy_native::client_creature(old_actor))
                                       : 0;
        if (same_root(old_body)) {
            cull_refresh(old_body, false);
            cull_restore_all();
            auto* flag = reinterpret_cast<volatile uint8_t*>(old_body + 0x12);
            if (*flag == 1) *flag = cull_saved;
        } else {
            log("CRASH354 player_cull_retire id=%08x saved=%p live=%p next=%p", actor_id, (void*)cull_gob,
                (void*)old_body, (void*)body);
        }
    }
    cull_count = 0;
    cull_gob = body;
    actor_id = id;
    actor_ptr = actor;
    bound = next;
    cull_saved = *reinterpret_cast<const uint8_t*>(body + 0x12);
    return true;
}

static bool check_draw(uintptr_t draw) {
    const uintptr_t body = gob_from(droidsnd_client_player());
    if (body != root_gob || !same_root(body)) {
        log("CRASH354 player_draw_refused id=%08x saved=%p live=%p draw=%p", actor_id, (void*)root_gob, (void*)body,
            (void*)draw);
        root_gob = 0;
        return false;
    }
    if (draw == body) return true;
    cull_refresh(body, false);
    if (cull_has(draw)) return true;
    log("CRASH354 detached_player_child id=%08x body=%p draw=%p", actor_id, (void*)body, (void*)draw);
    return false;
}

static bool current_draw(uintptr_t draw) {
    alignas(16) unsigned char saved[512];
    _fxsave(saved);
    bool current = false;
    __try {
        current = check_draw(draw);
    } __finally {
        _fxrstor(saved);
    }
    return current;
}
} // namespace crash354_player

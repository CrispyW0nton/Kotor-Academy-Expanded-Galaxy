// Read-only observations on the existing game-thread frame and pre-skin callbacks.
namespace holster326 {
namespace hn = kja_holster01_native;
struct Watch {
    kja_fpv01::Root identity{};
    struct Visibility {
        int before = -2, after = -2;
    } pass[2];
    unsigned passes = 0;
    int previous_passes = -1;
};
Watch watches[2][2]; // right/left, hand/carry
uint32_t sampled_frame = ~0u;
struct StateLog {
    char hands[2][512]{};
    uint64_t last_ms = 0;
    bool emitted = false;
    bool ready(uint64_t ms) const { return !emitted || ms - last_ms >= 1000; }
    bool changed(uint64_t ms, const char (&current)[2][512]) {
        if (!ready(ms) || (emitted && !strcmp(hands[0], current[0]) && !strcmp(hands[1], current[1]))) return false;
        memcpy(hands, current, sizeof hands);
        last_ms = ms;
        emitted = true;
        return true;
    }
} state_log;
kja_vec3 previous_feet{};
uint64_t previous_time = 0;
bool moving = false;
uint32_t previous_actor = KJA_ITEM_NONE, previous_area = KJA_ITEM_NONE;

void set_watch(Watch& watch, const kja_fpv01::Root& root) {
    if (!root.part || !watch.identity.part || !root.same(watch.identity)) watch = {};
    watch.identity = root;
}

// Use the same actor and client fields as LOCO01. No animation selection or submission.
void anim_ids(uintptr_t creature, uintptr_t client, int& server, int& clip) {
    __try {
        if (creature) server = *reinterpret_cast<const int*>(creature + 0xd8);
        if (client) clip = *reinterpret_cast<const uint16_t*>(client + 0x48);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        server = clip = -1;
    }
}

void sample(const kja_ja_block* peer, const kja_script::Sample& scene) {
    if (GetCurrentThreadId() != game_thread) return;
    if (sampled_frame != frame) {
        for (auto& side : watches)
            for (auto& w : side) {
                if (w.identity.part && frame - sampled_frame == 1 && int(w.passes) != w.previous_passes) {
                    log("HOLSTER355 draw sample_frame=%u actor=%08x gob=%p color=%d shadow=%d color_root_visible=%d shadow_root_visible=%d",
                        sampled_frame, previous_actor, reinterpret_cast<void*>(w.identity.gob),
                        int((w.passes & 1) != 0), int((w.passes & 2) != 0), int((w.passes & 4) != 0),
                        int((w.passes & 8) != 0));
                    w.previous_passes = int(w.passes);
                }
                w.passes = 0;
            }
    }
    sampled_frame = frame;
    const auto& gear = polled_equipment;
    const bool world =
        !scene.loading && !scene.no_world && !scene.fault && (!holster13s1::enabled || !holster13s1::world_blocked);
    const bool valid = world && native_enabled && host.player_valid && kja_valid_loadout(&gear);
    const uint32_t actor = valid ? gear.player_id : KJA_ITEM_NONE;
    const uint32_t area = valid ? input02_area() : KJA_ITEM_NONE;
    holster13s1::Actor* showing = nullptr;
    if (valid && holster13s1::enabled)
        for (auto& a : holster13s1::actors)
            if (a.seen && a.state.controlled && a.state.actor == actor && a.state.area == area) showing = &a;

    uintptr_t body = 0;
    int native_state = -1, native_anim = -1;
    hn::Graph graph{};
    bool graph_ok = false;
    if (valid && native_enabled && hn::guard()) {
        const auto creature = kja_enemy_native::creature(actor);
        const auto client = creature ? kja_enemy_native::client_creature(creature) : 0;
        body = client ? kja_enemy_native::gob_of(client) : 0;
        anim_ids(creature, client, native_state, native_anim);
        graph_ok = body && hn::body_ok(body) && hn::graph(body, graph);
    }
    // Native control (including Classic) has no authoritative JA velocity. Compute displacement from consecutive host
    // samples in the same world.
    const auto now = kja::now();
    const auto hz = kja::frequency();
    const bool continuity = valid && actor == previous_actor && area == previous_area && previous_time &&
                            now > previous_time && hz && now - previous_time < hz;
    kja_vec3 velocity{};
    const char* source = "unknown";
    if (peer && valid && control.active && output.player_owner == KJA_OWNER_JA) {
        velocity = peer->velocity_k2;
        source = "JA";
    } else if (continuity) {
        const float scale = float(double(hz) / double(now - previous_time));
        velocity = {(host.feet.x - previous_feet.x) * scale, (host.feet.y - previous_feet.y) * scale,
                    (host.feet.z - previous_feet.z) * scale};
        source = "host_delta";
    }
    if (!continuity) {
        for (auto& side : watches)
            for (auto& watch : side) watch = {};
    }
    const float speed2 = velocity.x * velocity.x + velocity.y * velocity.y;
    moving = valid && (speed2 > .25f * .25f || (continuity && moving && speed2 > .12f * .12f));
    previous_actor = actor;
    previous_area = area;
    previous_time = valid ? now : 0;
    previous_feet = host.feet;

    const auto& registry = showing ? showing->registry : holster01_reg;
    const auto* records = registry.rec;
    const auto ms = GetTickCount64();
    const bool due = state_log.ready(ms);
    char hands[2][512]{}, detail[2][96]{};
    for (unsigned h = 0; h < 2; ++h) {
        const auto& weapon = h ? gear.left : gear.right;
        const int hand = graph_ok ? graph.body_child(h ? "lhand" : "rhand", records[0].child, records[1].child) : -1;
        const int carry = graph_ok && records[h].child && records[h].owner == actor && records[h].body == body
                              ? graph.find(records[h].child)
                              : -1;
        const auto hand_root = hand > 0 ? hn::root(graph.gob[hand]) : kja_fpv01::Root{};
        const auto carry_root = carry > 0 ? hn::root(graph.gob[carry]) : kja_fpv01::Root{};
        set_watch(watches[h][0], hand_root);
        set_watch(watches[h][1], carry_root);
        if (!due) continue;
        char model[33]{};
        if (hand > 0) hn::model_name(graph.gob[hand], model);
        const char* owner = holster13s1::enabled ? "H13" : holster01_cfg.enabled ? "H01" : "native";
        const char* state =
            showing
                ? kja_h13::name(showing->state.sheath)
                : (!holster13s1::enabled && valid ? kja_holster01::where_name(holster01_state[h].where) : "unknown");
        const char* reason = showing ? showing->state.reason
                                     : (!holster13s1::enabled && valid ? holster01_state[h].reason : "unobserved");
        const auto& hw = watches[h][0].pass;
        const auto& cw = watches[h][1].pass;
        auto& line = hands[h];
        sprintf_s(
            line,
            "actor=%08x area=%08x hand=%c id=%08x base=%u class=%u model=%s "
            "presenter=%s player_owner=%u active=%d mode=%u fp=%d moving=%d sheath=%s reason=%s drawn=%d input_drawn=%d "
            "combat=%d pause=%d gui=%d scene=%d load=%d world=%d script=%u lease=%d "
            "graph=%d handVis=%d carryVis=%d hook=%s skin(hand/carry normal,fp before>after)=%d>%d,%d>%d/%d>%d,%d>%d",
            actor, area, h ? 'L' : 'R', valid ? weapon.object_id : KJA_ITEM_NONE,
            valid ? weapon.base_item : KJA_BASE_NONE, valid ? weapon.weapon_class : 0u, model[0] ? model : "-", owner,
            unsigned(output.player_owner), int(control.active), unsigned(control.combat_mode),
            int(fpv01_render || fpv08_fp_on()), int(moving), state, reason, showing ? int(showing->state.drawn) : -1,
            party01_valid && valid ? int(input02_drawn) : -1, int(host.in_combat), int(scene.pause || host.paused),
            int(scene.gui || scene.party), int(holster13s1::scene(scene)), int(scene.loading), int(world),
            unsigned(host.scripted_reason), int(holster13s1::native_hold()), int(graph_ok),
            hand_root.part ? int(hand_root.visible) : -1, carry_root.part ? int(carry_root.visible) : -1,
            carry > 0 ? graph.hook[carry] : "-", hw[0].before, hw[0].after, hw[1].before, hw[1].after, cw[0].before,
            cw[0].after, cw[1].before, cw[1].after);
        sprintf_s(detail[h], "rev=%u handGob=%p carryGob=%p", valid ? gear.revision : 0u,
                  reinterpret_cast<void*>(hand_root.gob), reinterpret_cast<void*>(carry_root.gob));
    }
    if (due && state_log.changed(ms, hands)) {
        log("HOLSTER326 state %s %s | %s %s velocity_source=%s v_mps=(%.2f,%.2f,%.2f) "
            "native_state=%d native_anim=%d ja_torso=%d ja_legs=%d",
            hands[0], detail[0], hands[1], detail[1], source, velocity.x, velocity.y, velocity.z, native_state,
            native_anim, valid && peer ? int(peer->torso_anim) : -1, valid && peer ? int(peer->legs_anim) : -1);
    }
}

Watch* watched(uintptr_t gob) {
    if (!gob || frame != sampled_frame || GetCurrentThreadId() != game_thread) return nullptr;
    for (auto& side : watches)
        for (auto& watch : side)
            if (watch.identity.part && watch.identity.gob == gob) return &watch;
    return nullptr;
}
int visibility(const Watch& watch, uintptr_t gob) {
    const auto root = hn::root(gob);
    return root.part && root.same(watch.identity) ? int(root.visible) : -1;
}
// An observed native color/shadow traversal is stronger evidence than a tick's root flag. An entered pass can still
// lose all its pixels in the depth test.
void draw(uintptr_t gob, bool shadow) {
    if (auto* w = watched(gob)) {
        const int vis = visibility(*w, gob);
        if (vis >= 0) w->passes |= (shadow ? 2u : 1u) | (vis ? (shadow ? 8u : 4u) : 0u);
    }
}
void skin(Watch& watch, uintptr_t gob, int before) {
    const int after = visibility(watch, gob), fp = int(fpv01_render);
    // Sampling owns the single writer and the shared one-second budget.
    watch.pass[fp != 0] = {before, after};
}
void before_skin(uintptr_t gob) {
    Watch* watch = watched(gob);
    const int before = watch ? visibility(*watch, gob) : -1;
    holster01_before_skin(gob);
    if (watch) skin(*watch, gob, before);
}
} // namespace holster326

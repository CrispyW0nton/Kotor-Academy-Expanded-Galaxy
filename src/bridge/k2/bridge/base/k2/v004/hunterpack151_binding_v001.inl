// Included after Pack inside kja_calo_host. The normal Gob factory owns loading.
// The detached provider gate verifies actual emitter types and controller data.
// The host independently verifies the Parts on the Gob the factory returned.
bool packModelAvailable(const char* name) {
    return hc::resref_ok(name) &&
           kja_chargen5::raw_exists(name, kja_chargen5::restype_mdl) == 1 &&
           kja_chargen5::raw_exists(name, kja_chargen5::restype_mdx) == 1;
}

bool packParts(hn::IO& io, uintptr_t child, const char* model, bool thrust) {
    char actual[33]{};
    if (!io.ours(child) || !hn::root(child).part || !hn::model_name(child, actual) ||
        !hc::ieq(actual, model)) return false;
    return io.hook_exists(child, "cj_pack_hook") &&
           io.hook_exists(child, "cj_nozzle_l") && io.hook_exists(child, "cj_nozzle_r") &&
           io.hook_exists(child, thrust ? "cj_flame_l" : "cj_pilot_l") &&
           io.hook_exists(child, thrust ? "cj_flame_r" : "cj_pilot_r") &&
           (!thrust || (io.hook_exists(child, "cj_smoke_l") && io.hook_exists(child, "cj_smoke_r")));
}

bool packScene(uintptr_t body, uintptr_t child) {
    if (!body || !child || body == child) return false;
    __try {
        const auto scene = *reinterpret_cast<const uintptr_t*>(body + 0x94);
        return scene && *reinterpret_cast<const uintptr_t*>(child + 0x94) == scene;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}

void packEvent(Pack& p, const char* event, const char* reason, const char* model,
               const char* hook, bool thrust) {
    if (p.packEvents >= 16) return;
    ++p.packEvents;
    log("HUNTERPACK151 event=%s reason=%s host=%u id=%08x gen=%u epoch=%u model=%s hook=%s thrust=%d",
        event, reason, p.key.host, p.key.id, p.key.generation, p.key.epoch,
        model ? model : "none", hook ? hook : "none", int(thrust));
}

void markPackReady(Pack& p, bool ready) {
    if (!p.key.id || p.packReady == ready) return;
    const auto& record = p.registry.rec[0];
    packEvent(p, "authority", ready ? "flight_ready" : "flight_revoked",
              *record.model ? record.model : nullptr, *record.hook ? record.hook : nullptr, p.thrust);
    p.packReady = ready;
}

bool refusePack(Pack& p, const char* reason, const char* model, const char* hook, bool thrust) {
    p.refused = true;
    packEvent(p, "refused", reason, model, hook, thrust);
    p.registry.release_all(p.body);
    return false;
}

bool bindPack(Pack& p, const hc::Socket& socket, const char* idle, const char* powered,
              bool thrust) {
    if (p.refused) return false;
    const char* model = thrust ? powered : idle;
    if (!p.packProbed) {
        if (!p.io.hook_exists(p.body, socket.hook))
            return refusePack(p, "body_hook", model, socket.hook, thrust);
        if (!packModelAvailable(idle) || !packModelAvailable(powered))
            return refusePack(p, "loader_pair", model, socket.hook, thrust);
        // Each MDL/MDX pair is required. Validate the Parts on the real idle or
        // powered instance when the renderer attaches it below. Do not manufacture
        // and immediately release a second emitter-bearing Gob just to inspect it.
        p.packProbed = true;
        packEvent(p, "resources", "idle_and_powered_present", model, socket.hook, thrust);
    }

    const auto& previous = p.registry.rec[0];
    if (previous.child && (!p.registry.mine(p.body, previous.child) ||
                           !packScene(p.body, previous.child)))
        return refusePack(p, "lost_attachment", model, socket.hook, thrust);
    const auto result = p.registry.ensure(0, p.key.id, p.body, hc::Stow::back,
                                          model, socket, p.display.valid()?p.display.beltId:p.key.epoch);
    if (result != hc::Result::ok && result != hc::Result::kept)
        return refusePack(p, hc::result_name(result), model, socket.hook, thrust);
    const auto child = p.registry.rec[0].child;
    if (!p.registry.mine(p.body, child) || !packScene(p.body, child))
        return refusePack(p, "scene_attachment", model, socket.hook, thrust);
    if (result == hc::Result::ok) {
        if (!packParts(p.io, child, model, thrust))
            return refusePack(p, "attached_parts", model, socket.hook, thrust);
        p.packSkinned = false;
        packEvent(p, "attached", "scene_and_parts", model, socket.hook, thrust);
    }
    return true;
}

void releasePack(Pack& p, bool currentBody, const char* reason) {
    markPackReady(p, false);
    const auto& record = p.registry.rec[0];
    if (record.child) packEvent(p, "retired", reason, record.model, record.hook, p.thrust);
    if (currentBody) p.registry.release_all(p.body);
    else p.registry.forget_all();
    p.packSkinned = false;
}

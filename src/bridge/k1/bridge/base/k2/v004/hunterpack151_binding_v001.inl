// Included after Pack in kja_calo_host. Resource presence is shared. Each
// parent/child relation and each variant's actual emitter Parts are checked live.
packstall241::Presence packPresence;
uint32_t packResourceHost = 0, packResourceArea = 0;

void packResourceScope(bool world, uint32_t hostEpoch, uint32_t area) {
    if (!world || hostEpoch != packResourceHost || area != packResourceArea) packPresence.reset();
    packResourceHost = hostEpoch;
    packResourceArea = area;
}

bool packModelAvailable(const char* name) {
    if (!hc::resref_ok(name) || !packPresence.select(packResourceManager())) return false;
    return packPresence.available(name, hc::ieq, [name] {
        packstall241::WorkScope timing(packstall241::pack_probe);
        ++packstall241::counts.modelProbes;
        return kja_chargen5::raw_exists(name, kja_chargen5::restype_mdl) == 1 &&
               kja_chargen5::raw_exists(name, kja_chargen5::restype_mdx) == 1;
    });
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
    const auto scene = packSceneOf(body);
    return scene && packSceneOf(child) == scene;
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

void discardPackChild(Pack& p, bool mayDispose) {
    p.packPartsVerified = false;
    if (!p.registry.rec[0].child) return;
    packstall241::WorkScope timing(packstall241::pack_release);
    const auto released = p.registry.released, forgotten = p.registry.forgotten;
    if (mayDispose) p.registry.release_all(p.body);
    else p.registry.forget_all();
    packstall241::counts.disposed += p.registry.released - released;
    packstall241::counts.forgotten += p.registry.forgotten - forgotten;
}

bool usablePackChild(Pack& p, uintptr_t child) {
    return !p.packNeedsAnchor && !p.packWaiting && p.registry.mine(p.body, child) && packScene(p.body, child);
}

bool refusePack(Pack& p, const char* reason, const char* model, const char* hook, bool thrust) {
    p.refused = true;
    ++packstall241::counts.refused;
    packEvent(p, "refused", reason, model, hook, thrust);
    discardPackChild(p, usablePackChild(p, p.registry.rec[0].child));
    p.packSkinned = false;
    return false;
}

bool bindPack(Pack& p, const hc::Socket& socket, const char* idle, const char* powered,
              bool thrust) {
    if (p.refused) return false;
    const char* model = thrust ? powered : idle;
    const auto& previous = p.registry.rec[0];
    if (previous.child) {
        // Read through the current parent first. An unlisted handle may already
        // belong to deleted engine storage. A still-listed but mismatched link
        // cannot be displaced until the engine removes it or the graph agrees.
        if (!p.io.listed(p.body, previous.child)) {
            ++packstall241::counts.invalidLinks;
            packEvent(p, "invalidated", "unlisted_child", previous.model, previous.hook, thrust);
            discardPackChild(p, false);
            p.packSkinned = false;
        } else if (!p.io.ours(previous.child) || !packScene(p.body, previous.child) ||
                   (p.packNeedsAnchor && !samePackAnchor(p.body, previous.child, previous.hook))) {
            if (!p.packWaiting) {
                ++packstall241::counts.invalidLinks;
                packEvent(p, "invalidated", "attachment_unverified", previous.model, previous.hook, thrust);
            }
            p.packWaiting = true;
            p.packSkinned = false;
            return false;
        }
    }
    p.packWaiting = p.packNeedsAnchor = false;

    if (!p.packProbed) {
        if (!p.io.hook_exists(p.body, socket.hook))
            return refusePack(p, "body_hook", model, socket.hook, thrust);
        const auto probes = packstall241::counts.modelProbes;
        if (!packModelAvailable(idle) || !packModelAvailable(powered))
            return refusePack(p, "loader_pair", model, socket.hook, thrust);
        p.packProbed = true;
        if (probes != packstall241::counts.modelProbes)
            packEvent(p, "resources", "idle_and_powered_present", model, socket.hook, thrust);
    }
    if (previous.child && hc::ieq(previous.model, model) && hc::ieq(previous.hook, socket.hook)) {
        if (!p.packPartsVerified) {
            if (!packParts(p.io, previous.child, model, thrust))
                return refusePack(p, "attached_parts", model, socket.hook, thrust);
            p.packPartsVerified = true;
        }
        ++packstall241::counts.kept;
        return true;
    }

    packstall241::WorkScope timing(packstall241::pack_bind);
    const auto released = p.registry.released, forgotten = p.registry.forgotten;
    const auto result = p.registry.ensure(0, p.key.id, p.body, hc::Stow::back,
                                          model, socket, p.display.valid()?p.display.beltId:p.key.epoch);
    packstall241::counts.disposed += p.registry.released - released;
    packstall241::counts.forgotten += p.registry.forgotten - forgotten;
    if (result != hc::Result::ok && result != hc::Result::kept)
        return refusePack(p, hc::result_name(result), model, socket.hook, thrust);
    const auto child = p.registry.rec[0].child;
    if (result == hc::Result::ok) p.packPartsVerified = false;
    if (!usablePackChild(p, child)) {
        ++packstall241::counts.invalidLinks;
        p.packWaiting = true;
        p.packSkinned = false;
        packEvent(p, "invalidated", "scene_attachment", model, socket.hook, thrust);
        return false;
    }
    if (result == hc::Result::ok) {
        if (!packParts(p.io, child, model, thrust))
            return refusePack(p, "attached_parts", model, socket.hook, thrust);
        p.packPartsVerified = true;
        ++packstall241::counts.attached;
        p.packSkinned = false;
        packEvent(p, "attached", "scene_and_parts", model, socket.hook, thrust);
    }
    return true;
}

void rebuildPackBody(Pack& p, const packstall241::Body& body) {
    if (p.identity.same(body)) return;
    if (p.body) {
        ++packstall241::counts.bodyChanges;
        const auto& child = p.registry.rec[0];
        if (child.child) packEvent(p, "invalidated", "live_body_graph_changed", child.model, child.hook, p.thrust);
        if (p.body != body.gob) discardPackChild(p, false);
        else p.packNeedsAnchor = true;
    }
    p.identity = body;
    p.body = body.gob;
    p.packProbed = p.packSkinned = p.refused = false;
    p.packWaiting = false;
}

void releasePack(Pack& p, bool currentBody, const char* reason) {
    markPackReady(p, false);
    const auto& record = p.registry.rec[0];
    if (record.child) packEvent(p, "retired", reason, record.model, record.hook, p.thrust);
    discardPackChild(p, currentBody && usablePackChild(p, record.child));
    p.packSkinned = p.packNeedsAnchor = p.packWaiting = false;
}

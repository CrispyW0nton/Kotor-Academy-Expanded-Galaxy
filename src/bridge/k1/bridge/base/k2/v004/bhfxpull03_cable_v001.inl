// Existing Classic depth-tested world overlay. Source geometry comes from the currently loaded body, and rendering has
// no gameplay effect.
bool cable_live(uint64_t now) {
    if (!live) return false;
    for (const auto& burst : bursts)
        if (burst.cue && now >= burst.fired && now - burst.fired <= 50u) return true;
    for (const auto& pull : pulls) {
        if (pull.cue && now >= pull.last && now - pull.last <= 120u) return true;
    }
    return false;
}

bool cable_node(uint32_t actor, const char* name, float (&at)[3]) {
    __try {
        const auto body = mdjet13s1::body_now(actor);
        if (!body) return false;
        using Part = uintptr_t(__thiscall*)(uintptr_t, const char*);
        const auto node = reinterpret_cast<Part>(0x4587f0)(body, name);
        return node && kja_holster01_native::world_pos(node, at) && std::isfinite(at[0]) && std::isfinite(at[1]) &&
               std::isfinite(at[2]);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void cable_draw(uint64_t) {
    const auto now = classicNow();
    if (!cable_live(now)) return;
    for (auto& burst : bursts) {
        if (!burst.cue || now < burst.fired || now - burst.fired > 50u) continue;
        float wrist[3]{}, chest[3]{};
        if (!cable_node(burst.actor, "rhand_g", wrist) || !cable_node(burst.target, "torsoUpr_g", chest) ||
            std::hypot(wrist[0] - chest[0], wrist[1] - chest[1]) > 9.f)
            continue;
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glLineWidth(2.f);
        glColor4f(1.f, .36f, .14f, .8f);
        glBegin(GL_LINES);
        glVertex3fv(wrist);
        glVertex3fv(chest);
        glEnd();
        if (burst.drawn != burst.pulse) {
            burst.drawn = burst.pulse;
            log("BHFXPULL03 render mode=classic actor=%08x target=%08x item=%08x cue=%u pulse=%u hand=right origin=%.3f,%.3f,%.3f",
                burst.actor, burst.target, burst.item, burst.cue, burst.pulse, wrist[0], wrist[1], wrist[2]);
        }
    }
    for (auto& pull : pulls) {
        if (!pull.cue || now < pull.last || now - pull.last > 120u) continue;
        float wrist[3]{}, chest[3]{};
        if (!cable_node(pull.actor, pull.left ? "lhand_g" : "rhand_g", wrist) ||
            !cable_node(pull.target, "torsoUpr_g", chest) ||
            std::hypot(wrist[0] - chest[0], wrist[1] - chest[1]) > kja_bhfxpull::maxRange + 1.f)
            continue;
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glLineWidth(2.f);
        glColor4f(.73f, .78f, .81f, .92f);
        glBegin(GL_LINES);
        glVertex3fv(wrist);
        glVertex3fv(chest);
        glEnd();
        if (!pull.drawn) {
            pull.drawn = true;
            log("BHFXPULL03 render mode=classic actor=%08x target=%08x item=%08x cue=%u hand=%s origin=%.3f,%.3f,%.3f",
                pull.actor, pull.target, pull.item, pull.cue, pull.left ? "left" : "right", wrist[0], wrist[1],
                wrist[2]);
        }
    }
}

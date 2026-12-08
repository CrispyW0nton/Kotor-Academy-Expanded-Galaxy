#pragma once
// BORHEK GP1110 source candidate. Included inside kja_cr02_bridge, after op_facts/op_length. K2 remains HP/death/loot
// authority. This owns presentation only, after combat ownership is gone. No shared model mutation: the missing cdead
// is represented by cdie's final settled pose on this actor's run.
struct BorhekCorpse {
    uint32_t id = 0, generation = 0, owner_epoch = 0, host_epoch = 0, area = 0;
    double age_ms = 0;
    float length = 0;
    bool held = false, native_dead = false;
    kja_droid_native::Clip clip;
};
inline BorhekCorpse borhek_corpses[32];
inline bool borhek_seek(uintptr_t gob, kja_droid_native::Clip& clip, float time) {
    __try {
        const uintptr_t run = kja_droid_native::owned_run(gob, clip);
        if (!run || !std::isfinite(time) || time < 0) return false;
        // The same measured AnimRun cursor used by cursor_raw; no raw pointer survives this call.
        *reinterpret_cast<float*>(run + 0x10) = time;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++seh;
        return false;
    }
}
inline void borhek_corpse_drop(BorhekCorpse& c, bool stop) {
    if (stop && c.id) kja_droid_native::stop(gob_for(c.id), c.clip);
    c = BorhekCorpse{};
}
inline bool borhek_death(void*, uint32_t id, uint32_t generation, uint32_t owner_epoch) {
    if (!layer.borhek_gp1110 || !layer.souls_enabled) return false;
    N::Facts f{};
    if (!op_facts(nullptr, id, f) || !f.valid || f.hp > 0 || f.area != layer.area) return false;
    for (const auto& c : borhek_corpses)
        if (c.id == id) return true; // one death per live object identity
    BorhekCorpse* free = nullptr;
    for (auto& c : borhek_corpses)
        if (!c.id) {
            free = &c;
            break;
        }
    if (!free) {
        if (logf) logf("BORHEK_GP1110 corpse refused id=%08x reason=capacity", id);
        return false;
    }
    const uintptr_t gob = gob_for(id);
    char model[33]{};
    if (!model_name_raw(gob, model, sizeof model) || _stricmp(model, "c_borhek")) return false;
    const float length = op_length(nullptr, id, "cdie");
    if (length <= 0 || !kja_droid_native::play(gob, "cdie", 0, now_ms(), free->clip)) return false;
    free->id = id;
    free->generation = generation;
    free->owner_epoch = owner_epoch;
    free->host_epoch = layer.host_epoch;
    free->area = f.area;
    free->length = length;
    if (logf)
        logf("BORHEK_GP1110 death id=%08x generation=%u clip=cdie length_ms=%u", id, generation,
             unsigned(length * 1000.f));
    return true;
}
inline void borhek_corpse_frame(bool reset, bool paused, double dt, uint32_t host_epoch, uint32_t area) {
    for (auto& c : borhek_corpses) {
        if (!c.id) continue;
        // On load/area teardown the old object may no longer exist. Forget rather than stopping a reused ID.
        if (reset || !layer.borhek_gp1110 || c.host_epoch != host_epoch || c.area != area) {
            borhek_corpse_drop(c, false);
            continue;
        }
        N::Facts f{};
        if (!op_facts(nullptr, c.id, f) || !f.valid || f.area != area) {
            borhek_corpse_drop(c, false);
            continue;
        }
        if (f.hp > 0) {
            borhek_corpse_drop(c, true);
            continue;
        }
        bool reused = false;
        for (const auto& s : layer.s)
            if (s.st != N::St::Free && s.id == c.id && s.generation != c.generation) reused = true;
        if (reused) {
            borhek_corpse_drop(c, false);
            continue;
        }
        if (paused) continue;
        c.age_ms += std::min(250.0, std::max(0.0, dt));
        const uintptr_t gob = gob_for(c.id);
        if (!c.held && c.age_ms >= double(c.length) * 1000.0 - 60.0) {
            const float dead_len = op_length(nullptr, c.id, "cdead");
            c.native_dead = dead_len > 0;
            // A true cdead loop, when present, is replayed at native duration. The current ten-clip model has none.
            // Slow only this owned run, then seek its settled last pose. Never slow the live model or replay its fall.
            const char* clip = c.native_dead ? "cdead" : "cdie";
            const uint32_t duration = c.native_dead ? 0u : 3600000000u;
            if (!kja_droid_native::play(gob, clip, duration, now_ms(), c.clip) ||
                (!c.native_dead && !borhek_seek(gob, c.clip, std::max(0.f, c.length - .001f)))) {
                if (logf) logf("BORHEK_GP1110 corpse refused id=%08x reason=hold", c.id);
                borhek_corpse_drop(c, true);
                continue;
            }
            c.held = true;
            if (logf)
                logf("BORHEK_GP1110 corpse id=%08x state=cdead source=%s", c.id,
                     c.native_dead ? "cdead" : "cdie_final_pose");
        } else if (c.held && c.native_dead) {
            if (!kja_droid_native::owned_run(gob, c.clip) && !kja_droid_native::play(gob, "cdead", 0, now_ms(), c.clip))
                borhek_corpse_drop(c, false);
        } else if (c.held) {
            if (!borhek_seek(gob, c.clip, std::max(0.f, c.length - .001f))) {
                if (logf) logf("BORHEK_GP1110 corpse lost id=%08x reason=owned_run", c.id);
                borhek_corpse_drop(c, false);
            }
        }
    }
}

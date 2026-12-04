// SP game and cgame share the same simulation/DLL. Never cross a process with a pointer.
#include "present01_peer_v001.h"
#include "kja_redcue_REDCUE02_v001.h"

namespace {
constexpr int presentSlots = 2 * MAX_GENTITIES;
struct PresentCue {
    present01::Warning warning{};
    int mode = 0;
    int lastUpdate = 0;
    kja_redcue::Settings tuning{};
};
PresentCue presentCues[presentSlots];
int presentOwner[MAX_GENTITIES]{};
int presentCount = 0;
bool presentTouched = false;
cvar_t* presentMode = nullptr;
qhandle_t presentGlint = 0, presentRim = 0;
sfxHandle_t presentWorld[2]{}, presentCenter[2]{};

bool PRESENT01_Live(const gentity_t* actor) {
    return actor && actor->inuse && actor->client && actor->health > 0 &&
        actor->client->ps.pm_type != PM_DEAD && !(actor->s.eFlags & EF_NODRAW);
}

bool PRESENT01_Asset(const char* path) {
    return gi.FS_ReadFile(path, nullptr) > 0;
}

void PRESENT01_Anchor(const gentity_t& actor, const vec3_t origin, vec3_t point) {
    VectorCopy(origin, point);
    point[2] += .33f * actor.maxs[2] + .02f * actor.mins[2];
}
} // namespace

void PRESENT01_RegisterCue() {
    PRESENT01_Reset();
    presentMode = gi.cvar("kja_present01_red", "2", 0);
    presentGlint = PRESENT01_Asset("gfx/kja/redcue02/glint_v001.tga")
        ? cgi_R_RegisterShader(kja_redcue::GlintShader) : 0;
    presentRim = PRESENT01_Asset("scripts/present01_rim_v001.shader")
        ? cgi_R_RegisterShader("kja/present01/rim_v001") : 0;
    const char* names[][2] = {
        {"sound/kja/present01/a_world.wav", "sound/kja/present01/a_center.wav"},
        {"sound/kja/present01/original_world.wav", "sound/kja/present01/original_center.wav"},
    };
    for (int i = 0; i != 2; ++i) {
        presentWorld[i] = PRESENT01_Asset(names[i][0]) ? cgi_S_RegisterSound(names[i][0]) : 0;
        presentCenter[i] = PRESENT01_Asset(names[i][1]) ? cgi_S_RegisterSound(names[i][1]) : 0;
    }
    gi.Printf("PRESENT01 media glint=%d rim=%d a=%d original=%d\n", !!presentGlint, !!presentRim,
              !!(presentWorld[0] && presentCenter[0]), !!(presentWorld[1] && presentCenter[1]));
}

void PRESENT01_Clear(int slot, present01::Clear reason) {
    if (slot < 0 || slot >= presentSlots) return;
    auto& state = presentCues[slot].warning;
    if (!state.clear()) return;
    --presentCount;
    if (presentOwner[state.body] == slot + 1) presentOwner[state.body] = 0;
    gi.Printf("PRESENT01 REDFLASH clear actor=%08x serial=%llu reason=%s\n",
              state.last.actor, static_cast<unsigned long long>(state.last.serial), present01::name(reason));
}

void PRESENT01_Reset() {
    if (!presentTouched) return;
    for (int i = 0; i < presentSlots; ++i) {
        PRESENT01_Clear(i, present01::Clear::Session);
        presentCues[i] = {};
    }
    presentTouched = false;
}

void PRESENT01_Observe(int slot, const present01::Attack& move, const gentity_t* actor,
                       present01::Tick lead, present01::Tick age, unsigned difficulty,
                       const char* row) {
    if (slot < 0 || slot >= presentSlots) return;
    if (!PRESENT01_Live(actor) || actor->s.number <= 0 || actor->s.number >= ENTITYNUM_WORLD) {
        PRESENT01_Clear(slot, present01::Clear::Death);
        return;
    }
    auto& cue = presentCues[slot];
    auto& state = cue.warning;
    if (state.update(move, age) && state.body == actor->s.number) {
        cue.lastUpdate = level.time;
        return;
    }
    PRESENT01_Clear(slot, present01::Clear::Cancel);
    presentTouched = true;
    if (!state.begin(move, actor->s.number, lead, age, difficulty)) return;
    const int other = presentOwner[state.body];
    if (other && other != slot + 1) PRESENT01_Clear(other - 1, present01::Clear::Cancel);
    presentOwner[state.body] = slot + 1;
    ++presentCount;
    cue.lastUpdate = level.time;
    cue.mode = presentMode ? presentMode->integer : 0;
    cue.tuning = kja_redcue::settings([](const char* name) {
        return gi.cvar(name, "", 0)->string;
    });
    gi.Printf("PRESENT01 REDFLASH start actor=%08x gen=%u epoch=%u serial=%llu row=%s lead_ms=%llu mode=%d\n",
              move.actor, move.generation, move.epoch, static_cast<unsigned long long>(move.serial),
              row, static_cast<unsigned long long>(lead), cue.mode);
}

// The SP audio API has no per-instance volume or selective stop. Use pre-gained
// stems and a single 284 ms onset. Clear only drops pending playback and the art.
void PRESENT01_PumpCue() {
    if (!presentCount) return;
    for (int body = 1; body < ENTITYNUM_WORLD; ++body) {
        const int owner = presentOwner[body];
        if (!owner) continue;
        auto& cue = presentCues[owner - 1];
        if (!PRESENT01_Live(&g_entities[body])) {
            PRESENT01_Clear(owner - 1, present01::Clear::Death);
            continue;
        }
        if (level.time < cue.lastUpdate || level.time - cue.lastUpdate > 350) {
            PRESENT01_Clear(owner - 1, present01::Clear::Session);
            continue;
        }
        if (!presentMode || !presentMode->integer) {
            cue.warning.sound_pending = false;
            cue.mode = 0;
        }
        if (!cue.warning.sound_pending) continue;
        cue.warning.sound_pending = false;
        if (cue.mode != 1 && cue.mode != 2) continue;
        const bool original = cue.mode == 2 && presentWorld[1] && presentCenter[1];
        const int voice = original ? 1 : 0;
        if (!presentWorld[voice] || !presentCenter[voice]) continue;
        vec3_t point;
        PRESENT01_Anchor(g_entities[body], g_entities[body].currentOrigin, point);
        cgi_S_StartSound(point, body, CHAN_AUTO, presentWorld[voice]);
        cgi_S_StartLocalSound(presentCenter[voice], CHAN_LOCAL_SOUND);
        gi.Printf("PRESENT01 sting actor=%08x voice=%s positional=1 centered=1\n",
                  cue.warning.last.actor, original ? "original" : "a");
    }
}

void PRESENT01_DrawCue(const centity_t& cent, const refEntity_t& model) {
    const int body = cent.currentState.number;
    if (body <= 0 || body >= ENTITYNUM_WORLD || !presentOwner[body] ||
        cent.gent != &g_entities[body] || !PRESENT01_Live(cent.gent) || !presentMode ||
        !presentMode->integer || !presentGlint || !presentRim || model.reType != RT_MODEL ||
        !model.ghoul2 || (model.renderfx & (RF_NODEPTH | RF_DEPTHHACK | RF_SHADOW_ONLY))) return;
    auto& cue = presentCues[presentOwner[body] - 1];
    if (cue.mode != 2 || !cue.tuning.original_visual) return;
    const auto curve = cue.tuning.curve != kja_redcue::Curve::Auto ? cue.tuning.curve :
        (cue.warning.lead <= cue.tuning.fast_max_lead_ms ? kja_redcue::Curve::Fast : kja_redcue::Curve::Normal);
    const auto env = kja_redcue::envelope(cue.warning.age, cue.warning.lead, curve);

    // The backface-only expanded Ghoul2 silhouette is occluded by the body
    // and by scene depth. Keep the normal body and its materials in the scene.
    refEntity_t shell = model;
    shell.customShader = presentRim;
    shell.renderfx |= RF_NOSHADOW;
    shell.renderfx &= ~(RF_RGB_TINT | RF_ALPHA_FADE | RF_FORCE_ENT_ALPHA);
    for (float& scale : shell.modelScale) scale = (scale != 0.f ? scale : 1.f) * 1.017f;
    const auto color = [](float v) { return static_cast<byte>(kja_redflash::clamp(v, 0.f, 1.f) * 255.f + .5f); };
    shell.shaderRGBA[0] = color(cue.tuning.color.x);
    shell.shaderRGBA[1] = color(cue.tuning.color.y);
    shell.shaderRGBA[2] = color(cue.tuning.color.z);
    shell.shaderRGBA[3] = color(env.rim * cue.tuning.intensity);
    cgi_R_AddRefEntityToScene(&shell);

    if (env.flare > .001f) {
        refEntity_t glint{};
        glint.reType = RT_SPRITE;
        glint.customShader = presentGlint;
        PRESENT01_Anchor(*cent.gent, model.origin, glint.origin);
        glint.radius = kja_redflash::clamp(cent.gent->maxs[2] * .23f, 8.f, 35.f) * env.radius_scale;
        glint.rotation = 16.f;
        for (int i = 0; i < 3; ++i) glint.shaderRGBA[i] = shell.shaderRGBA[i];
        glint.shaderRGBA[3] = color(env.flare * cue.tuning.intensity);
        cgi_R_AddRefEntityToScene(&glint);
    }
    if (!cue.warning.drawn) {
        cue.warning.drawn = true;
        gi.Printf("PRESENT01 JA_SCENE actor=%08x curve=%s depth=scene\n", cue.warning.last.actor,
                  curve == kja_redcue::Curve::Fast ? "fast" : "normal");
    }
}

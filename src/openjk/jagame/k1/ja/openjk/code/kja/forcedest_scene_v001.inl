#include "../kja/forcedest_ja_v001.h"

namespace {
struct ForceDestShot {
    unsigned cast;
    unsigned stage;
    int began;
    float radius;
    vec3_t feet;
};
ForceDestShot fdShot{};

void ForceDestGroundWave(int age) {
    constexpr int waveMs = 500;
    if (age >= waveMs || !cg_renderToTextureFX.integer ||
        !cgs.media.halfShieldModel || !cgs.media.refractShader) return;
    const float t = float(age) / waveMs;
    const float size = fdShot.radius * (.1f + .9f * t) / 40.f;
    refEntity_t wave{};
    wave.reType = RT_MODEL;
    wave.hModel = cgs.media.halfShieldModel;
    wave.customShader = cgs.media.refractShader;
    VectorCopy(fdShot.feet, wave.origin);
    wave.origin[2] += 2.f;
    AxisClear(wave.axis);
    VectorScale(wave.axis[0], size, wave.axis[0]);
    VectorScale(wave.axis[1], size, wave.axis[1]);
    VectorScale(wave.axis[2], size * .22f, wave.axis[2]);
    wave.nonNormalizedAxes = qtrue;
    wave.renderfx = RF_DISTORTION | RF_ALPHA_FADE;
    wave.radius = Distance(cg.refdef.vieworg, wave.origin) < 160.f ? 128 : 64;
    wave.shaderRGBA[0] = wave.shaderRGBA[1] = wave.shaderRGBA[2] = 255;
    wave.shaderRGBA[3] = byte(155.f * (1.f - t));
    cgi_R_AddRefEntityToScene(&wave);
}

void ForceDestFrame(qhandle_t shader, const vec3_t centre, const vec3_t right,
                    const vec3_t up, float halfWidth, float halfHeight, float opacity) {
    if (!shader || opacity <= 0.f) return;
    polyVert_t verts[4]{};
    const float u[] = {0.f, 1.f, 1.f, 0.f};
    const float v[] = {0.f, 0.f, 1.f, 1.f};
    for (int i = 0; i < 4; ++i) {
        VectorMA(centre, (2.f * u[i] - 1.f) * halfWidth, right, verts[i].xyz);
        VectorMA(verts[i].xyz, (1.f - 2.f * v[i]) * halfHeight, up, verts[i].xyz);
        verts[i].st[0] = u[i];
        verts[i].st[1] = v[i];
        for (int c = 0; c < 3; ++c) verts[i].modulate[c] = 255;
        verts[i].modulate[3] = byte(255.f * opacity);
    }
    cgi_R_AddPolyToScene(shader, 4, verts);
}
}

void CG_ForceDestClear() { fdShot = {}; }

void CG_ForceDestStage(unsigned cast, unsigned stage, const vec3_t feet, float radius) {
    if (stage < 1 || stage > 3 || (fdShot.cast == cast && stage <= fdShot.stage)) return;
    fdShot.cast = cast;
    fdShot.stage = stage;
    fdShot.began = cg.time;
    fdShot.radius = radius;
    VectorCopy(feet, fdShot.feet);
    if (stage == 3 && gi.cvar("kja_soundfx01_destruction", "0", 0)->integer == 1) {
        const sfxHandle_t release = cgi_S_RegisterSound(
            "sound/kja/soundfx01/destruction_release_v001.wav");
        if (release) cgi_S_StartSound(feet, ENTITYNUM_WORLD, CHAN_AUTO, release);
    }
}

void CG_ForceDestDraw() {
    if (!fdShot.stage) return;
    const int age = cg.time - fdShot.began;
    if (age < 0) { CG_ForceDestClear(); return; }
    const float flashGain = KJA_FeedbackFlashGain();
    if (fdShot.stage == 3 && flashGain > 0.f) ForceDestGroundWave(age);
    const float flashRecovery = Com_Clamp(0.f, 1.f, (age - 70) / 80.f);
    const float plateOpacity = fdShot.stage == 3
        ? flashGain + (1.f - flashGain) * flashRecovery : 1.f;
    const int first[] = {2, 8, 13};
    const int last[] = {7, 12, 43};
    const unsigned stage = fdShot.stage - 1;
    const int frame = first[stage] + age * 30 / 1000;
    if (frame > last[stage]) return;
    char name[64];
    Com_sprintf(name, sizeof(name), "gfx/kja/forcedest01/rupture_%04d", frame);
    const qhandle_t shader = cgi_R_RegisterShader(name);
    // The approved plate was rendered at ortho width=3.15 * authored radius.
    // The reference target was 0.67m above ground at authored radius 1.55m.
    vec3_t centre;
    VectorCopy(fdShot.feet, centre);
    centre[2] += fdShot.radius * (0.67f / 1.55f);
    ForceDestFrame(shader, centre, cg.refdef.viewaxis[1], cg.refdef.viewaxis[2],
                   fdShot.radius * 1.575f, fdShot.radius * .7875f, plateOpacity);
}

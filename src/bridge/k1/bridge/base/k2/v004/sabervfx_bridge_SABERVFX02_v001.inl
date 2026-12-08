// Source only. Included immediately before SABERVFX01 in the compiled root.
#include "sabervfx_state_SABERVFX02_v001.h"
namespace sabervfx01 {
bool live();
}
namespace sabervfx02 {
struct Setting {
    bool on = false;
    float gain = 1;
};
bool enabled = true;
Setting trail_gate{true, 1}, light, pause, kick, cut_glow, thrown, pitch, burns;
kja_sabervfx02::Gate state{};
uint64_t barrier = 0, logged = 0;
unsigned accepted = 0;
bool gating() {
    return enabled && trail_gate.on;
}
void clear(uint64_t cutoff) {
    state.clear();
    barrier = cutoff;
}
bool event(const kja_vfx_event& e, const kja_loadout& gear) {
    if (!kja_sabervfx02::tagged(e.reserved2)) return false;
    // Consume even when disabled or malformed: a state record is never FP input.
    if (!gating() || !sabervfx01::live() || e.qpc <= barrier || e.kind != KJA_VFX_SWING || e.owner != gear.player_id ||
        e.revision != gear.revision)
        return true;
    const auto& w = (e.flags & KJA_VFX_LEFT) ? gear.left : gear.right;
    if (!kja_vfx_saber(w.weapon_class) || w.object_id != e.item_id || w.base_item != e.base_item ||
        w.weapon_class != e.weapon_class)
        return true;
    const bool edge = ((state.word ^ e.reserved2) & kja_sabervfx02::action_bit) != 0;
    if (!state.accept(e.reserved2, e.qpc)) return true;
    ++accepted;
    const auto now = GetTickCount64();
    if (edge && (!logged || now - logged >= 250)) {
        logged = now;
        log("SABERVFX02 event kind=trail_gate move=%u action=%d flight=%d blades=%u seq=%u accepted=%u",
            e.reserved2 & 1023u, int((e.reserved2 & kja_sabervfx02::action_bit) != 0),
            int((e.reserved2 & kja_sabervfx02::flight_bit) != 0), kja_sabervfx02::blades(e.reserved2), e.sequence,
            accepted);
    }
    return true;
}
Setting setting(const wchar_t* ini, const wchar_t* key, const wchar_t* gain, bool def = false) {
    Setting s{};
    s.on = GetPrivateProfileIntW(L"kja", key, def ? 1 : 0, ini) != 0;
    wchar_t text[48]{};
    GetPrivateProfileStringW(L"kja", gain, L"1", text, 48, ini);
    const double v = wcstod(text, nullptr);
    s.gain = std::isfinite(v) ? float(std::clamp(v, 0., 2.)) : 0;
    return s;
}
void blocked(const char* name, Setting& s, const char* reason) {
    if (s.on) log("SABERVFX02 event kind=%s requested=1 effective=0 reason=%s", name, reason);
    s.on = false; // Unqualified paths remain unavailable even if requested in an INI.
}
void configure(const wchar_t* ini) {
    enabled = GetPrivateProfileIntW(L"kja", L"sabervfx02", 1, ini) != 0;
    trail_gate = setting(ini, L"sabervfx_trail_gate", L"sabervfx_trail_gate_gain", true);
    light = setting(ini, L"sabervfx_dynamic_light", L"sabervfx_dynamic_light_gain");
    pause = setting(ini, L"sabervfx_hit_pause", L"sabervfx_hit_pause_gain");
    kick = {false, 1};     // only SABERVFX3A reads its working switch/gain
    cut_glow = {false, 1}; // setting/event owner is SABERVFX03
    thrown = {false, 1};   // SABERVFX03C owns analytic throw settings
    pitch = setting(ini, L"sabervfx_pitch", L"sabervfx_pitch_gain");
    burns = {false, 1}; // SCORE13L owns renderer-attached burns; this is not its effective state.
    blocked("dynamic_light", light, "no_qualified_four_light_pool");
    blocked("hit_pause", pause, "no_draw_only_pose_hold");
    kick.on = false; // SABERVFX03 owns the working comfort switch and its single config line
    // Cut glow/smoke are implemented and configured by SABERVFX03.
    thrown.on = false; // SABERVFX03 now owns the optional analytic ribbon + one-shot cues.
    blocked("pitch", pitch, "no_voice_pitch_control_grains_owned_by_SABERVFX03D");
    // SCORE13L attaches short burns only to fresh, identity-matched native triangles.
    clear(kja::now());
    // Printing the local placeholders as 0 misled the 13l triage ("SABERVFX02 burns=0 cut_glow=0").
    log("SABERVFX02 config v002 enabled=%d trail_gate=%d/%.2f light=%d/%.2f pause=%d/%.2f kick=owner:SABERVFX03 cut_glow=owner:SABERVFX03 throw=owner:SABERVFX03C pitch=%d/%.2f burns=owner:SCORE13L deferred=dynamic_light,hit_pause,pitch skin_burn_owner=SCORE13L camera_owner=SABERVFX03 cut_glow_owner=SABERVFX03",
        int(enabled), int(trail_gate.on), trail_gate.gain, int(light.on), light.gain, int(pause.on), pause.gain,
        int(pitch.on), pitch.gain);
}
}

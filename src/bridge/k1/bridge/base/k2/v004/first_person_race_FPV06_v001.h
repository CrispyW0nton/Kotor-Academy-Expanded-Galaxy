#pragma once
// F / FPV06 pure planning. The separately gated native FPV06 adapter resolves exact current multi-mesh trees; this
// policy never reads native memory.
#include <cmath>
#include <initializer_list>
#include <cstddef>
#include <cstdint>
namespace kja_fpv06 {
inline bool ieq(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        const char x = *a >= 'A' && *a <= 'Z' ? char(*a + 32) : *a;
        const char y = *b >= 'A' && *b <= 'Z' ? char(*b + 32) : *b;
        if (x != y) return false;
        ++a;
        ++b;
    }
    return *a == *b;
}
enum class Race { unsupported, wookiee_m, wookiee_f, rodian_m, trandoshan_m, duros_m };
inline Race race(const char* model) {
    for (const char* n : {"kja_wmclr01", "kja_wmclr02", "kja_wmclr03", "kja_wmclr04", "kja_wmclr05", "kja_wmclr06"})
        if (ieq(model, n)) return Race::wookiee_m;
    for (const char* n : {"kja_wfclr01", "kja_wfclr02", "kja_wfclr03", "kja_wfclr04", "kja_wfclr05"})
        if (ieq(model, n)) return Race::wookiee_f;
    if (ieq(model, "kja_wookm_pc")) return Race::wookiee_m;
    if (ieq(model, "kja_wookf_pc")) return Race::wookiee_f;
    if (ieq(model, "kja_rodm_pc")) return Race::rodian_m;
    if (ieq(model, "kja_tranm_pc")) return Race::trandoshan_m;
    if (ieq(model, "kja_durom_pc")) return Race::duros_m;
    return Race::unsupported;
}
struct Mesh {
    const char* name = nullptr;
    bool rendered = false;
};
enum class Result { disabled, unsupported, invalid, unsplit_arms, ready };
struct Plan {
    Result result = Result::invalid;
    uint16_t show[128]{}, hide[128]{};
    unsigned shown = 0, hidden = 0;
    float eye_height_m = 0;
};
inline bool arm_fur(Race r, const char* name) {
    if (r == Race::wookiee_m) return ieq(name, "RFur") || ieq(name, "LFurn");
    if (r == Race::wookiee_f)
        return ieq(name, "RFrArmFur") || ieq(name, "RBcpFur") || ieq(name, "LFrArmFur") || ieq(name, "LBcpFur");
    return false;
}
// Input must be a freshly resolved current-body snapshot with a same-generation eye midpoint (eyeLA/eyeRA, in metres
// above feet). No retained native pointers. Invisible native meshes stay invisible; show means preserve, never force
// on.
inline Plan plan(bool enabled, const char* model, const Mesh* meshes, std::size_t n, float eye_height_m,
                 bool eye_same_generation) {
    Plan p{};
    if (!enabled) {
        p.result = Result::disabled;
        return p;
    }
    const Race r = race(model);
    if (r == Race::unsupported) {
        p.result = Result::unsupported;
        return p;
    }
    if (!meshes || !n || n > 128 || !eye_same_generation || !std::isfinite(eye_height_m) || eye_height_m < .5f ||
        eye_height_m > 3.f)
        return p;
    unsigned left = 0, right = 0;
    for (std::size_t i = 0; i < n; ++i) {
        const auto& m = meshes[i];
        if (!m.name || !*m.name) return Plan{};
        for (std::size_t j = 0; j < i; ++j)
            if (ieq(m.name, meshes[j].name)) return Plan{};
        if (ieq(m.name, "Arms")) {
            p = Plan{};
            p.result = Result::unsplit_arms;
            return p;
        }
        const bool l = ieq(m.name, "LArm"), rr = ieq(m.name, "RArm");
        left += l ? 1u : 0u;
        right += rr ? 1u : 0u;
        if (!m.rendered) continue;
        if (l || rr || arm_fur(r, m.name))
            p.show[p.shown++] = static_cast<uint16_t>(i);
        else
            p.hide[p.hidden++] = static_cast<uint16_t>(i);
    }
    if (left != 1 || right != 1 || !p.hidden) return Plan{};
    p.eye_height_m = eye_height_m;
    p.result = Result::ready;
    return p;
}
} // namespace kja_fpv06

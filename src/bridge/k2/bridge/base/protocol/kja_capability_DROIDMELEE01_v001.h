#pragma once
// Pure shared header: no engine, no Windows, no globals, C++14-safe (the JA game includes it through
// kja_brain_ENEMYAI05_v002.h).
//
// In the K2 world no owned droid ever moves into the player's capsule. Root cause: empty-handed droids fell through to
// the humanoid ENEMY03 brawler profile (102per: 7 Mk I + 2 l_astro02 pressed to 0.90 m).
//
// Data: patches/kja_capability_DROIDMELEE01_v001.ini.
//   [model.<model>] strike=g0a1@0.50,... (legal strike = g*a*/m*a*, >= 2 moving nodes, not an idle copy, carries 'hit'.
//   measured by clip_motion_v001.py), strike_nohit=..., melee_ok=0|1. [override.<model>] melee_ok=1 adds the
//   strike_nohit clips with a default contact frame (hit time -1 = 0.5 x clip length).
//   melee_ok(model) = declared melee_ok AND a non-empty legal set. A non-humanoid model missing from the file = 0 (fail closed).
//   melee_ok_live = melee_ok(model) AND a melee route (melee item in the right hand, a creature-weapon slot, or
//   unarmed_route=1 with an empty right hand).
// v016final: CREATURE02-owned bodies are EXEMPT
//   from the gate. CREATURE02 authors their contact windows (rancor/Oberon/nydak clips carry no 'hit' event), so the gate's
//   melee_ok=0 / STANDOFF / native refusal / floor clamp must never apply to them. [override.<model>] creature_owned=1 or a
//   [general] creature_owned_labels=<globs> match makes judge return the humanoid verdict (gate not applied, live=1.
//   Without those keys nothing changes.
// Geometry (all planar, metres): floor = K2 hitradius(self) + hitradius(target) + contact_margin_m; standoff_min =
// max(standoff_min_m, floor + 1.0). inward_clamp removes the inward radial component of a JA move that would end inside
// the floor (G1); radial_clamp projects an ingested K2 transform that came closer and ended inside the floor onto the
// floor circle (G2, the hard guarantee).
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace kja_dm01 {
constexpr float DefaultHitRadiusM = .25f, DefaultMarginM = .25f, DefaultStandoffMinM = 2.5f, StandoffPadM = 1.f,
                DefaultStandoffRadiusM = 5.f;
constexpr float PartyScanM = 3.f; // JA glue: party members closer than this (+ floor) are clamped against
constexpr int MaxStrike = 8, MaxNoHit = 4, MaxModels = 64;

// geometry ----------------------------------------------------------------------------------------------------------
inline float sane_radius(float r) {
    return std::isfinite(r) && r > 0.f && r < 5.f ? r : DefaultHitRadiusM;
}
inline float floor_m(float hit_self, float hit_target, float margin) {
    const float m = std::isfinite(margin) && margin >= 0.f && margin <= 2.f ? margin : DefaultMarginM;
    return sane_radius(hit_self) + sane_radius(hit_target) + m;
}
inline float standoff_min(float floor, float cfg_min) {
    const float c = std::isfinite(cfg_min) && cfg_min > 0.f ? cfg_min : DefaultStandoffMinM;
    return std::max(c, floor + StandoffPadM);
}
// G1: (mx,my) = the move this think (any length; the glue writes it as a usercmd direction), (tx,ty) = target relative
// to the mover, step = metres the full move covers this think. When the move has an inward radial component AND would
// end closer than `floor`, that component is removed (the tangential part stays). Returns true when the move changed.
inline bool inward_clamp(float& mx, float& my, float tx, float ty, float step, float floor) {
    if (!(floor > 0.f)) return false;
    const float d = std::sqrt(tx * tx + ty * ty);
    if (d < 1e-4f) return false;
    const float n = std::sqrt(mx * mx + my * my);
    if (n < 1e-6f) return false;
    const float ux = tx / d, uy = ty / d, radial = mx * ux + my * uy;
    if (radial <= 0.f) return false;                                      // moving away or tangentially
    const float s = (std::isfinite(step) && step > 0.f ? step : 0.f) / n; // metres per unit of (mx,my)
    const float px = tx - mx * s, py = ty - my * s;                       // target relative to the predicted spot
    if (d >= floor && std::sqrt(px * px + py * py) >= floor) return false;
    mx -= radial * ux;
    my -= radial * uy;
    return true;
}
// G2: (ox,oy) = the K2 feet before, (nx,ny) = the JA feet ingested now, (tx,ty) = the target feet (all world, planar).
// New feet inside the floor AND closer than before are projected onto the floor circle; an outward or tangential step
// and a step that ends outside the floor are kept. Returns true when the feet changed.
inline bool radial_clamp(float& nx, float& ny, float ox, float oy, float tx, float ty, float floor) {
    if (!(floor > 0.f)) return false;
    const float ndx = nx - tx, ndy = ny - ty, nd = std::sqrt(ndx * ndx + ndy * ndy);
    if (nd >= floor) return false;
    const float odx = ox - tx, ody = oy - ty, od = std::sqrt(odx * odx + ody * ody);
    if (nd >= od - 1e-4f) return false; // not closer than before (the target walked in, or a slide)
    float ux = ndx, uy = ndy, u = nd;
    if (u < 1e-4f) {
        ux = odx;
        uy = ody;
        u = od;
    } // exactly on the target centre: back out the way it came
    if (u < 1e-4f) {
        ux = 1.f;
        uy = 0.f;
        u = 1.f;
    }
    nx = tx + ux / u * floor;
    ny = ty + uy / u * floor;
    return true;
}

// grant transport helpers (the bits live in the ENEMYAI05 extension word, kja_eai05::Ext) -----------------------------
// floor in 4 cm steps (7 bits: <= 5.08 m, rounded UP so the JA floor is never smaller than K2's); standoff_min_m in 0.5
// m steps above 2.5 m (2 bits).
inline unsigned floor_q(float floor) {
    if (!(floor > 0.f)) return 0u;
    const float q = std::ceil(floor * 25.f - 1e-3f);
    return q > 127.f ? 127u : q < 1.f ? 1u : unsigned(q);
}
inline float floor_of_q(unsigned q) {
    return float(q & 127u) * .04f;
}
inline unsigned standoff_k(float cfg_min) {
    if (!(cfg_min > DefaultStandoffMinM)) return 0u;
    const float k = std::floor((cfg_min - DefaultStandoffMinM) / .5f + .5f);
    return k > 3.f ? 3u : unsigned(k);
}
inline float standoff_cfg_of_k(unsigned k) {
    return DefaultStandoffMinM + .5f * float(k & 3u);
}

// capability table ----------------------------------------------------------------------------------------------------
struct Cap {
    char model[33]{};
    bool declared = false, melee_ok = false, unverified = false, override_set = false, override_ok = false;
    bool creature_owned =
        false; // v016final: [override.<model>] creature_owned=1 (CREATURE02 owns this body: gate exempt)
    int nstrike = 0;
    char strike[MaxStrike][9]{};
    float hit_s[MaxStrike]{}; // hit time in s; -1 = default contact frame (D2)
    int nnohit = 0;
    char nohit[MaxNoHit][9]{};
};
// right hand kind: 0 none, 1 melee item, 2 ranged item (callers classify their own weapon classes)
enum Right : unsigned { HAND_NONE = 0, HAND_MELEE = 1, HAND_RANGED = 2 };
struct Config {
    bool enabled = false, fail_closed = true, unarmed_route = true, native_melee_gate = true, contact_clamp = true,
         legacy_gate = true, ja_floor = true;
    float contact_margin_m = DefaultMarginM, standoff_min_m = DefaultStandoffMinM;
    char nonhumanoid_labels[256] =
        "Droid_*,Lite_Droid_*,Unique_Droid_*,Turret_*,Creature_*,Malachor_Beast_*,Party_NPC_G0T0,Party_NPC_T3M3,Clan_Ordo_Basilisk*,Basilisk_Camp_*";
    char humanoid_labels[160] =
        "Droid_NPC_hk50,Droid_NPC_hk51,Party_NPC_HK47*"; // humanoid rigs (P_HK47): D3 keeps them humanoid
    char creature_owned_labels[160] = ""; // v016final: appearance labels CREATURE02 owns (globs); empty = none
    Cap caps[MaxModels]{};
    int ncaps = 0;
    uint32_t unknown_keys = 0, bad_values = 0;
    char diag[256]{};
};
inline void lower(char* s) {
    for (; *s; ++s) *s = char(std::tolower((unsigned char)*s));
}
inline const char* skip(const char* s) {
    while (*s == ' ' || *s == '\t') ++s;
    return s;
}
inline bool iglob(const char* p, const char* s) {
    if (!*p) return !*s;
    if (*p == '*') return iglob(p + 1, s) || (*s && iglob(p, s + 1));
    return *s && (*p == '?' || std::tolower((unsigned char)*p) == std::tolower((unsigned char)*s)) &&
           iglob(p + 1, s + 1);
}
// comma list, spaces trimmed; f(token) returns false to stop (then each returns false)
template <class F> inline bool each(const char* list, F&& f) {
    char t[64];
    const char* s = list;
    while (s && *s) {
        s = skip(s);
        size_t n = 0;
        while (s[n] && s[n] != ',') ++n;
        size_t m = n;
        while (m && (s[m - 1] == ' ' || s[m - 1] == '\t')) --m;
        if (m) {
            if (m >= sizeof t) return false;
            std::memcpy(t, s, m);
            t[m] = 0;
            if (!f(static_cast<const char*>(t))) return false;
        }
        s += n;
        if (*s == ',') ++s;
    }
    return true;
}
inline bool any_glob(const char* patterns, const char* value) {
    if (!patterns || !*patterns || !value || !*value) return false;
    bool hit = false;
    each(patterns, [&](const char* p) {
        if (iglob(p, value)) hit = true;
        return true;
    });
    return hit;
}
inline void note(Config& c, const char* what, const char* key) {
    const size_t u = std::strlen(c.diag);
    if (u + std::strlen(what) + std::strlen(key) + 3 < sizeof(c.diag))
        std::snprintf(c.diag + u, sizeof(c.diag) - u, "%s%s; ", what, key);
}
inline Cap* find(Config& c, const char* model) {
    char m[33]{};
    if (!model || std::strlen(model) >= sizeof m) return nullptr;
    std::strcpy(m, model);
    lower(m);
    for (int i = 0; i < c.ncaps; ++i)
        if (!std::strcmp(c.caps[i].model, m)) return &c.caps[i];
    return nullptr;
}
inline const Cap* lookup(const Config& c, const char* model) {
    if (!model || !*model) return nullptr;
    char m[33]{};
    if (std::strlen(model) >= sizeof m) return nullptr;
    std::strcpy(m, model);
    lower(m);
    // trim trailing blanks (2DA cells)
    for (size_t n = std::strlen(m); n && (m[n - 1] == ' ' || m[n - 1] == '\t'); --n) m[n - 1] = 0;
    for (int i = 0; i < c.ncaps; ++i)
        if (!std::strcmp(c.caps[i].model, m)) return &c.caps[i];
    return nullptr;
}
inline Cap* add(Config& c, const char* model) {
    if (Cap* x = find(c, model)) return x;
    if (c.ncaps >= MaxModels || !model || !*model || std::strlen(model) >= sizeof(c.caps[0].model)) return nullptr;
    Cap& x = c.caps[c.ncaps++];
    x = Cap{};
    std::strcpy(x.model, model);
    lower(x.model);
    return &x;
}
inline bool clip_name_ok(const char* s) {
    const size_t n = std::strlen(s);
    if (!n || n > 8) return false;
    for (const char* a = s; *a; ++a)
        if (!std::isalnum((unsigned char)*a) && *a != '_') return false;
    return true;
}
inline bool strike_named(const char* s) {
    return (s[0] == 'g' || s[0] == 'm' || s[0] == 'G' || s[0] == 'M') && std::strchr(s, 'a') != nullptr;
}
inline void apply(Config& c, const char* section, const char* key, const char* v) {
    bool known = true, ok = true;
    auto is = [&](const char* k) { return !std::strcmp(key, k); };
    auto B = [&](bool& dst) {
        ok = (!std::strcmp(v, "0") || !std::strcmp(v, "1"));
        if (ok) dst = v[0] == '1';
    };
    auto F = [&](float lo, float hi, float& dst) {
        char* e = nullptr;
        const float f = std::strtof(v, &e);
        ok = e != v && !*skip(e) && std::isfinite(f) && f >= lo && f <= hi;
        if (ok) dst = f;
    };
    if (!std::strcmp(section, "general")) {
        if (is("enabled"))
            B(c.enabled);
        else if (is("fail_closed")) {
            bool b = true;
            B(b);
            if (ok && !b) {
                ok = false;
            }
        } // only fail-closed is supported
        else if (is("unarmed_route"))
            B(c.unarmed_route);
        else if (is("native_melee_gate"))
            B(c.native_melee_gate);
        else if (is("contact_clamp"))
            B(c.contact_clamp);
        else if (is("legacy_gate"))
            B(c.legacy_gate);
        else if (is("ja_floor"))
            B(c.ja_floor);
        else if (is("contact_margin_m"))
            F(0.f, 2.f, c.contact_margin_m);
        else if (is("standoff_min_m"))
            F(2.5f, 4.f, c.standoff_min_m);
        else if (is("nonhumanoid_labels")) {
            ok = std::strlen(v) < sizeof c.nonhumanoid_labels;
            if (ok) std::strcpy(c.nonhumanoid_labels, v);
        } else if (is("humanoid_labels")) {
            ok = std::strlen(v) < sizeof c.humanoid_labels;
            if (ok) std::strcpy(c.humanoid_labels, v);
        } else if (is("creature_owned_labels")) {
            ok = std::strlen(v) < sizeof c.creature_owned_labels;
            if (ok) std::strcpy(c.creature_owned_labels, v);
        } else
            known = false;
    } else if (!std::strncmp(section, "model.", 6) || !std::strncmp(section, "override.", 9)) {
        const bool over = section[0] == 'o';
        Cap* x = add(c, section + (over ? 9 : 6));
        if (!x) {
            ++c.bad_values;
            note(c, "too many models ", section);
            return;
        }
        if (over) {
            if (is("melee_ok")) {
                bool b = false;
                B(b);
                if (ok) {
                    x->override_set = true;
                    x->override_ok = b;
                }
            } else if (is("creature_owned")) {
                bool b = false;
                B(b);
                if (ok) x->creature_owned = b;
            } // v016final: CREATURE02 exemption
            else
                known = false;
        } else if (is("melee_ok"))
            B(x->declared);
        else if (is("strike")) {
            x->nstrike = 0;
            ok = each(v, [&](const char* t) {
                if (x->nstrike >= MaxStrike) return false;
                char nm[16]{};
                float hit = -1.f;
                const char* at = std::strchr(t, '@');
                const size_t n = at ? size_t(at - t) : std::strlen(t);
                if (!n || n >= 9) return false;
                std::memcpy(nm, t, n);
                nm[n] = 0;
                lower(nm);
                if (!clip_name_ok(nm) || !strike_named(nm)) return false;
                if (at) {
                    char* e = nullptr;
                    hit = std::strtof(at + 1, &e);
                    if (e == at + 1 || *e || !std::isfinite(hit) || hit < 0.f || hit > 10.f) return false;
                }
                std::strcpy(x->strike[x->nstrike], nm);
                x->hit_s[x->nstrike] = hit;
                ++x->nstrike;
                return true;
            });
        } else if (is("strike_nohit")) {
            x->nnohit = 0;
            ok = each(v, [&](const char* t) {
                if (x->nnohit >= MaxNoHit) return false;
                char nm[16]{};
                if (std::strlen(t) >= 9) return false;
                std::strcpy(nm, t);
                lower(nm);
                if (!clip_name_ok(nm) || !strike_named(nm)) return false;
                std::strcpy(x->nohit[x->nnohit++], nm);
                return true;
            });
        } else if (is("why")) {
            if (!std::strncmp(v, "UNVERIFIED", 10)) x->unverified = true;
        } else if (is("chain") || is("placeholder")) {
        } // documentation (measured supermodel chain / placeholder clips)
        else
            known = false;
    } else
        known = false;
    if (!known) {
        ++c.unknown_keys;
        note(c, "unknown key ", key);
    } else if (!ok) {
        ++c.bad_values;
        note(c, "bad value ", key);
    }
}
// melee_ok = declared AND a non-empty legal set; an override decides alone (melee_ok=1 adds the strike_nohit clips with
// the default contact frame); an unverified model needs an override.
inline void finalize(Config& c) {
    for (int i = 0; i < c.ncaps; ++i) {
        Cap& x = c.caps[i];
        if (x.override_set && x.override_ok) {
            for (int k = 0; k < x.nnohit && x.nstrike < MaxStrike; ++k) {
                bool dup = false;
                for (int j = 0; j < x.nstrike; ++j) dup = dup || !std::strcmp(x.strike[j], x.nohit[k]);
                if (!dup) {
                    std::strcpy(x.strike[x.nstrike], x.nohit[k]);
                    x.hit_s[x.nstrike] = -1.f;
                    ++x.nstrike;
                }
            }
            x.melee_ok = x.nstrike > 0;
        } else if (x.override_set)
            x.melee_ok = false;
        else
            x.melee_ok = x.declared && x.nstrike > 0 && !x.unverified;
    }
}
inline bool parse(const char* text, Config& c) {
    c = Config{};
    c.enabled = true;
    char section[64] = ""; // a readable file enables the gate unless [general] enabled=0
    while (text && *text) {
        char line[512];
        size_t n = 0;
        while (text[n] && text[n] != '\n') ++n;
        const size_t m = n < sizeof(line) - 1 ? n : sizeof(line) - 1;
        std::memcpy(line, text, m);
        line[m] = 0;
        text += n;
        if (*text) ++text;
        for (char* p = line; *p; ++p)
            if (*p == ';' || *p == '#') {
                *p = 0;
                break;
            }
        size_t L = std::strlen(line);
        while (L && (line[L - 1] == '\r' || line[L - 1] == ' ' || line[L - 1] == '\t')) line[--L] = 0;
        const char* s = skip(line);
        if (!*s) continue;
        if (*s == '[') {
            const char* e = std::strchr(s, ']');
            if (!e || size_t(e - s - 1) >= sizeof(section)) {
                ++c.bad_values;
                section[0] = 0;
                continue;
            }
            std::memcpy(section, s + 1, size_t(e - s - 1));
            section[e - s - 1] = 0;
            lower(section);
            continue;
        }
        if (!section[0]) continue;
        const char* eq = std::strchr(s, '=');
        if (!eq) {
            ++c.bad_values;
            continue;
        }
        char key[64]{};
        size_t k = size_t(eq - s);
        while (k && (s[k - 1] == ' ' || s[k - 1] == '\t')) --k;
        if (k >= sizeof(key)) {
            ++c.unknown_keys;
            continue;
        }
        std::memcpy(key, s, k);
        lower(key);
        apply(c, section, key, skip(eq + 1));
    }
    finalize(c);
    return c.bad_values == 0;
}
inline bool melee_ok(const Config& c, const char* model) {
    const Cap* x = lookup(c, model);
    return x && x->melee_ok;
}
inline bool ieq(const char* a, const char* b) {
    for (; *a && *b; ++a, ++b)
        if (std::tolower((unsigned char)*a) != std::tolower((unsigned char)*b)) return false;
    return *a == *b;
}
// G5: only the model's own legal strike clips may present a strike (never b*a*, castout*, ctaunt, taunt or a
// placeholder).
inline bool legal_strike(const Cap* x, const char* clip) {
    if (!x || !x->melee_ok || !clip) return false;
    for (int k = 0; k < x->nstrike; ++k)
        if (ieq(x->strike[k], clip)) return true;
    return false;
}
inline bool route_ok(unsigned right, bool natural, bool unarmed_route) {
    return right == HAND_MELEE || natural || (right == HAND_NONE && unarmed_route);
}
inline bool nonhumanoid(const Config& c, const char* label, bool natural = false) {
    if (any_glob(c.humanoid_labels, label)) return false;
    return any_glob(c.nonhumanoid_labels, label) || (natural && !(label && *label));
}
// v016final: CREATURE02 owns this body (label glob or [override.<model>] creature_owned=1).
inline bool creature_owned(const Config& c, const char* label, const char* model) {
    if (any_glob(c.creature_owned_labels, label)) return true;
    const Cap* x = lookup(c, model);
    return x && x->creature_owned;
}
inline int creature_owned_models(const Config& c) {
    int n = 0;
    for (int i = 0; i < c.ncaps; ++i) n += c.caps[i].creature_owned;
    return n;
}
struct Verdict {
    bool gate = false, nonhumanoid = false, known = false, melee_ok = false, route = false, live = true, exempt = false;
    const Cap* cap = nullptr;
};
// The capability verdict for one body. Humanoids (and everything while the gate is off) stay live=true: the gate never
// applies.
inline Verdict judge(const Config& c, const char* label, const char* model, unsigned right, bool natural) {
    Verdict v;
    v.gate = c.enabled;
    if (!v.gate) return v;
    v.nonhumanoid = nonhumanoid(c, label, natural);
    if (!v.nonhumanoid) return v;
    if (creature_owned(c, label, model)) {
        v.nonhumanoid = false;
        v.exempt = true;
        return v;
    } // v016final: CREATURE02 owns it (gate not applied)
    v.cap = lookup(c, model);
    v.known = v.cap != nullptr;
    v.melee_ok = v.cap && v.cap->melee_ok;
    v.route = route_ok(right, natural, c.unarmed_route);
    v.live = v.melee_ok && v.route;
    return v;
}
// G3 (K2 L1/L2 gates): refuse K2's own attack / combat round for a non-party body whose verdict is not live and that
// holds no ranged item in either hand (it could only melee).
inline bool native_refuse(const Verdict& v, bool party, bool ranged_hand) {
    return v.gate && v.nonhumanoid && !v.live && !party && !ranged_hand;
}
// Legacy selection (ENEMYAI05 off): a humanoid melee profile (melee=1, no appearance= LABEL restriction) never takes a
// non-humanoid body that may not melee.
inline bool legacy_refuse(const Verdict& v, bool profile_melee, bool profile_has_label) {
    return v.gate && v.nonhumanoid && !v.live && profile_melee && !profile_has_label;
}
inline void strike_text(const Cap* x, char* out, size_t n) {
    out[0] = 0;
    size_t u = 0;
    if (!x || !x->nstrike) {
        std::snprintf(out, n, "-");
        return;
    }
    for (int k = 0; k < x->nstrike && u < n; ++k) {
        const int w = x->hit_s[k] >= 0.f
                          ? std::snprintf(out + u, n - u, "%s%s@%.2f", u ? "," : "", x->strike[k], double(x->hit_s[k]))
                          : std::snprintf(out + u, n - u, "%s%s@default", u ? "," : "", x->strike[k]);
        if (w > 0) u += size_t(w);
    }
}
} // namespace kja_dm01

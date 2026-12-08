#pragma once
// Per weapon MODEL first-person hand contacts on the body-arm path (FPWEAP02). The male Wookiee's rhand/lhand weapon
// hooks are the human hooks inside a hand about twice the human size, so every blaster grip went through the palm and
// the curled fingers closed on air. Offline fits (FPANIM02 fpgrip_fit_v004.py, per model resref and body prefix) give,
// per hand.
//   r (right weapon in the right hand) / l (left weapon in the left hand, dual).
//      hook qx qy qz qw px py pz absolute node-local of the hand's weapon hook (rhand / lhand under <s>hand_g) - only its translation
//                                    differs from the body rest (the barrel direction FPWEAP02 measured is unchanged).
//      shift x y z hand-target shift in the weapon's bullethook axes (x = side, y = barrel, z = up) that keeps the WEAPON
//                                    where FPWEAP02 frames it (the approved view): only the hand moves relative to the gun.
//      node <name> qx qy qz qw px py pz node-local finger transforms (K2 finger nodes; fpj_ ring/pinky joints via FPJOINT01).
//   s (support = left hand on the right weapon, two-handed).
//      support x y z left hand node relative to the RIGHT hand node, bullethook axes.
//      axes bx by bz ux uy uz left hand-local axes turned onto barrel / up (FPRIFLE01 offhand_axes convention).
//      node... Left finger locals.
// A per-model row wins over the FPRIFLE01 family rows for the same side; no row = h26e / FPRIFLE01 behaviour exactly.
// Pure: no native reads. Table file: one row per line "<body_prefix> <model> <r|l|s> <key> values...", '#' comments.
#include <cstdio>
#include "fpfix_policy_FPFIX01_v001.h"
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <vector>
namespace kja_fpgrip {
struct Node {
    char name[16]{};
    double q[4]{0, 0, 0, 1}, p[3]{};
};
struct Row {
    char body[24]{}, model[17]{};
    char side = 0;
    bool has_hook = false, has_shift = false, has_support = false, has_axes = false;
    double hook_q[4]{0, 0, 0, 1}, hook_p[3]{}, shift[3]{}, support[3]{}, axis_b[3]{}, axis_u[3]{};
    int n = 0;
    Node nodes[12];
};
inline bool enabled = false; // [kja] fp_grip01 (0 = h26e / FPRIFLE01 behaviour)
inline std::vector<Row> table;
inline unsigned bad_lines = 0, models = 0;
inline char lower(char c) {
    return c >= 'A' && c <= 'Z' ? char(c + 32) : c;
}
inline bool ieq(const char* a, const char* b) {
    if (!a || !b) return false;
    for (; *a && *b; ++a, ++b)
        if (lower(*a) != lower(*b)) return false;
    return *a == *b;
}
inline bool prefix(const char* s, const char* p) {
    if (!p || !p[0]) return true;
    if (!s) return false;
    for (int k = 0; p[k]; ++k)
        if (!s[k] || lower(s[k]) != lower(p[k])) return false;
    return true;
}
inline bool finite_all(const double* v, int n) {
    for (int i = 0; i < n; ++i)
        if (!std::isfinite(v[i])) return false;
    return true;
}
inline Row* find_or_add(const char* body, const char* model, char side) {
    for (auto& r : table)
        if (r.side == side && ieq(r.body, body) && ieq(r.model, model)) return &r;
    Row r{};
    strncpy_s(r.body, body, _TRUNCATE);
    strncpy_s(r.model, model, _TRUNCATE);
    for (char* c = r.model; *c; ++c) *c = lower(*c);
    r.side = side;
    table.push_back(r);
    return &table.back();
}
// Parse one line; false = malformed (counted, skipped).
inline bool parse_line(char* line) {
    for (char* c = line; *c; ++c)
        if (*c == '\r' || *c == '\n' || *c == '#') {
            *c = 0;
            break;
        }
    char* ctx = nullptr;
    const char* tok[16]{};
    int n = 0;
    for (char* t = strtok_s(line, " \t,", &ctx); t && n < 16; t = strtok_s(nullptr, " \t,", &ctx)) tok[n++] = t;
    if (n == 0) return true;
    if (n < 5 || strlen(tok[0]) >= 24 || strlen(tok[1]) > 16 || strlen(tok[2]) != 1) return false;
    const char side = lower(tok[2][0]);
    if (side != 'r' && side != 'l' && side != 's') return false;
    const char* key = tok[3];
    double v[8]{};
    int first = 4;
    char name[16]{};
    if (!strcmp(key, "node")) {
        if (n < 5 || strlen(tok[4]) >= 16) return false;
        strncpy_s(name, tok[4], _TRUNCATE);
        first = 5;
    }
    const int want = !strcmp(key, "hook") || !strcmp(key, "node")         ? 7
                     : !strcmp(key, "axes")                               ? 6
                     : (!strcmp(key, "shift") || !strcmp(key, "support")) ? 3
                                                                          : -1;
    if (want < 0 || n - first != want) return false;
    for (int i = 0; i < want; ++i) {
        char* e = nullptr;
        v[i] = strtod(tok[first + i], &e);
        if (e == tok[first + i] || *e || !std::isfinite(v[i])) return false;
    }
    if (want == 7) {
        const double qn = v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3];
        if (std::fabs(qn - 1) > 1e-3 || std::fabs(v[4]) > 1 || std::fabs(v[5]) > 1 || std::fabs(v[6]) > 1) return false;
    } else
        for (int i = 0; i < want; ++i)
            if (std::fabs(v[i]) > 2) return false;
    Row* r = find_or_add(tok[0], tok[1], side);
    if (!strcmp(key, "hook")) {
        if (side == 's') return false;
        for (int i = 0; i < 4; ++i) r->hook_q[i] = v[i];
        for (int i = 0; i < 3; ++i) r->hook_p[i] = v[4 + i];
        r->has_hook = true;
    } else if (!strcmp(key, "shift")) {
        if (side == 's') return false;
        for (int i = 0; i < 3; ++i) r->shift[i] = v[i];
        r->has_shift = true;
    } else if (!strcmp(key, "support")) {
        if (side != 's') return false;
        for (int i = 0; i < 3; ++i) r->support[i] = v[i];
        r->has_support = true;
    } else if (!strcmp(key, "axes")) {
        if (side != 's') return false;
        for (int i = 0; i < 3; ++i) {
            r->axis_b[i] = v[i];
            r->axis_u[i] = v[3 + i];
        }
        r->has_axes = true;
    } else {
        if (r->n >= 12) return false;
        Node& nd = r->nodes[r->n++];
        strncpy_s(nd.name, name, _TRUNCATE);
        for (int i = 0; i < 4; ++i) nd.q[i] = v[i];
        for (int i = 0; i < 3; ++i) nd.p[i] = v[4 + i];
    }
    return true;
}
inline unsigned load(const wchar_t* path) {
    table.clear();
    bad_lines = 0;
    models = 0;
    if (!path || !path[0]) return 0;
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"rb") || !f) return 0;
    char line[512];
    table.reserve(256);
    while (fgets(line, sizeof(line), f))
        if (!parse_line(line)) ++bad_lines;
    fclose(f);
    for (size_t i = 0; i < table.size(); ++i) {
        bool seen = false;
        for (size_t j = 0; j < i; ++j)
            if (ieq(table[j].model, table[i].model)) seen = true;
        if (!seen) ++models;
    }
    return unsigned(table.size());
}
// Lookup: longest matching body prefix for (map name, model, side).
inline const Row* find(const char* map_name, const char* model, char side) {
    if (!enabled || !model || !model[0]) return nullptr;
    const Row* best = nullptr;
    size_t best_len = 0;
    for (const auto& r : table)
        if (r.side == side && ieq(r.model, model) && prefix(map_name, r.body)) {
            const size_t l = strlen(r.body);
            if (!best || l > best_len) {
                best = &r;
                best_len = l;
            }
        }
    if (!best && kja_fpfix01::enabled) {
        const auto* donor = kja_fpfix01::grip_body(map_name);
        if (donor != map_name)
            for (const auto& r : table)
                if (r.side == side && ieq(r.model, model) && prefix(donor, r.body)) {
                    const size_t l = strlen(r.body);
                    if (!best || l > best_len) {
                        best = &r;
                        best_len = l;
                    }
                }
    }
    return best;
}
} // namespace kja_fpgrip

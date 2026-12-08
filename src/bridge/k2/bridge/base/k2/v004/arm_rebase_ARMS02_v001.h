#pragma once
//  for the twilek female to the jka animations"). Not a skin-weight fault: the arm two-bone IK (pose_core_v004.h retarget)
//  aimed the K2 hand at JA's ABSOLUTE hand position. JA's _humanoid skeleton has its humerus ~17 cm above PFBAM's shoulder
//  socket (rest: 1.514 m vs 1.345 m) and a 0.545 m arm against PFBAM's 0.503 m, so on the female body the hand target sat
//  too close to the shoulder, the elbow folded (BOTH_STAND1: 80 deg vs JA 24 deg) and swung out along JA's elbow pole
//  (upper-arm abduction 44 deg vs JA 14 deg): "chicken-wing" arms. PMBAM sits ~5 cm low and was only mildly affected.
//  With the rebase on, JA's shoulder->hand and shoulder->elbow vectors are re-based on the K2 shoulder socket and scaled by
//  K2/JA arm length, so the K2 arm keeps JA's reach fraction, elbow plane and direction (bone lengths stay K2's).
//  [kja] arms02_rebase: 0 = off (default, byte-identical), 1 = player body, 2 = player and JA-posed NPC/ally bodies.
//  [kja] arms02_maps: comma/space separated, case-insensitive map-name prefixes (default "pfb" = every PC female body);
//    "*" = every map.
//    tuned on JA's absolute hands), 1 rebases there too. Third person is decided per frame from KJA_JA_THIRD_PERSON.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "pose_core_v004.h"
#include <algorithm>
#include <cstdio>
#include <cwchar>
namespace kja_arms02 {
constexpr int max_prefixes = 8, prefix_chars = 16;
struct Config {
    int mode = 0;
    int shape = 0;
    bool first_person = false;
    int count = 0;
    char prefix[max_prefixes][prefix_chars]{};
};
inline Config config{};
inline char lower(char c) {
    return c >= 'A' && c <= 'Z' ? char(c + 32) : c;
}
inline void parse(Config& c, const char* list) {
    c.count = 0;
    if (!list) return;
    for (const char* p = list; *p && c.count < max_prefixes;) {
        while (*p == ',' || *p == ' ' || *p == '\t' || *p == ';') ++p;
        if (!*p) break;
        int k = 0;
        char* out = c.prefix[c.count];
        while (*p && *p != ',' && *p != ' ' && *p != '\t' && *p != ';') {
            if (k < prefix_chars - 1) out[k++] = lower(*p);
            ++p;
        }
        out[k] = 0;
        if (k) ++c.count;
    }
}
inline bool listed(const Config& c, const char* name) {
    if (!name) return false;
    for (int i = 0; i < c.count; ++i) {
        const char* p = c.prefix[i];
        if (p[0] == '*' && !p[1]) return true;
        int k = 0;
        while (p[k] && name[k] && lower(name[k]) == p[k]) ++k;
        if (!p[k]) return true;
    }
    return false;
}
// Rest height of the shoulder joint in the model (JA 1.514 m, PMBAM about 1.46, PFBAM 1.345). Below 1.42 the arm is a
// female one.
inline double shoulder_height(const kja_pose::Map& m) {
    for (const auto& l : m.limbs) {
        if (l.leg || l.a < 0 || l.a >= m.count) continue;
        auto t = m.entries[l.a].rest;
        int guard = 0;
        for (int i = m.entries[l.a].parent; i >= 0 && i < m.count && guard < 64; i = m.entries[i].parent, ++guard)
            t = kja_pose::mul(m.entries[i].rest, t);
        return double(t.p.z);
    }
    return 0;
}
inline bool low_shoulder(const kja_pose::Map& m) {
    const double z = shoulder_height(m);
    return z > 1.0 && z < 1.42;
}
inline bool player(const kja_pose::Map& m, bool third_person) {
    return config.mode >= 1 && (third_person || config.first_person) &&
           (listed(config, m.name) || (config.shape >= 1 && low_shoulder(m)));
}
inline bool npc(const kja_pose::Map& m) {
    return (config.mode >= 2 && listed(config, m.name)) || (config.mode >= 1 && config.shape >= 2 && low_shoulder(m));
}
inline void configure(const wchar_t* ini) {
    Config c{};
    c.mode = std::clamp(int(GetPrivateProfileIntW(L"kja", L"arms02_rebase", 0, ini)), 0, 2);
    c.first_person = GetPrivateProfileIntW(L"kja", L"arms02_first_person", 0, ini) != 0;
    c.shape = std::clamp(int(GetPrivateProfileIntW(L"kja", L"arms355_shape", 2, ini)), 0,
                         2); // 0 = names only, 1 = the player, 2 = followers and NPCs too
    wchar_t w[160]{};
    GetPrivateProfileStringW(L"kja", L"arms02_maps", L"pfb", w, 160, ini);
    char a[160]{};
    for (int i = 0; i < 159 && w[i]; ++i) a[i] = w[i] < 128 ? char(w[i]) : '?';
    parse(c, a);
    config = c;
}
inline void describe(char* out, size_t n) {
    int used = std::snprintf(out, n, "arms02_rebase=%d shape=%d first_person=%d maps=", config.mode, config.shape,
                             int(config.first_person));
    for (int i = 0; i < config.count && used > 0 && size_t(used) < n; ++i)
        used += std::snprintf(out + used, n - used, i ? ",%s" : "%s", config.prefix[i]);
}
}

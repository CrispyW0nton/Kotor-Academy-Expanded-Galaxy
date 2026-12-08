#pragma once
// Pure policy; the existing ownership handshake remains authoritative.
#include "kja_droid_DROID01_v001.h"
#include "kja_brain_ENEMYAI05_v002.h"
namespace kja_e07 {
struct Settings {
    bool enabled = false, rotation = true;
    uint32_t dwell_ms = 2500, long_stun_ms = 3000, uncovered = 199;
    float distance_margin_m = 3.f;
};
// guard is a melee-only extension bit. On an ENEMY02 ranged grant only, guard=1 opts into this machine controller. No
// wire field/size changes.
inline bool machine(const kja_npc_grant& g) {
    const auto x = kja_eai05::ext_unpack(g.profile_id);
    return (g.reserved[0] & 0xffff0000u) == 0xe2020000u && x.ranged != kja_eai05::RB_NONE && x.guard &&
           !(g.flags & kja_eai05::AllyBit);
}
inline bool hk_body(const char* label) {
    if (!label) return false;
    char lower[128]{};
    size_t i = 0;
    for (; label[i] && i + 1 < sizeof(lower); ++i) lower[i] = char(std::tolower(static_cast<unsigned char>(label[i])));
    return !std::strcmp(lower, "droid_npc_hk50") || !std::strcmp(lower, "droid_npc_hk51");
}
inline bool light_hit(int damage, int max_hp) {
    return damage > 0 && damage <= std::max(1, max_hp / 20);
}
inline bool native_beast(const char* model) {
    static const char* const names[] = {"c_bomabeast", "c_cannok",    "c_kinrath", "c_laigrek", "c_maalrass",
                                        "c_malbeast",  "c_malbeastl", "c_tukata",  "c_zakkeg"};
    for (const char* n : names)
        if (model && !std::strcmp(n, model)) return true;
    return false;
}
inline unsigned danger(unsigned weapon, bool boss = false) {
    if (boss) return 4;
    return weapon == KJA_W_SABER || weapon == KJA_W_SHORT || weapon == KJA_W_STAFF ? 3
           : weapon == KJA_W_HEAVY || weapon == KJA_W_REPEATER                     ? 2
           : weapon >= KJA_W_PISTOL                                                ? 1
                                                                                   : 0;
}
struct Rank {
    uint32_t id = KJA_ITEM_NONE;
    float distance = 1e9f;
    bool ally = false, engaged = false;
    unsigned danger = 0;
};
inline float score(const Rank& r) {
    return (r.engaged ? 20.f : 0.f) + float(std::min(r.danger, 4u)) * 4.f - r.distance;
}
inline bool before(const Rank& a, const Rank& b) {
    if (a.ally != b.ally) return a.ally;
    const float sa = score(a), sb = score(b);
    if (sa != sb) return sa > sb;
    if (a.distance != b.distance) return a.distance < b.distance;
    return a.id < b.id;
}
struct Member {
    Rank rank;
    bool casting = false, held = false, alive = true;
    uint64_t held_since = 0;
};
inline int victim(const kja_npc_core::Owner& owner, const Member* m, int cap, const Rank& candidate, uint64_t now,
                  const Settings& cfg) {
    if (!cfg.enabled || !cfg.rotation || !std::isfinite(candidate.distance) || candidate.id == KJA_ITEM_NONE) return -1;
    cap = std::max(0, std::min(cap, int(KJA_NPC_SLOTS)));
    for (int i = 0; i < int(KJA_NPC_SLOTS); ++i)
        if (owner.slot[i].state == KJA_NPC_GRANTING || owner.slot[i].state == KJA_NPC_RELEASING) return -1;
    int worst = -1;
    for (int i = 0; i < cap; ++i) {
        const auto& s = owner.slot[i];
        const auto& a = m[i];
        if (s.state != KJA_NPC_OWNED || a.rank.ally || a.casting || !std::isfinite(a.rank.distance)) continue;
        const bool long_stun = a.held && a.held_since && now >= a.held_since && now - a.held_since >= cfg.long_stun_ms;
        if (a.held && !long_stun) continue;
        if (a.alive && !candidate.ally && (now < s.since_ms || now - s.since_ms < cfg.dwell_ms)) continue;
        const bool better = candidate.ally || !a.alive || long_stun ||
                            (score(candidate) >= score(a.rank) + cfg.distance_margin_m &&
                             (candidate.engaged != a.rank.engaged || candidate.danger > a.rank.danger ||
                              candidate.distance + cfg.distance_margin_m < a.rank.distance));
        if (!better) continue;
        if (worst < 0 || (!a.alive && m[worst].alive) ||
            (a.alive == m[worst].alive && ((long_stun && !m[worst].held) || score(a.rank) < score(m[worst].rank) ||
                                           (score(a.rank) == score(m[worst].rank) && a.rank.id < m[worst].rank.id))))
            worst = i;
    }
    return worst;
}
struct Rotation {
    uint32_t area = KJA_ITEM_NONE, host = 0;
    uint32_t id[KJA_NPC_SLOTS]{}, epoch[KJA_NPC_SLOTS]{};
    uint64_t held_since[KJA_NPC_SLOTS]{};
    void reset(uint32_t a, uint32_t h) {
        *this = Rotation{};
        area = a;
        host = h;
    }
    void observe(int i, uint32_t who, uint32_t ep, bool held, uint64_t now) {
        if (id[i] != who || epoch[i] != ep) {
            id[i] = who;
            epoch[i] = ep;
            held_since[i] = 0;
        }
        if (!held)
            held_since[i] = 0;
        else if (!held_since[i])
            held_since[i] = now ? now : 1;
    }
};
} // namespace kja_e07

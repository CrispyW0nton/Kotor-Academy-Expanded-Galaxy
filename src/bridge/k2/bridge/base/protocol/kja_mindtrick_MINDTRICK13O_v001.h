#pragma once
// Pure policy for "Mind Trick turns an enemy to the player's side for a short time". No Windows, no game headers: the
// K2 bridge (mindtrick_native_MINDTRICK13O_v001.h) and the offline 1-v-3 replay compile this file unchanged.
//
// K2 owns the turn. The impact script kja_mt_cast (spells.2da rows 181 Mind Trick / 200 Force Confusion) rolls K2's
// Will save and applies EffectFactionModifier(STANDARD_FACTION_FRIENDLY_1) as a TEMPORARY effect carrying the spell id
// (10/15/20 s by tier, K2's Sp_CalcDuration). K2 removes it on expiry; the script's watcher removes it on caster death
// / caster leaving the area. The bridge only OBSERVES that effect and treats the creature as a temporary party ally
// while K2 says it is turned: alive, in the player's area, not a real party member, carrying spell effect 181 or 200,
// and hostile to the player in neither direction. The moment any of these stops being true it is an enemy again (no
// state of its own to restore).
#include <cstdint>
namespace kja_mindtrick {
constexpr unsigned MaxTurned = 8; // kja_mt_cast caps at 2 per area; 8 leaves room for K2-native casters
constexpr uint32_t SpellMindTrick = 181u, SpellConfusion = 200u;
struct Obs {
    uint32_t id = 0, spell = 0; // spell = 181/200 when the effect is present, else 0
    bool exists = false, alive = false, in_area = false, party = false, effect = false, hostile = false;
};
inline bool turned(const Obs& o) {
    return o.exists && o.alive && o.in_area && !o.party && o.effect && !o.hostile;
}
enum Reason : int {
    None = 0,
    EffectGone = 1,
    HostileAgain = 2,
    Dead = 3,
    Destroyed = 4,
    Party = 5,
    Area = 6,
    Load = 7,
    Off = 8,
    Overflow = 9
};
inline const char* reason_name(int r) {
    switch (r) {
        case EffectGone: return "effect_gone";
        case HostileAgain: return "hostile_again";
        case Dead: return "dead";
        case Destroyed: return "destroyed";
        case Party: return "party";
        case Area: return "area";
        case Load: return "load";
        case Off: return "off";
        case Overflow: return "overflow";
        default: return "none";
    }
}
// Why a creature that WAS turned is not turned any more (first failing condition, most final first).
inline Reason why_left(const Obs& o) {
    if (!o.exists) return Destroyed;
    if (!o.alive) return Dead;
    if (!o.in_area) return Area;
    if (o.party) return Party;
    if (!o.effect) return EffectGone;
    if (o.hostile) return HostileAgain;
    return None;
}
struct Entry {
    uint32_t id = 0, spell = 0;
    uint64_t since = 0;
};
struct Set {
    Entry e[MaxTurned];
    unsigned n = 0;
    int find(uint32_t id) const {
        for (unsigned i = 0; i < n; ++i)
            if (e[i].id == id) return int(i);
        return -1;
    }
    bool has(uint32_t id) const { return id && find(id) >= 0; }
    bool add(uint32_t id, uint32_t spell, uint64_t now) {
        if (!id || has(id)) return true;
        if (n >= MaxTurned) return false;
        e[n++] = Entry{id, spell, now};
        return true;
    }
    void remove_at(unsigned i) {
        if (i >= n) return;
        for (unsigned j = i + 1; j < n; ++j) e[j - 1] = e[j];
        e[--n] = Entry{};
    }
    void clear() { *this = Set{}; }
};
// A side flip (turned -> ally, expired -> enemy) releases the ENEMY01 slot with KJA_NPC_R_HOSTILITY, which arms the 5 s
// regrant backoff meant for flapping grants. For exactly these flips, and only once per flip inside a short window, the
// bridge disarms that backoff so the creature is re-granted on its new side at once (Common card: make the check
// recognise exactly this case).
enum Side : int { ToAlly = 1, ToEnemy = 2 };
struct Flip {
    uint32_t id = 0;
    uint64_t until = 0;
    int side = 0;
    bool skipped = false;
};
struct Flips {
    static constexpr unsigned N = MaxTurned * 2;
    Flip f[N];
    void arm(uint32_t id, int side, uint64_t until) {
        int slot = -1;
        for (unsigned i = 0; i < N && slot < 0; ++i)
            if (f[i].id == id) slot = int(i);
        for (unsigned i = 0; i < N && slot < 0; ++i)
            if (!f[i].id) slot = int(i);
        if (slot < 0) {
            slot = 0;
            for (unsigned i = 1; i < N; ++i)
                if (f[i].until < f[slot].until) slot = int(i);
        }
        f[slot] = Flip{id, until, side, false};
    }
    // Calls skip(id) for every live, not yet skipped flip; skip returns true when it disarmed an armed backoff.
    template <class Skip, class Log> void service(uint64_t now, Skip skip, Log log) {
        for (unsigned i = 0; i < N; ++i) {
            Flip& x = f[i];
            if (!x.id) continue;
            if (now >= x.until) {
                x = Flip{};
                continue;
            }
            if (!x.skipped && skip(x.id)) {
                x.skipped = true;
                log(x);
            }
        }
    }
    void clear() { *this = Flips{}; }
};
// K2's script is the authority): Mind Trick 10 s, Force Confusion 15 s, Force Confusion with Dominate Mind known 20 s;
// x1.5 with K2's Force Mastery form.
inline float tier_seconds(uint32_t spell, bool dominate_known, bool force_mastery) {
    const float base = spell == SpellMindTrick ? 10.f : dominate_known ? 20.f : 15.f;
    return force_mastery ? base * 1.5f : base;
}
}

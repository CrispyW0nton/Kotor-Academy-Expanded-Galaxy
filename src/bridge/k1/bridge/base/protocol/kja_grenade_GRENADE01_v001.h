// Shared K2 <-> JA grenade contract. ONE copy of the type table, ballistics constants and the aim/arc channel, used by
// the player G throw (bridge GRENADE01 + JA IT01) and by NPC throws (NPCMODES01 / FOUNDRYAI01 via kja_grenade_ja). The
// IT01 request/response ABI (kja_shared.reserved0) is UNCHANGED: the aim channel is its own mapping,
// Local\KotorJABridge.grenade.GRENADE01.v1, created by the K2 bridge and only OPENED by JA (never created there).
// Effect authority is unchanged too: JA = projectile flight, contact and fuse; K2 = k_sup_grenade through IT01's native
// Event 8 (damage type, 4 m area, saves, stun/paralyze/entangle/poison/horror/push, VFX, sound, stack charge).
// Positions are K2 metres (JA units / units_per_metre), exactly like IT01.
#pragma once
#include "kja_protocol.h"
#include <stdint.h>
#include <string.h>
#include <windows.h>
namespace kja_grenade {
constexpr uint32_t Magic = 0x31304e47u; // "GN01"
#define KJA_GRENADE01_MAPPING L"Local\\EGTEST01_v002.KotorJABridge.grenade.GRENADE01.v2"
constexpr unsigned ArcPoints = 32;
enum Type : uint8_t { None = 0, Frag, Plasma, Ion, Sonic, Poison, Adhesive, Cryoban, Stun, Thermal, TypeCount };
// One row per hand-thrown k_sup_grenade spell (spells.2da 87..95, 186, 187). Launched rows (246..256) and rockets/darts
// are not hand grenades and are never offered. Impact=1: detonates on first contact (K2: "explodes where it lands");
// impact=0 (thermal detonator): JKA bounce + fuse (cookable). Sticky: no bounce even off characters (adhesive).
struct Spec {
    uint16_t spell;
    Type type;
    const char* name;
    float speed_scale;
    uint8_t impact, sticky;
    uint16_t fuse_ms;
};
inline const Spec* spec(unsigned spell) {
    static const Spec rows[] = {
        {87, Frag, "Frag", 1.f, 1, 0, 2600},
        {94, Plasma, "Plasma", 1.f, 1, 0, 2600},
        {95, Ion, "Ion", 1.f, 1, 0, 2600},
        {91, Sonic, "Sonic", 1.f, 1, 0, 2600},
        {186, Sonic, "Sonic II", 1.f, 1, 0, 2600},
        {187, Sonic, "Sonic III", 1.f, 1, 0, 2600},
        {90, Poison, "Poison", 1.f, 1, 0, 2600},
        {92, Adhesive, "Adhesive", .95f, 1, 1, 2600},
        {93, Cryoban, "Cryoban", 1.f, 1, 0, 2600},
        {88, Stun, "Stun", 1.f, 1, 0, 2600},
        {89, Thermal, "Thermal Det", .9f, 0, 0, 2200},
    };
    for (const auto& r : rows)
        if (r.spell == spell) return &r;
    return nullptr;
}
inline bool hand_grenade(unsigned spell) {
    return spec(spell) != nullptr;
}
// Cycle order shown to the player (spell order inside one type follows the table).
inline unsigned order(unsigned spell) {
    const Spec* s = spec(spell);
    if (!s) return 1000;
    unsigned i = 0;
    for (unsigned v : {87u, 94u, 95u, 91u, 186u, 187u, 90u, 92u, 93u, 88u, 89u}) {
        if (v == spell) return i;
        ++i;
    }
    return 999;
}
// Ballistics (JA units). +120 u/s lob like WP_FireThermalDetonator.
constexpr float MinSpeed = 420.f, MaxSpeed = 900.f, LobZ = 120.f;
inline float clamp01(float v) {
    return v < 0.f ? 0.f : v > 1.f ? 1.f : v;
}
inline float speed(float power, const Spec* s) {
    return (MinSpeed + (MaxSpeed - MinSpeed) * clamp01(power)) * (s ? s->speed_scale : 1.f);
}
// Remaining fuse after cooking; contact grenades also detonate in the air when the fuse ends (airburst).
inline int fuse_after_cook(const Spec* s, uint32_t cook_ms) {
    const int base = s ? s->fuse_ms : 2600;
    const int f = base - int(cook_ms > 4000u ? 4000u : cook_ms);
    return f < 250 ? 250 : f;
}

// K2 -> JA. Aiming=1 while G is held; token = IT01 token of the throw these parameters belong to (0 = none).
struct Aim {
    uint32_t seq, magic, aiming, token;
    float power;
    uint32_t cook_ms, spell, actor;
    uint64_t qpc;
    uint32_t revision, reserved[3];
};
// JA -> K2: the predicted flight for the current aim (same launch + traces as the real throw).
struct Arc {
    uint32_t seq, magic, valid, count, revision, spell;
    uint64_t qpc;
    kja_vec3 points[ArcPoints];
    kja_vec3 landing, normal;
    float flight_s;
    uint32_t reserved[3];
};
// ORDNANCE243 writes paid hand throws separately from the live preview.
struct Release {
    uint32_t seq, magic, token, actor, spell, word;
    uint64_t qpc;
    float yaw, pitch, power;
    uint32_t item;
};
struct Block {
    Aim aim;
    Arc arc;
    Release release;
};
static_assert(sizeof(Aim) == 56 && sizeof(Arc) == 456 && sizeof(Release) == 48 && sizeof(Block) == 560,
              "GRENADE01 ABI (x86 bridge == x64 JA)");
// Seqlock over a POD message whose first word is its sequence.
template <class T> inline void publish(T& dst, const T& src) {
    auto seq = reinterpret_cast<volatile LONG*>(&dst.seq);
    uint32_t n = uint32_t(*seq);
    if (n & 1) ++n;
    InterlockedExchange(seq, LONG(n + 1));
    memcpy(reinterpret_cast<char*>(&dst) + 4, reinterpret_cast<const char*>(&src) + 4, sizeof(T) - 4);
    InterlockedExchange(seq, LONG(n + 2));
}
template <class T> inline bool read(const T& src, T& out) {
    auto seq = reinterpret_cast<const volatile LONG*>(&src.seq);
    for (int i = 0; i < 8; ++i) {
        const uint32_t n = uint32_t(*seq);
        MemoryBarrier();
        if (n & 1) continue;
        T copy;
        memcpy(&copy, &src, sizeof(T));
        MemoryBarrier();
        if (n == uint32_t(*seq) && copy.magic == Magic) {
            out = copy;
            return true;
        }
    }
    return false;
}
inline bool fresh(uint64_t qpc, uint64_t now, uint64_t freq, unsigned ms = 250) {
    return qpc && freq && now >= qpc && (now - qpc) * 1000ull <= uint64_t(ms) * freq;
}
}

#pragma once
// DROIDLIVE53. Additive NPC mailbox fields. No layout or version change.
// Host flags: feature controls 11..14; per-slot tell bits 16..22; roll rate 24..31.
// Live grant copy only: family uses the high nibble of diagnostic k2_defense.
// Live status only: force_requests carries the signature, cosmetic count and act bits.
#include <cstdint>

namespace kja_droidlive {
constexpr uint32_t On = 1u << 11, Move = 1u << 12, React = 1u << 13, Fire = 1u << 14;
constexpr uint32_t Tell(unsigned slot) { return 1u << (16 + slot); }
constexpr uint32_t StatusTag = 0xd5000000u;
constexpr unsigned Visible = 0x40u, DedicatedTank = 0x80u;
inline uint32_t tankControls=0;
enum Family : unsigned { None, Mining, MiningTwo, Protocol, Assassin, Utility, Sentry, Hover, Hk, Tank };
enum Act : unsigned { Burst, Strafe, Advance, Retreat, Flinch, Stagger, Ability, ActCount };
constexpr const char* acts[] = {"burst", "strafe", "advance", "retreat", "flinch", "stagger", "ability"};
struct Profile {
    const char* name;
    float range, band, turn;
    unsigned burst, gap, refire, aim, strafe, tactics;
};
constexpr Profile profiles[] = {
    {"none",       0.f, 0.f,   0.f, 0,   0,    0,   0,   0,   0},
    {"mining",     6.f, 2.f, 155.f, 3, 150,  950, 180, 650, 400},
    {"mining_mk2", 8.f, 2.f, 145.f, 4, 150, 1050, 210, 750, 400},
    {"protocol",   5.f, 2.f, 160.f, 2, 220, 1150, 180, 650, 400},
    {"assassin",   9.f, 3.f, 190.f, 4, 160,  850, 160, 750, 350},
    {"utility",    5.f, 2.f, 165.f, 2, 220, 1100, 160, 650, 400},
    {"sentry",     8.f, 2.f, 170.f, 3, 150, 1000, 210, 800, 350},
    {"hover",      8.f, 3.f, 215.f, 3, 140,  900, 140, 520, 300},
    {"hk",        11.f, 3.f, 195.f, 3, 190,  950, 170, 800, 350},
    {"tank",      13.f, 4.f, 120.f, 3, 230, 1350, 300, 950, 500},
};
constexpr unsigned family(uint32_t defense) {
    const unsigned n = defense >> 28;
    return n <= Tank ? n : None;
}
constexpr uint32_t stamp(uint32_t defense, unsigned n) { return (defense & 0x0fffffffu) | (n << 28); }
constexpr uint32_t status(unsigned cosmetic, unsigned pulses, unsigned targetSeat) {
    return StatusTag | ((targetSeat & 255u) << 16) | ((cosmetic & 255u) << 8) | (pulses & 0xffu);
}
constexpr bool tagged(uint32_t status) { return (status & 0xff000000u) == StatusTag; }
constexpr unsigned target_seat(uint32_t status) { return (status >> 16) & 255u; }
constexpr float miss_yaw(unsigned serial) { return serial&1u ? .13f : -.13f; }
constexpr unsigned cosmetic(uint32_t status) { return (status >> 8) & 255u; }
constexpr unsigned roll_interval(unsigned oldCooldown, unsigned oldBurst, unsigned weaponGap, unsigned pct) {
    if (!pct) return 0u;
    if (!oldBurst) return (weaponGap*100u+pct-1u)/pct;
    return ((oldCooldown + (oldBurst - 1) * weaponGap) * 100u +
        oldBurst * pct - 1u) / (oldBurst * pct);
}
static_assert(roll_interval(2500,1,400,100)==2500, "Single-shot arithmetic");
static_assert(roll_interval(1100,2,400,100)==750, "Mark I example after the peer overlay");
static_assert(roll_interval(2500,1,400,200)==1250, "Roll-rate adjustment");
static_assert(roll_interval(1000,3,350,100)==567, "Burst cycle average");
static_assert(roll_interval(1500,0,350,100)==350, "Unbounded baseline uses the weapon gap");
static_assert(family(stamp(20,Hk))==Hk && (stamp(20,Hk)&0x0fffffffu)==20, "Grant encoding");
static_assert(tagged(status(255,DedicatedTank,8)) && target_seat(status(255,DedicatedTank,8))==8,
              "Live status encoding");
}

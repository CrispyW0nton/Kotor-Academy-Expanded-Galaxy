#pragma once
//  MELEE01 additive semantic extension, GPL-2.0-only. No wire layout changes.
#include "kja_enemy03_ENEMY03_v001.h"
#include "kja_verdict_CB02_v001.h"
namespace kja_melee {
enum Move : unsigned { Punch = 1, Kick = 2, Grab = 3, Throw = 4 };
constexpr uint32_t PlayerPresent = 0x00040000u, PlayerMask = 0x00030000u;
constexpr uint32_t NpcPresent = 0x40000000u, NpcMask = 0x30000000u;
constexpr uint32_t Contact = 0xc4010000u;
// Only actual feat ownership controls the player's move permissions.
inline unsigned tier(bool kicks, bool grapples) {
    return kicks ? (grapples ? 3u : 2u) : 1u;
}
// Effective TSLRCM dialogue: <2 initial lesson, ==2 second, ==3 final; >3 completion.
inline unsigned handmaiden_tier(int lesson) {
    return lesson < 0 || lesson > 255 ? 1u : lesson < 2 ? 1u : lesson == 2 ? 2u : 3u;
}
inline unsigned sister_tier(int stage) {
    return stage <= 1 ? 1u : stage == 2 ? 2u : 3u;
}
inline bool permits(unsigned t, unsigned m) {
    return t >= 1 && t <= 3 && m >= Punch && m <= Throw && (m == Punch || t >= (m == Kick ? 2u : 3u));
}
inline unsigned player(uint32_t f) {
    return (f & PlayerPresent) && ((f & PlayerMask) >> 16) >= 1 ? ((f & PlayerMask) >> 16) : 0;
}
inline uint32_t player_flags(uint32_t f, unsigned t) {
    return (f & ~(PlayerPresent | PlayerMask)) | (t >= 1 && t <= 3 ? PlayerPresent | (t << 16) : 0u);
}
inline unsigned npc(uint32_t f) {
    return (f & NpcPresent) ? ((f & NpcMask) >> 28) : 0;
}
inline uint32_t npc_flags(uint32_t f, unsigned t) {
    return (f & ~(NpcPresent | NpcMask)) | (t >= 1 && t <= 3 ? NpcPresent | (t << 28) : 0u);
}
inline bool tagged(const kja_cb_event& e) {
    return (e.reserved & 0xfffffff0u) == Contact;
}
inline unsigned move(const kja_cb_event& e) {
    return tagged(e) ? e.reserved & 15u : 0;
}
inline kja_cb_event canonical(kja_cb_event e, uint32_t player_id) {
    if (tagged(e)) {
        e.reserved = e.attacker == player_id ? 0u : kja_enemy03::ContactTag;
        e.hand = 0;
    }
    return e;
}
inline bool shape(const kja_cb_event& e, unsigned t) {
    return tagged(e) && permits(t, move(e)) && e.kind == KJA_CB_MELEE && e.weapon_class == KJA_W_NONE &&
           e.item_id == KJA_ITEM_NONE && e.hand == 0 && e.result == KJA_CB_CONTACT;
}
inline bool effect(unsigned m, bool dispatched, bool fault, int result, bool rolled) {
    return m >= Grab && m <= Throw && dispatched && !fault && result > 0 && rolled;
}
}

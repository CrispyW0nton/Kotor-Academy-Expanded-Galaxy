//  Kotor Academy hand grenades, Jedi Academy side. GPL-2.0-only (OpenJK).
//  Reads the bridge's grenade settings (three spare words of the aim message) and answers: how fast, does it bounce, how long is the fuse.
//  Without settings from the bridge every answer is the plain grenade's. Bouncing and rolling are Jedi Academy's own thermal physics.
#pragma once
#include "protocol/kja_grenade13n_GRENADE13N_v001.h"
namespace kja_g13n_ja {
struct Knobs {
    bool valid = false, bounce = false;
    uint32_t fuse_ms = kja_grenade13n::FuseMs, npc_hold_ms = 0;
    bool same(const Knobs& o) const { return valid == o.valid && bounce == o.bounce && fuse_ms == o.fuse_ms && npc_hold_ms == o.npc_hold_ms; }
};
inline Knobs& knobs() { static Knobs current; return current; }
inline Knobs decode(const kja_grenade::Aim& aim) {
    Knobs k;
    const uint32_t word = aim.reserved[0];
    if (!kja_grenade13n::valid(word)) return k;
    const auto within = [](uint32_t v, uint32_t lo, uint32_t hi) { return v < lo ? lo : v > hi ? hi : v; };
    k.valid = true;
    k.bounce = (word & kja_grenade13n::F_BOUNCE) != 0;
    k.fuse_ms = within(aim.reserved[1], 1000u, 10000u);
    if (word & kja_grenade13n::F_NPC_HOLD) k.npc_hold_ms = within(aim.reserved[2], 0u, 2000u);
    return k;
}
// The bridge's grenade block, read-only, looked at once per game frame; tried again once a second while it is missing.
inline kja_grenade::Block* block() {
    static kja_grenade::Block* view = nullptr;
    static int next_try = 0;
    if (view || level.time < next_try) return view;
    next_try = level.time + 1000;
    if (HANDLE file = OpenFileMappingW(FILE_MAP_READ, FALSE, KJA_GRENADE01_MAPPING)) {
        view = static_cast<kja_grenade::Block*>(MapViewOfFile(file, FILE_MAP_READ, 0, 0, sizeof(kja_grenade::Block)));
        if (!view) CloseHandle(file);
    }
    return view;
}
inline void refresh() {
    static int looked = -1;
    if (looked == level.time) return;
    looked = level.time;
    kja_grenade::Aim aim{};
    const auto* b = block();
    if (!b || !kja_grenade::read(b->aim, aim)) return;
    const Knobs now = decode(aim);
    if (!now.same(knobs()))
        gi.Printf("GRENADE13N ja settings valid=%d bounce=%d fuse_ms=%u npc_hold_ms=%u\n", int(now.valid), int(now.bounce), now.fuse_ms, now.npc_hold_ms);
    knobs() = now;
}
// The power of this aim is a held charge.
inline bool charged(const kja_grenade::Aim& aim) {
    return kja_grenade13n::valid(aim.reserved[0]) && (aim.reserved[0] & kja_grenade13n::F_CHARGE_SPEED);
}
inline float speed(float power, const kja_grenade::Spec* type, bool charge) {
    if (!charge) return kja_grenade::speed(power, type);
    return kja_grenade13n::speed(power, type ? type->speed_scale : 1.f);
}
// Everything but the adhesive grenade bounces when the setting is on.
inline bool bounces(const kja_grenade::Spec* type) { return type && !type->sticky && knobs().valid && knobs().bounce; }
inline int fuse(const kja_grenade::Spec* type, uint32_t cook_ms) {
    if (!bounces(type)) return kja_grenade::fuse_after_cook(type, cook_ms);
    return kja_grenade13n::fuse_after_cook(knobs().fuse_ms, cook_ms);
}
}

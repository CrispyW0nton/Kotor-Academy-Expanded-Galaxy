#pragma once
#include "mdcomp13s1_policy_v001.h"
#include "enemy_native_ENEMY01_v002.h"
#include "companion_native_COMP01a_v001.h"
namespace kja_mdcomp13s1 {
namespace P = kja_mdcomp13s1_policy;
inline bool orders = false, difficulty = false, armed = false, quarantined = false;
inline int difficulty_raw = -1;
inline uint32_t leader = P::Invalid, area = P::Invalid, target = P::Invalid, target_generation = 0;
inline uintptr_t leader_identity = 0, target_identity = 0;
struct Entry {
    uint32_t id = P::Invalid;
    uintptr_t identity = 0;
    uint32_t generation = 0;
    P::Mode mode = P::Auto;
    bool native_sent = false;
};
inline Entry entry[2]; // two current non-controlled party members, never tamed NPCs
inline void clear() {
    for (auto& e : entry) e = Entry{};
    target = P::Invalid;
    target_generation = 0;
    target_identity = 0;
    armed = false;
}
inline P::Mode mode(uint32_t id) {
    if (!orders || !armed || quarantined) return P::Auto;
    for (const auto& e : entry)
        if (e.id == id && e.identity && kja_enemy_native::creature(id) == e.identity) return e.mode;
    return P::Auto;
}
// Existing COMP01 movement detour only. Never touches an attack, damage or round timer.
inline bool hold(uintptr_t c) {
    if (!armed || !orders || quarantined || !c) return false;
    const auto scene = kja_script::read();
    if (scene.fault || scene.loading || scene.no_world || scene.party || scene.movie || scene.cutscene || scene.stunt ||
        scene.server_dialogue || scene.client_dialogue || scene.approach)
        return false;
    for (const auto& e : entry)
        if (e.identity == c && e.mode == P::Hold) {
            kja_enemy_native::Facts f{};
            return kja_companion_native::member(e.id) && kja_enemy_native::creature(e.id) == c &&
                   kja_enemy_native::facts(e.id, f, false) && f.valid && f.hp > 0 && f.area == area && f.commandable &&
                   !f.scripted_queue && f.dialog_owner == P::Invalid;
        }
    return false;
}
inline void publish(kja_npc_k2& out) {
    auto* w = out.player.reserved;
    w[0] = P::Tag;
    w[1] = target;
    w[2] = target_generation;
    w[3] = P::flags(orders && armed && !quarantined, difficulty, difficulty_raw);
    for (unsigned i = 0; i < KJA_NPC_SLOTS; ++i) {
        const auto& g = out.grants[i];
        if (g.state == KJA_NPC_OWNED && kja_companion::ally(g) && g.hp > 0)
            for (const auto& e : entry)
                if (e.id == g.object_id && e.generation == g.generation) w[3] |= uint32_t(mode(g.object_id)) << (2 * i);
    }
    // Reader unavailable while the feature is on: neutral Normal, never a second configured slider.
    if (difficulty) out.player.spskill = uint8_t(difficulty_raw >= 0 ? difficulty_raw : 1);
}
}

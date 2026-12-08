#pragma once
#include <cstdint>
#include <cmath>
#include "../../protocol/kja_grip_GRIP01_v001.h"
namespace kja_crush {
inline bool authorization(const kja_grip::Grant& a, const kja_npc_grant& g, unsigned i, uint32_t player, bool live,
                          bool peer, bool echo, bool stopped, bool fresh, bool ally) {
    return live && peer && echo && !stopped && fresh && g.state == KJA_NPC_OWNED && g.hp > 0 && !ally &&
           kja_grip::key(a, g, i) && a.authorized && a.release_reason == kja_grip::None &&
           a.values.mode == kja_grip::LiftMoveCrush && a.effect_id && a.caster == player &&
           (g.effects & KJA_NPC_E_HELPLESS);
}
struct Key {
    uint32_t actor = 0, epoch = 0, generation = 0, gob = 0, model = 0, root = 0;
    uint64_t effect = 0, build = 0;
    uint32_t host = 0, area = 0;
    bool valid() const {
        return actor && actor != 0x7f000000u && epoch && generation && gob && model && root && effect && build && host;
    }
    bool same_effect(const Key& b) const {
        return actor == b.actor && epoch == b.epoch && effect == b.effect && host == b.host && area == b.area;
    }
    bool operator==(const Key& b) const {
        return same_effect(b) && generation == b.generation && gob == b.gob && model == b.model && root == b.root &&
               build == b.build;
    }
};
struct Session {
    Key key{}, consumed{};
    bool active = false;
    uint32_t run = 0, clip = 0, receipt_frame = ~0u, flags = 0x4b;
    float cursor = 0, weight = 0, speed = 0;
    uint64_t until = 0, started = 0;
    void end() {
        active = false;
        run = clip = 0;
        receipt_frame = ~0u;
    }
    bool begin(const Key& k, bool authorized, uint64_t now) {
        if (!authorized || !k.valid() || consumed.same_effect(k)) return false;
        end();
        key = consumed = k;
        started = now;
        return true;
    }
    bool live(const Key& k, bool authorized, uint64_t now) const {
        return active && authorized && key == k && now >= started && now < until;
    }
    bool observed(const Key& k, uint32_t frame, uint32_t token, uint32_t anim, float t, float w, float v) {
        receipt_frame = ~0u;
        if (!active || !(key == k) || run != token || clip != anim || !std::isfinite(t) || !std::isfinite(w) ||
            !std::isfinite(v) || t < 0 || w < 0 || w > 1 || v <= 0 || v > 4)
            return false;
        receipt_frame = frame;
        cursor = t;
        weight = w;
        speed = v;
        return true;
    }
    bool matches(const Key& k, bool authorized, uint64_t now, uint32_t frame, uint32_t token, uint32_t anim, float t,
                 float w, float v, float minimum_weight = .999f) const {
        return live(k, authorized, now) && receipt_frame == frame && token == run && anim == clip && t == cursor &&
               w == weight && v == speed && w >= minimum_weight;
    }
};
} // namespace kja_crush

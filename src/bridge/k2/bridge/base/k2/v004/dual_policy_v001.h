#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kja_npcdual {
inline constexpr char channelName[] = "Local\\EGTEST01_v002.KotorJABridge.NpcDualAim163.v1";
inline constexpr uint32_t channelMagic = 0x3141444e;

inline bool pistols(const kja_npc_grant& g) {
    return g.right.weapon_class == KJA_W_PISTOL && g.left.weapon_class == KJA_W_PISTOL && g.right.object_id &&
           g.left.object_id && g.right.object_id != KJA_ITEM_NONE && g.left.object_id != KJA_ITEM_NONE &&
           g.right.object_id != g.left.object_id;
}

struct Motion {
    uint64_t started = 0, updated = 0, shot = 0;
    unsigned shotHand = 0;
    uint32_t sequence = 0, session = 0;
    float weight[2]{};

    void advance(uint64_t now, unsigned occupied) {
        if (!started) started = now;
        const float step = updated && now >= updated ? std::min(float(now - updated) / 150.f, 1.f) : 0.f;
        for (unsigned hand = 0; hand < 2; ++hand)
            weight[hand] = (occupied & (1u << hand)) ? 0.f : std::min(weight[hand] + step, 1.f);
        updated = now;
    }

    void fired(uint64_t now, unsigned hand, uint32_t serial, uint32_t producer) {
        if (producer == session && (serial == sequence || uint32_t(serial - sequence) >= 0x80000000u)) return;
        session = producer;
        sequence = serial;
        shot = now;
        shotHand = hand;
    }

    bool recoiling(uint64_t now, unsigned hand) const {
        return shot && shotHand == hand && now >= shot && now - shot < 220;
    }
};
}

// Separate JA-written drawn-state mapping; no main-mapping reserved words.
#pragma once
#include <stdint.h>
#include <stddef.h>
#define KJA_INPUT_NAME "Local\\EGTEST01_v002.KotorJABridge.input.v1"
#define KJA_INPUT_MAGIC 0x31494a4bu
#define KJA_INPUT_VERSION 1u
#define KJA_INPUT_DRAWN_CAP 1u
#pragma pack(push, 8)
struct kja_input_state {
    volatile uint32_t seq;
    uint32_t magic, version, bytes;
    uint64_t qpc;
    uint32_t capabilities, drawn, weapon_class, player_id, equipment_revision, signature;
};
#pragma pack(pop)
static_assert(sizeof(kja_input_state) == 48, "INPUT02b x86/x64 wire ABI");
static_assert(offsetof(kja_input_state, qpc) == 16, "aligned clock");

namespace kja_input02 {
inline bool valid(const kja_input_state& s, uint64_t now, uint64_t freq, uint32_t player, uint32_t revision) {
    return s.magic == KJA_INPUT_MAGIC && s.version == KJA_INPUT_VERSION && s.bytes == sizeof(s) &&
           (s.capabilities & KJA_INPUT_DRAWN_CAP) && s.drawn <= 1 && s.weapon_class <= 12 && s.player_id == player &&
           s.equipment_revision == revision && s.qpc && s.qpc <= now && freq && now - s.qpc <= freq / 4;
}
}

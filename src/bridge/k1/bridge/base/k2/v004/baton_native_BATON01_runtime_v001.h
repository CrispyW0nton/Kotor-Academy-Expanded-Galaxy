#pragma once
#include "equipment_v001.h"
#include "baton_runtime_BATON01_runtime_v001.h"
// Included after EQUIP01. Its versioned integration adds an optional Observation output to the existing, already
// SEH/exact-EXE/game-thread guarded reader. BATON01 adds NO native call, hook, memory write, resource load or mapping.
namespace kja_baton_native {
inline bool guard = false;
inline kja_baton::Observation sample{};
inline uint32_t revision = 0, frame = 0, owner = KJA_OWNER_K2;
inline uint64_t qpc = 0;
inline int draw = -1;
inline void reset() {
    sample = {};
    revision = frame = 0;
    qpc = 0;
    draw = -1;
    owner = KJA_OWNER_K2;
}
inline bool read(uintptr_t creature, uint32_t id, kja_loadout& out) {
    sample = {};
    if (!kja_equip::read(creature, id, out, &sample)) {
        sample = {};
        return false;
    }
    if (guard) kja_baton::mark_unqualified(out, sample);
    return true;
}
inline void status(void (*log)(const char*, ...)) {
    log("BATON01 guard=%d valid=%d actor=%08x area=%08x revision=%u owner=%u draw=%d source_qpc=%llu source_frame=%u geometry=PENDING bash=PENDING",
        int(guard), int(sample.valid), sample.actor, sample.area, revision, owner, draw,
        static_cast<unsigned long long>(qpc), frame);
    for (unsigned h = 0; h < 2; ++h) {
        const auto& r = sample.hands[h];
        log("BATON01 hand=%u item=%08x base=%u wield=%u type=%u ranged=%u itemtype=%u profile=%s grip_m=unknown tip_m=unknown length_m=unknown length_ja=unknown contact=none roll=none effect=none",
            h, r.item, r.base, r.wield, r.type, r.ranged, r.itemtype,
            sample.valid && kja_baton::wield1(r) ? "UNQUALIFIED" : "not-wield1");
    }
}
// Bounded transition diagnostics. Observation identity is value-only; no actor, item, Gob, base-row pointer or profile
// survives an area/equipment boundary.
inline void tick(const kja_loadout& e, uint32_t source_frame, uint64_t source_qpc, uint32_t source_owner,
                 int draw_state, uint64_t frequency, void (*log)(const char*, ...)) {
    revision = e.revision;
    frame = source_frame;
    qpc = source_qpc;
    owner = source_owner;
    draw = draw_state;
    if (e.player_id != sample.actor) {
        sample = {};
    }
    static uint64_t next_log = 0;
    static uint32_t last_actor = KJA_ITEM_NONE, last_area = KJA_ITEM_NONE, last_revision = 0;
    const bool change = last_actor != sample.actor || last_area != sample.area || last_revision != revision;
    if (change && frequency && qpc >= next_log) {
        next_log = qpc + frequency;
        last_actor = sample.actor;
        last_area = sample.area;
        last_revision = revision;
        if (guard && (kja_baton::wield1(sample.hands[0]) || kja_baton::wield1(sample.hands[1]))) status(log);
    }
}
}

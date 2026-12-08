// Additive EQ12 seed flags; no layout or mapping-name changes.
#pragma once
#include "kja_equipment_v001.h"
#include "kja_input_INPUT02b_v001.h"
#include "kja_input_core_INPUT02b_v001.h"
namespace kja_party01 {
// EQUIP01 flags 5/6 were unused; ST01's form mask excludes them.
constexpr uint32_t seed_valid = 1u << 5, seed_drawn = 1u << 6;
// K2 flag 5: idempotent draw request, separate from the physical toggle key.
constexpr uint32_t draw_request = 1u << 5;
// K2 frame flags. Independent of equipment revision and the optional H13 render packet.
constexpr uint32_t sheath_valid = 1u << 6, sheath_drawn = 1u << 7;
inline int seed(const kja_loadout& e) {
    return (e.flags & seed_valid) ? int((e.flags & seed_drawn) != 0) : -1;
}
inline bool saber(uint32_t c) {
    return c >= KJA_W_SABER && c <= KJA_W_SHORT;
}
// Shared by the frame glue and its offline party-control fixture.
inline bool click_draw(bool, bool, bool, bool, bool, bool, bool) {
    return false;
} // Retired implicit draw
inline bool explicit_draw(bool active, bool valid, bool drawn, bool x_edge, bool blocked) {
    return active && valid && !drawn && x_edge && !blocked;
}
inline bool interaction_allowed(bool active, bool valid, bool drawn, bool draw_key, bool blocked) {
    return active && valid && !drawn && !draw_key && !blocked;
}

struct Memory {
    struct Entry {
        uint32_t id = kja_input02::none;
        bool drawn = false;
    };
    Entry entries[32]{};
    unsigned next = 0;
    int get(uint32_t id) const {
        for (const auto& e : entries)
            if (e.id == id && id != kja_input02::none) return e.drawn;
        return -1;
    }
    void put(uint32_t id, bool drawn) {
        if (id == kja_input02::none) return;
        for (auto& e : entries)
            if (e.id == id) {
                e.drawn = drawn;
                return;
            }
        entries[next] = {id, drawn};
        next = (next + 1) % 32;
    }
};
struct Drawn {
    Memory memory;
    bool drawn = false, initialized = false;
    uint32_t player = kja_input02::none, right = kja_input02::none, left = kja_input02::none;
    kja_input02::Edge toggle;
    bool equipment(uint32_t p, uint32_t r, uint32_t l, int supplied, bool combat) {
        const bool switched = !initialized || p != player;
        if (switched) {
            if (initialized) memory.put(player, drawn);
            const int remembered = memory.get(p);
            drawn = supplied >= 0 ? supplied != 0 : remembered >= 0 ? remembered != 0 : combat;
            initialized = true;
            player = p;
        }
        // Equipment revisions and weapon swaps do not silently holster the creature.
        right = r;
        left = l;
        return switched;
    }
    bool step(bool key, bool eligible, bool busy, bool request) {
        const bool edge = toggle.step(key, eligible), before = drawn;
        if (eligible && !busy) {
            if (request)
                drawn = true;
            else if (edge)
                drawn = !drawn;
        }
        memory.put(player, drawn);
        return before != drawn;
    }
};
inline const char* validity(const kja_input_state& s, uint64_t now, uint64_t freq, uint32_t p, uint32_t rev) {
    if (s.magic != KJA_INPUT_MAGIC || s.version != KJA_INPUT_VERSION || s.bytes != sizeof(s)) return "schema";
    if (!(s.capabilities & KJA_INPUT_DRAWN_CAP)) return "loadout_or_capability";
    if (s.drawn > 1 || s.weapon_class > KJA_W_UNKNOWN) return "range";
    if (s.player_id != p) return "player_id";
    if (s.equipment_revision != rev) return "equipment_revision";
    if (!s.qpc || !freq || s.qpc > now) return "clock";
    if (now - s.qpc > freq / 4) return "stale";
    return "ok";
}
// Additive K2 flag. The native bridge holds only the explicit draw ignition until its flourish starts; a released or
// cancelled request returns to normal draw.
constexpr uint32_t flourish_saber_wait = 1u << 8;
// Transition diagnostics are capped at 4/s; a pending transition is emitted on the next call.
struct Diagnostic {
    uint32_t player = kja_input02::none, from = kja_input02::none;
    const char* why = nullptr;
    uint64_t next = 0;
    bool pending = false;
    bool due(uint32_t p, const char* reason, uint64_t ms) {
        if (player != p) {
            from = player;
            player = p;
            pending = true;
        }
        if (why != reason) {
            why = reason;
            pending = true;
        }
        if (!pending || ms < next) return false;
        pending = false;
        next = ms + 250;
        return true;
    }
};
}

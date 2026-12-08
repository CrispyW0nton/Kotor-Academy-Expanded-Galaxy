#pragma once
#include <cstdint>
namespace kja_item_animation {
// Snapshots contain comparison tokens only. All dereferences use a freshly resolved creature/current queue head or the
// native handler's current argument.
struct Snapshot {
    uint32_t actor = 0, area = 0, epoch = 0;
    uintptr_t creature = 0, action = 0;
    uint32_t opcode = 0, types[7]{}, values[7]{}, clock[2]{}, started = 0, deadline = 0;
    uint16_t group = 0, count = 0, animation = 0;
    bool valid() const {
        return actor && actor != 0x7f000000u && area && area != 0x7f000000u && epoch && creature && action &&
               opcode == 0x2e && (count == 7 || count == 9 || count == 12);
    }
    bool request(const Snapshot& b) const {
        if (actor != b.actor || area != b.area || epoch != b.epoch || creature != b.creature || action != b.action ||
            opcode != b.opcode || group != b.group)
            return false;
        for (unsigned i = 0; i < 7; ++i)
            if (types[i] != b.types[i] || values[i] != b.values[i]) return false;
        return true;
    }
    bool operator==(const Snapshot& b) const {
        return request(b) && count == b.count && clock[0] == b.clock[0] && clock[1] == b.clock[1] &&
               started == b.started && deadline == b.deadline && animation == b.animation;
    }
};
struct Lease {
    Snapshot key{};
    uint32_t native_steps = 0;
    bool dispatching = false;
    uint64_t starts = 0, completions = 0, cancellations = 0;
    bool live() const { return key.valid(); }
    void clear() {
        if (live()) ++cancellations;
        key = {};
        native_steps = 0;
    }
    bool matches(const Snapshot& s) const { return live() && s.valid() && key == s; }
    bool observe(const Snapshot& s, bool qualified) {
        if (!s.valid()) {
            clear();
            return false;
        }
        if (live() && !(key == s)) clear();
        if (!live()) {
            if (!qualified) return false;
            key = s;
            native_steps = 0;
            ++starts;
        }
        return true;
    }
    static bool advances(const Snapshot& before, const Snapshot& after) {
        if (!after.valid() || !before.request(after) || after.count == 7) return false;
        if (before.count >= 9 && (before.clock[0] != after.clock[0] || before.clock[1] != after.clock[1])) return false;
        if (before.count == 12) return before == after;
        return after.count == 9 || after.count == 12;
    }
    void returned(const Snapshot& before, const Snapshot& after, int result) {
        if (!live() || !key.request(before)) return;
        if (result != 1 && result != 4) {
            ++completions;
            key = {};
            return;
        }
        if (!advances(before, after)) {
            clear();
            return;
        }
        key = after; // only our completed native call may advance progress signature
    }
};
}

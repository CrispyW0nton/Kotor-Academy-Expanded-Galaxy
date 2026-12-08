#pragma once
// Buffered 1-key intent. No native APIs or protocol-layout changes.
#include <cstdint>
namespace kja_h13 {
struct KeyContext {
    uint32_t actor = 0, area = 0, revision = 0, mode = 0;
    bool same(const KeyContext& b) const {
        return actor == b.actor && area == b.area && revision == b.revision && mode == b.mode;
    }
};
struct OneKey {
    KeyContext context{};
    bool seen = false, down = false, claimed = false, pending = false;
    void sync(const KeyContext& c, bool eligible) {
        if (!seen || !context.same(c) || !eligible) pending = false;
        context = c;
        seen = true;
    }
    bool event(bool pressed, bool eligible, const KeyContext& c) {
        sync(c, eligible);
        if (!pressed) {
            const bool swallow = claimed;
            down = claimed = false;
            return swallow;
        }
        if (down) return claimed;
        down = true;
        claimed = eligible;
        if (eligible) pending = !pending; // two complete taps before a frame cancel
        return claimed;
    }
    bool take(bool eligible, const KeyContext& c) {
        sync(c, eligible);
        const bool out = pending && eligible;
        pending = false;
        return out;
    }
};
} // namespace kja_h13

#pragma once
#include <cstdint>
#include <cstring>
#include "../../protocol/kja_protocol.h"
namespace kja_fpv01 {
inline bool wants(bool live, bool active, bool action, bool owner, bool focus, bool paused, bool gui, bool scripted,
                  bool alive, bool fresh, uint32_t flags) {
    return live && active && action && owner && focus && !paused && !gui && !scripted && alive && fresh &&
           (flags & KJA_JA_RUNNING) &&
           !(flags & (KJA_JA_THIRD_PERSON | KJA_JA_DEAD | KJA_JA_PAUSED | KJA_JA_FOLLOWING));
}
inline bool recent(uint64_t now, uint64_t event, unsigned duration) {
    return event && now >= event && now - event < duration;
}
inline bool selector(uint64_t now, uint64_t scroll, uint64_t cast, unsigned fade, bool casting) {
    return casting || recent(now, scroll, fade) || recent(now, cast, fade);
}
// Addresses are identity tokens. Callers supply freshly resolved objects only.
struct Root {
    uintptr_t gob = 0, model = 0, part = 0, node = 0;
    uint8_t visible = 0;
    bool same(const Root& b) const { return gob == b.gob && model == b.model && part == b.part && node == b.node; }
};
struct Roots {
    static constexpr unsigned capacity = 64;
    Root saved[capacity]{};
    unsigned count = 0;
    void clear() { count = 0; }
    bool capture(const Root& r) {
        if (!r.gob || !r.model || !r.part || !r.node) return false;
        for (unsigned i = 0; i < count; ++i)
            if (saved[i].gob == r.gob) return saved[i].same(r);
        if (count == capacity) return false;
        saved[count++] = r;
        return true;
    }
    bool restore(const Root& current, uint8_t& byte) const {
        for (unsigned i = 0; i < count; ++i)
            if (saved[i].same(current)) {
                if (byte == 0) {
                    byte = saved[i].visible;
                    return true;
                }
                return false;
            }
        return false;
    }
};
// Head subtrees are the only attachments hidden. Unknown sockets (including mod weapons and Force VFX) stay visible.
// Armor/robe/cape meshes belong to the body.
inline bool head_socket(const char* name) {
    return name && _stricmp(name, "headhook") == 0;
}
inline bool weapon_socket(const char* name) {
    return name && (!_stricmp(name, "rhand") || !_stricmp(name, "lhand") || !_stricmp(name, "LightsaberHook") ||
                    !_stricmp(name, "DeflectHook"));
}
}

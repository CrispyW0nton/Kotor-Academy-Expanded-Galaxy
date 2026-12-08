#pragma once
#include "../src/core_v001.h"
#include <array>

namespace kja {
enum class InputContext { gui, action, classic };
inline bool bit(const uint32_t* v, unsigned key) {
    return (v[key >> 5] & (1u << (key & 31))) != 0;
}
inline void set_bit(uint32_t* v, unsigned key, bool on) {
    const uint32_t mask = 1u << (key & 31);
    if (on)
        v[key >> 5] |= mask;
    else
        v[key >> 5] &= ~mask;
}
inline int raw_dik(USHORT make, USHORT flags, USHORT vk) {
    return make && make < 128 && !(flags & RI_KEY_E1) && vk != 255 ? make | ((flags & RI_KEY_E0) ? 0x80 : 0) : -1;
}
struct Keymap {
    bool ja[3][256]{};
    bool mouse[3][7]{};
    unsigned toggle_dik = 0x44;
    void defaults() {
        memset(ja, 0, sizeof(ja));
        memset(mouse, 0, sizeof(mouse));
        for (unsigned key : {0x11, 0x1e, 0x1f, 0x20, 0x39, 0x1d, 0x2a}) {
            ja[1][key] = true;
            ja[2][key] = true;
        }
        // Mouse 1/2, relative look, wheel. Classic leaves cursor/targeting to K2.
        mouse[1][0] = mouse[1][1] = mouse[1][5] = mouse[1][6] = true;
    }
    bool key_ja(InputContext c, unsigned key) const {
        return key < 256 && key != 1 && key != 0x29 && key != toggle_dik && ja[static_cast<int>(c)][key];
    }
    bool mouse_ja(InputContext c, unsigned item) const { return item < 7 && mouse[static_cast<int>(c)][item]; }
    void split(InputContext c, const uint32_t* physical, uint32_t* forwarded, uint32_t* native) const {
        memset(forwarded, 0, 32);
        memset(native, 0, 32);
        for (unsigned key = 0; key < 256; ++key)
            if (bit(physical, key)) set_bit(key_ja(c, key) ? forwarded : native, key, true);
    }
};
// Routed totals are independent of physical totals: GUI/focus movement never leaks on resume.
struct MouseTotals {
    uint32_t last_x = 0, last_y = 0, last_wheel = 0;
    bool baseline = false, had_look = false, had_wheel = false;
    void sample(uint32_t x, uint32_t y, uint32_t w, bool look, bool scroll, uint32_t& out_x, uint32_t& out_y,
                uint32_t& out_w) {
        if (baseline && look && had_look) {
            out_x += x - last_x;
            out_y += y - last_y;
        }
        if (baseline && scroll && had_wheel) out_w += w - last_wheel;
        last_x = x;
        last_y = y;
        last_wheel = w;
        baseline = true;
        had_look = look;
        had_wheel = scroll;
    }
};
// x86 DIDEVICEOBJECTDATA. Preserve timestamps, ordering and dwSequence for K2-owned events.
struct KeyEvent {
    uint32_t offset, data, timestamp, sequence, appdata;
};
static_assert(sizeof(KeyEvent) == 20, "DirectInput x86 event ABI");
struct KeyboardFilter {
    uint32_t native_down[8]{};
    uint32_t filter(KeyEvent* events, uint32_t count, const Keymap& map, InputContext context) {
        if (!events || count > 256) return count;
        KeyEvent incoming[256];
        memcpy(incoming, events, count * sizeof(KeyEvent));
        uint32_t n = 0;
        // Release K2-held keys on a context transition, even with no new physical event. Reserved space is reclaimed by
        // removing JA-owned events first.
        for (unsigned i = 0; i < count; ++i) {
            auto e = incoming[i];
            if (e.offset >= 256) {
                events[n++] = e;
                continue;
            }
            if (map.key_ja(context, e.offset)) continue;
            events[n++] = e;
            set_bit(native_down, e.offset, (e.data & 0x80) != 0);
        }
        for (unsigned key = 0; key < 256; ++key)
            if (bit(native_down, key) && map.key_ja(context, key) && n < 256) {
                events[n++] = {key, 0, 0, 0, 0};
                set_bit(native_down, key, false);
            }
        return n;
    }
};
}

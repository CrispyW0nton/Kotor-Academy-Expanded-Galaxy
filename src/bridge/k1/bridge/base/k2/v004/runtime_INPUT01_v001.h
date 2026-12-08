#pragma once
#include "keymap_INPUT01_v001.h"
#include "input_v002.h"

namespace kja_input {
struct Freelook02 {
    bool enabled = true;
    unsigned inhibited = 0;
    bool pass_mouse = false;
    bool sample(const Table& t, int context, const bool* physical, bool* effective, bool live) {
        const int key = t.special("freelook");
        const bool alt = enabled && context == Action && key > 0 && key < 256 && t.owners[Action][key] == JA &&
                         t.action[Action][key] == "freelook" && physical[key];
        for (unsigned b = 0; b < 2; ++b) {
            const unsigned mask = 1u << b;
            if (!physical[256 + b]) inhibited &= ~mask;
            if ((alt && !pass_mouse) || !live)
                inhibited |= physical[256 + b]
                                 ? mask
                                 : 0; // Free look on the alt key passes the mouse; GUI / pause inhibit stays
            if (inhibited & mask) effective[256 + b] = false;
        }
        return alt;
    }
};
struct Filter {
    int held[256];
    bool release_pending[256]{};
    Filter() { std::fill(std::begin(held), std::end(held), -1); }
    uint32_t filter(kja::KeyEvent* ev, uint32_t count, const Table& t, int c, bool enabled, bool pause) {
        if (!ev || count > 256) return count;
        kja::KeyEvent input[256];
        memcpy(input, ev, count * sizeof(*ev));
        uint32_t n = 0;
        auto dest = [&](unsigned k) {
            if (k >= 256) return int(k);
            if (int(k) == t.special("toggle")) return -1;
            if (enabled && (t.owners[c][k] != K2 || t.native_action[c][k] >= 0)) return -1;
            if (pause && int(k) == t.special("pause")) return -1;
            return enabled ? t.native_key[c][k] : int(k);
        };
        // Releases first. Never lose a pending release if the 256-entry native buffer fills.
        for (unsigned k = 0; k < 256; ++k)
            if (held[k] >= 0 && (release_pending[k] || held[k] != dest(k)) && n < 256) {
                ev[n++] = {unsigned(held[k]), 0, 0, 0, 0};
                held[k] = -1;
                release_pending[k] = false;
            }
        for (unsigned i = 0; i < count; ++i) {
            auto e = input[i];
            if (e.offset >= 256) {
                if (n < 256) ev[n++] = e;
                continue;
            }
            unsigned physical = e.offset;
            int target = dest(physical);
            if (!(e.data & 0x80) && held[physical] >= 0) target = held[physical];
            if (target < 0) continue;
            if (n == 256) {
                if (!(e.data & 0x80) && held[physical] >= 0) release_pending[physical] = true;
                continue;
            }
            e.offset = unsigned(target);
            ev[n++] = e;
            held[physical] = (e.data & 0x80) ? target : -1;
        }
        return n;
    }
};
inline void maps(const Table& t, kja::Keymap& out, kja::Keymap& mask) {
    out = {};
    mask = {};
    out.toggle_dik = mask.toggle_dik = unsigned(t.special("toggle"));
    for (int c = 0; c < 3; ++c)
        for (int k = 1; k < 256; ++k) {
            out.ja[c][k] = t.owners[c][k] == JA;
            mask.ja[c][k] = t.owners[c][k] != K2;
        }
    for (int c = 0; c < 3; ++c)
        for (int b = 0; b < 7; ++b) out.mouse[c][b] = mask.mouse[c][b] = t.owners[c][256 + b] == JA;
}
inline bool write_binds(const Table& t, const wchar_t* filename) {
    if (!t.valid) return false;
    // At runtime this is the bridge-owned generated file; never an INI or stock config.
    std::ofstream f(std::filesystem::path(filename), std::ios::binary);
    if (!f) return false;
    f << t.binds();
    return bool(f);
}
}

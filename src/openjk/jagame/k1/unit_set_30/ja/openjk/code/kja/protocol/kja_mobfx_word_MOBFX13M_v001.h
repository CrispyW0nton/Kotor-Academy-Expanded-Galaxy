/*
 * kja_mobfx_word_MOBFX13M_v001.h - MOBFX13M v001 (Claude 2026-11-14): the JA sprint / dash state word for the K2 presentation.
 * Director 2026-11-14 (after 13l): "add good feedback to our dash and sprint like sounds and post processing or vfx that improve
 * player experience".
 *
 * JA (MDFEATURES, kja_md_mobility_game_MDFEATURES13M_v004.inl) owns sprint and dash; K2 only presents them (lens, screen quads, dust).
 * Transport: kja_pose_block_v2.reserved[1] (offset 92) of pose slot 0 (the player), written only on an owned publish. FOOTSTEP01 owns
 * reserved[0]; no v013 reader or writer touches reserved[1] and both JA writers zero-initialise the block, so the pose ABI is unchanged.
 * An old JA writes 0 (no tag) and an old K2 ignores the word.
 *   bit   0     sprinting (and moving) this frame
 *   bit   1     dashing this frame
 *   bits  2-7   dash serial   (mod 64, +1 at each dash begin)
 *   bits  8-13  sprint serial (mod 64, +1 at each sprint start)
 *   bits 14-15  direction of the latest dash, relative to the view at its begin: 0 F, 1 B, 2 L, 3 R
 *   bits 16-23  reserved, 0 (a word with any of them set is rejected as untagged)
 *   bits 24-31  capability tag 0xD5
 * Pure: no Windows, no engine headers. Byte-identical copies: bridge base/protocol/ and JA ja/openjk/code/kja/protocol/.
 */
#ifndef KJA_MOBFX_WORD_MOBFX13M_V001_H
#define KJA_MOBFX_WORD_MOBFX13M_V001_H

#include <stdint.h>

namespace kja_mobfx_word {

constexpr uint32_t Tag = 0xD5u;
enum Dir : uint32_t { D_F = 0, D_B = 1, D_L = 2, D_R = 3 };

inline const char* dir_name(uint32_t d) {
    switch (d & 3u) { case D_F: return "F"; case D_B: return "B"; case D_L: return "L"; default: return "R"; }
}

struct Word { bool tagged = false, sprinting = false, dashing = false; uint32_t dash_serial = 0, sprint_serial = 0, dir = D_F; };

constexpr uint32_t encode(bool sprinting, bool dashing, uint32_t dash_serial, uint32_t sprint_serial, uint32_t dir) {
    return (Tag << 24) | ((dir & 3u) << 14) | ((sprint_serial & 63u) << 8) | ((dash_serial & 63u) << 2)
         | (dashing ? 2u : 0u) | (sprinting ? 1u : 0u);
}
inline Word decode(uint32_t w) {
    Word d;
    d.tagged = (w >> 24) == Tag && (w & 0x00FF0000u) == 0;
    if (!d.tagged) return d;
    d.sprinting = (w & 1u) != 0; d.dashing = (w & 2u) != 0;
    d.dash_serial = (w >> 2) & 63u; d.sprint_serial = (w >> 8) & 63u; d.dir = (w >> 14) & 3u;
    return d;
}
// Serial distance a -> b, mod 64 (0 = same, 1 = exactly one new begin).
constexpr uint32_t serial_step(uint32_t a, uint32_t b) { return (b - a) & 63u; }

// Direction of a dash from the usercmd at its begin (JA: forwardmove > 0 forward, rightmove > 0 right). The larger axis wins; a
// tie (diagonal) counts as forward/back so a forward-diagonal dash reads as the forward look. No input = forward.
inline uint32_t dir_of(int forwardmove, int rightmove) {
    const int f = forwardmove < 0 ? -forwardmove : forwardmove, r = rightmove < 0 ? -rightmove : rightmove;
    if (f >= r) return forwardmove < 0 ? D_B : D_F;
    return rightmove > 0 ? D_R : D_L;
}

// JA side: one tracker for the player. step() is called once per JA frame with that frame's mobility output; dash_begin is the
// core's begin flag and sprint_begin is true only on the frame the core starts a new sprint window (not when a running sprint
// resumes after a moment without movement input).
struct Tracker {
    uint32_t dash_serial = 0, sprint_serial = 0, dir = D_F;
    uint32_t step(bool sprinting, bool dashing, bool dash_begin, bool sprint_begin, int forwardmove, int rightmove) {
        if (dash_begin) { dash_serial = (dash_serial + 1u) & 63u; dir = dir_of(forwardmove, rightmove); }
        if (sprint_begin) sprint_serial = (sprint_serial + 1u) & 63u;
        return encode(sprinting, dashing, dash_serial, sprint_serial, dir);
    }
    // Serials survive a disable (a JA stop is not a new identity); only the live bits clear.
    uint32_t idle() const { return encode(false, false, dash_serial, sprint_serial, dir); }
};

} // namespace kja_mobfx_word

#endif /* KJA_MOBFX_WORD_MOBFX13M_V001_H */

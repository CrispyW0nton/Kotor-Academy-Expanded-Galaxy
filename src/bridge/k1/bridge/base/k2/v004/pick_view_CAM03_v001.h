// CAM03 v001 pick view (Claude 2026-10-07, DESIGN_CAM01 section 7). GPL-2.0-only.
// Under CAM03 in third person the rendered camera is K2's (position C), while the aim stays JA's eye + view angles. Picks
// and lock-on (HUD02 held target, INPUT02 aimed target, INT03 interact aim, THROWNATIVE pick) then use
// {origin = CAM03 camera C, forward = the aim direction}, so the held target follows the screen centre / the 3P reticle and
// the player's real aim. The provider is installed by camera_k2match_CAM03_v001.h; without it (cam03=0, first person, any
// v013 frame, every offline test) view() returns the block unchanged, i.e. exactly the v013 fields.
#pragma once
#include "../../protocol/kja_protocol.h"
namespace kja_cam03_pick {
inline bool (*provider)(const kja_ja_block& j, kja_vec3& pos, kja_vec3& forward) = nullptr;
inline kja_ja_block view(const kja_ja_block& j) {
    kja_ja_block v = j;
    kja_vec3 p{}, f{};
    if (provider && provider(j, p, f)) { v.cam_pos_k2 = p; v.cam_forward = f; }
    return v;
}
}

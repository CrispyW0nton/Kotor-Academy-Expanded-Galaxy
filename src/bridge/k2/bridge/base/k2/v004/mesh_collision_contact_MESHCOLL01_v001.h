#pragma once
//  GPL-2.0-only. K2-local surface receipt; no additional wire ABI or damage owner.
#include "../../protocol/kja_dismember_DISM01_v001.h"
namespace kja_mesh_contact {
struct Surface {
    kja_vec3 point{}, normal{};
    uint32_t node = 0, bone = 0;
    char model[33]{}, node_name[65]{}, bone_name[65]{};
    // Local receipt only; the existing 96-byte JA wire ABI is unchanged.
    kja_vec3 old_a{}, old_b{}, blade_a{}, blade_b{};
    bool blade = false, triangle = false;
};
// Exact consumed contact identity, including session/epoch/generation and QPC. The cut's normal is its blade plane.
// Surface::normal is the triangle normal; those different geometrical meanings must not overwrite one another.
inline bool (*read_cut)(uint32_t, const kja_cut_event&, Surface&) = nullptr;
inline bool (*read_blade)(uint32_t, const kja_cut_event&,
                          Surface&) = nullptr; // exact JA metadata fallback; never an invented mesh hit
}

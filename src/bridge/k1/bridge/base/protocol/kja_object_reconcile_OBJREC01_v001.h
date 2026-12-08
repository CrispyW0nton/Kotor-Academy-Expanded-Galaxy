//  OBJREC01: complete native snapshots, not visual absence or manifest guesses.
//  GPL-2.0-only. No struct layout change to MOD01b.
#pragma once
#include "kja_module_identity_MOD01b_v001.h"
// Additive capability flag. Old v2 producers never assert it. No ABI reuse.
constexpr uint32_t KJA_MOD_OBJECTS_COMPLETE = 8u;
namespace kja_objrec {
enum Evidence { unknown, present, absent };
inline int late_match(const kja_modb::Identity& a, const kja_mod_request& r, const bool* used, uint32_t bound) {
    if (!(r.flags & KJA_MOD_OBJECTS_VALID) || r.object_count > KJA_MOD_OBJECTS) return -1;
    if (bound) {
        for (uint32_t i = 0; i < r.object_count; ++i)
            if (r.objects[i].object_id == bound) return -1;
        if (!(r.flags & KJA_MOD_OBJECTS_COMPLETE)) return -1;
    }
    return kja_modb::match(a, r, used);
}
inline Evidence evidence(const kja_modb::Identity& a, const kja_mod_request& r, uint32_t bound) {
    if (!(r.flags & KJA_MOD_OBJECTS_VALID) || r.object_count > KJA_MOD_OBJECTS) return unknown;
    if (!a.tag || (a.kind == KJA_MOD_PLACEABLE && !a.resref)) return unknown;
    bool uncertain = false;
    for (uint32_t i = 0; i < r.object_count; ++i) {
        const auto& b = r.objects[i];
        if (bound && b.object_id == bound) return present;
        if (a.kind != b.kind) continue;
        // Either identifier may survive a script rename/template replacement. An ambiguous/claimed match is still
        // presence, never proof of deletion.
        if ((a.tag && b.tag_hash == a.tag) || (a.resref && b.resref_hash == a.resref)) return present;
        if (!b.tag_hash || (a.kind == KJA_MOD_PLACEABLE && !b.resref_hash)) uncertain = true;
    }
    return !uncertain && (r.flags & KJA_MOD_OBJECTS_COMPLETE) ? absent : unknown;
}
struct Absence {
    uint32_t epoch = 0, area = 0, frame = 0, count = 0;
    bool confirmed = false, have_frame = false;
    bool observe(uint32_t ep, uint32_t ar, uint32_t fr, Evidence proof) {
        if (ep != epoch || ar != area) {
            *this = {};
            epoch = ep;
            area = ar;
        }
        if (!ep) {
            *this = {};
            return false;
        }
        if (proof == present) {
            count = 0;
            confirmed = false;
            have_frame = false;
            return false;
        }
        if (proof == unknown) {
            count = 0;
            have_frame = false;
            return confirmed;
        }
        if (have_frame) {
            const uint32_t delta = fr - frame;
            if (!delta) return confirmed; // polling/replay never adds evidence
            if (delta >= 0x80000000u) {
                count = 0;
                confirmed = false;
            }
        }
        frame = fr;
        have_frame = true;
        if (count < 2) ++count;
        if (count == 2) confirmed = true;
        return confirmed;
    }
};
}

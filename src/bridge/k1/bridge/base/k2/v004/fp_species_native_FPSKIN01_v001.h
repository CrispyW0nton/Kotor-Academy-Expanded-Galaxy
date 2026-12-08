#pragma once
#include "fp_family_registry_FPFAMILY01_v001.h"
#include "fp3_registry_generated_v001.h"
#include "fp_species_core_FPSKIN01_v001.h"
// Included after the active chargen and FP weapon native owners. No hook/writes.
#ifdef KJA_LEVELPICK_K1
#include "fp_k1_retail_heads329.h"
#endif
namespace kja_fpskin_native {
inline bool wear(const kja_fpweapon_native::Capture& c, int mask, kja_fpskin::Wear& out) {
    const auto id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t, int)>(0x76e610)(c.creature, mask);
    if (!kja_fpweapon::present(id)) return true;
    const auto item = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x73f530)(c.client, id);
    if (!item || kja_fpweapon_native::at<uint32_t>(item, 0x14) != id ||
        kja_fpweapon_native::at<uint32_t>(item, 0x160) != c.actor)
        return false;
    out.id = id;
    out.object = item;
    out.base = kja_fpweapon_native::at<uint32_t>(item, 0xc);
    out.variation = kja_fpweapon_native::at<uint8_t>(item, 0x11c);
    std::memcpy(out.model, reinterpret_cast<const void*>(item + 0x128), 16);
    out.model[16] = 0;
    return true;
}
inline bool capture(const kja_fpweapon_native::Capture& c, uintptr_t body, uintptr_t model, const char* body_name,
                    kja_fpskin::Raw& out) {
    out = {};
    if (!c.load || !c.actor || !c.area || !c.client || !c.creature || !body || !model || !body_name ||
        !kja_fpweapon_native::qualify())
        return false;
    __try {
        using kja_fpweapon_native::at;
        const auto app = at<uintptr_t>(0xa1b4a4);
        if (!app || at<uintptr_t>(app, 4) != c.client ||
            reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x73f450)(c.client) != c.creature ||
            reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x73f550)(c.client, c.actor) != c.creature ||
            at<uint32_t>(c.creature, 4) != c.actor)
            return false;
        kja_fpskin::Raw r{};
        r.load = c.load;
        r.actor = c.actor;
        r.area = c.area;
        r.client = c.client;
        r.creature = c.creature;
        r.body = body;
        r.model = model;
        r.descriptor = at<uintptr_t>(c.creature, 0x224);
        r.stats = at<uintptr_t>(c.creature, 0x310);
        if (!r.descriptor || !r.stats || at<uintptr_t>(r.descriptor, 0x3c) != c.creature ||
            at<uintptr_t>(body, 0x84) != model)
            return false;
        r.saved_row = at<uint16_t>(r.stats, 0x94);
        r.drawn_row = at<uint16_t>(r.descriptor, 0x18);
        r.sex = at<uint8_t>(r.stats, 0x31);
        r.alignment = at<int16_t>(r.stats, 0x80);
        size_t n = 0;
        for (; n < 32 && body_name[n]; ++n) r.body_name[n] = body_name[n];
        if (n == 32 || !n) return false;
        // Native slot masks, NWScript slot indices1(body) and3(hands): exact pinned GetItemInSlot switch0x76e610. These are
        // item identities, not material proof.
        if (!wear(c, 2, r.clothes) || !wear(c, 8, r.gloves)) return false;
        r.valid = true;
        out = r;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out = {};
        return false;
    }
}
struct Selection {
    uint64_t revision = 0;
    bool admitted = false;
    kja_fpskin::Refusal why = kja_fpskin::Refusal::invalid;
    const kja_fpintake::Row* intake = nullptr;
    uint16_t saved_row = 0xffff, drawn_row = 0xffff;
    kja_fp3::Policy policy = kja_fp3::Policy::refused;
    int donor = -1;
};
inline kja_fpskin::Owner owner;
inline Selection select(const kja_fpweapon_native::Capture& c, uintptr_t body, uintptr_t model, const char* name,
                        DWORD game_thread, bool enabled) {
    kja_fpskin::Raw raw{};
    kja_fpskin::Identity identity{};
    auto why = kja_fpskin::Refusal::invalid;
    const kja_fpintake::Row* intake = nullptr;
    const auto* rows = kja_fp3_generated::appearances;
    unsigned count = kja_fp3_generated::appearance_count;
#ifdef KJA_LEVELPICK_K1
    kja_fp3::Appearance retail_rows[2]{};
#endif
    try {
        if (enabled && GetCurrentThreadId() == game_thread && capture(c, body, model, name, raw)) {
            if (!kja_chargen5::installed || kja_chargen5::faulted)
                why = kja_fpskin::Refusal::catalog_missing;
            else {
                kja_fpweapon::Snapshot items{};
#ifdef KJA_LEVELPICK_K1
                if (kja_k1fp329::retail(raw.drawn_row)) {
                    rows = retail_rows;
                    count = kja_k1fp329::select_rows(kja_chargen5::k1_human_portraits, kja_chargen5::recipes, raw,
                                                     retail_rows);
                }
#endif
                const bool items_ok = kja_fpweapon_native::capture_identity(c, items);
                if (items_ok) {
                    intake = kja_fp3_generated::find(items, kja_chargen5::recipes, raw, identity, rows, count);
                    if (!intake && kja_fp3::coherent_transition(raw, rows, count)) {
                        auto presented = raw;
                        presented.saved_row = presented.drawn_row;
                        intake =
                            kja_fp3_generated::find(items, kja_chargen5::recipes, presented, identity, rows, count);
                    }
                }
                // Keep the raw saved row as the owner identity. Never select arms for an unknown item.
                if (!items_ok)
                    why = kja_fpskin::Refusal::invalid;
                else if (intake)
                    why = kja_fpskin::Refusal::none;
                else if (kja_fp3::row_admission(kja_chargen5::recipes, raw, rows, count).policy ==
                         kja_fp3::Policy::recipe_row)
                    why = kja_fpskin::Refusal::art_missing;
                else
                    why = kja_fpskin::resolve(kja_chargen5::recipes, raw, identity);
            }
        }
        if (why == kja_fpskin::Refusal::none && !intake) {
            kja_fpweapon::Snapshot items{};
            if (kja_fpweapon_native::capture_identity(c, items)) intake = kja_fpintake::find(items, identity, raw);
            const kja_fpskin::Binding* binding = nullptr;
            if (intake) {
                const auto row = kja_fpintake::skin_binding(*intake, identity, raw);
                why = kja_fpskin::admit(identity, raw, &row, 1, binding);
            } else
                why = kja_fpskin::admit(identity, raw, nullptr, 0, binding);
        }
    } catch (...) {
        raw = {};
        identity = {};
        why = kja_fpskin::Refusal::invalid;
    }

    const auto admission = kja_fp3::row_admission(kja_chargen5::recipes, raw, rows, count);
    const auto revision = owner.observe(raw, identity, why);
    return {revision,
            revision && why == kja_fpskin::Refusal::none,
            why,
            why == kja_fpskin::Refusal::none ? intake : nullptr,
            raw.saved_row,
            raw.drawn_row,
            admission.policy,
            admission.donor};
}
}

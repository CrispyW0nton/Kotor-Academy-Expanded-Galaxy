#pragma once
// One qualified native FF completion, never a wait loop.
// 007747D0 only applies pending work for FF, force!=0, and an absent FF.
// All descriptor/identity/model-name/FE checks remain required afterwards.
namespace kja_chargen5 {
// RebuildBodyAppearance (0085A1F0) derives PERSPACE (+24), HEIGHT (+28), and GROUNDTILT (+38) from the requested
// appearance row. SetAppearanceAlignment (0085D48E) also writes the signed alignment word (+2C..+2D) from
// clientStats+80 when UpdateAppearance's suppress flag is zero. The remaining bytes +2E..+2F are still compared
// exactly.
// 0085B940 copies all 60 requested bytes for F; HEIGHT/GROUNDTILT are then
// overwritten by 0085A511/0085A54D. These fields belong to native appearance, not the creator. Keep every other byte
// exact, including all creator fields. Caller must scope this to registered, validated combined-body recipes.
inline bool wholebody_descriptor_equal(const Descriptor& desired, const Descriptor& actual) {
    for (unsigned i = 0; i < desired.size(); ++i) {
        const bool native_derived = (i >= 0x24 && i < 0x2e) || (i >= 0x38 && i < 0x3c);
        if (!native_derived && desired[i] != actual[i]) return false;
    }
    return true;
}
struct PreviewModelSlots {
    bool body_ready = false, head_present = false, head_ready = false;
    char body_name[33]{};
};
inline uintptr_t preview_model_slot(uintptr_t cc, uint32_t part, int force) {
    const auto vt = *reinterpret_cast<const uintptr_t*>(cc);
    const auto get = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t, int)>(
        *reinterpret_cast<const uintptr_t*>(vt + 0x98));
    return get(cc, part, force);
}
inline PreviewModelSlots preview_model_slots(uintptr_t cc, bool include_name = true) {
    PreviewModelSlots q;
    const auto body = preview_model_slot(cc, 0xffu, 0), head = preview_model_slot(cc, 0xfeu, 0);
    const auto model = body ? *reinterpret_cast<const uintptr_t*>(body + 0x84) : 0;
    q.body_ready = model && *reinterpret_cast<const uintptr_t*>(body + 0x98);
    q.head_present = head != 0;
    q.head_ready =
        head && *reinterpret_cast<const uintptr_t*>(head + 0x84) && *reinterpret_cast<const uintptr_t*>(head + 0x98);
    // Gob::GetModelName 004615D0: attached Model+8, not a supermodel/node.
    if (model && include_name) {
        const auto name = reinterpret_cast<const char*>(model + 8);
        for (unsigned i = 0; i < 32 && name[i]; ++i) q.body_name[i] = name[i];
    }
    return q;
}
template <class Get>
inline bool complete_preview_ff(bool combined_validated, const Descriptor& desired, const Descriptor& current, Get get,
                                unsigned& forced) {
    if (!combined_validated || !wholebody_descriptor_equal(desired, current) || current[field::head] != 0xff)
        return false;
    if (get(0xffu, 0)) return true;
    ++forced;
    return get(0xffu, 1) != 0; // exactly one synchronous retail request
}
struct WholebodyApplyFailure {
    int row = -1;
    bool changed = false, snapshot_ok = false, identity_same = false, descriptor_equal = false;
    bool native_ok = false, descriptor_owned_equal = false;
    bool slots_ok = false, combined_validated = false;
    unsigned head_byte = 0, frames = 0, forced = 0;
    uint64_t elapsed_ms = 0;
    PreviewModelSlots slots{};
    std::string race, diff;
};
inline std::string descriptor_difference(const Descriptor& desired, const Descriptor& actual) {
    std::string s;
    char b[16];
    for (unsigned i = 0; i < desired.size(); ++i)
        if (desired[i] != actual[i]) {
            snprintf(b, sizeof(b), "%s%02X:%02X>%02X", s.empty() ? "" : ",", i, unsigned(desired[i]),
                     unsigned(actual[i]));
            s += b;
        }
    return s.empty() ? "none" : s;
}
inline std::string wholebody_apply_failure_line(const WholebodyApplyFailure& q) {
    char b[1024];
    snprintf(
        b, sizeof(b),
        "WHOLEBODY_REACH02 apply_rollback row=%d changed=%d snapshot_ok=%d identity_same=%d descriptor_equal=%d combined_validated=%d head_byte=%02X slots_ok=%d body_ready=%d head_present=%d head_ready=%d body_name=\"%s\" race_cell=\"%s\" frames_since_apply_raw=%u elapsed_ms=%llu force_ff=%u diff=%s native_ok=%d descriptor_owned_equal=%d",
        q.row, int(q.changed), int(q.snapshot_ok), int(q.identity_same), int(q.descriptor_equal),
        int(q.combined_validated), q.head_byte, int(q.slots_ok), int(q.slots.body_ready), int(q.slots.head_present),
        int(q.slots.head_ready), q.slots.body_name, q.race.c_str(), q.frames,
        static_cast<unsigned long long>(q.elapsed_ms), q.forced, q.diff.c_str(), int(q.native_ok),
        int(q.descriptor_owned_equal));
    return b;
}
}

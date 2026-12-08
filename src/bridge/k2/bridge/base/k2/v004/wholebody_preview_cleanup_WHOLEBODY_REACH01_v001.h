#pragma once
// The FF-only update intentionally skips 0085A6C0. Mirror only its non-B FE removal (0085A74D..0085A763), never
// UpdateHeadModel. Called after a successful body update; failure returns through the existing AppearanceTransaction
// rollback. No new hook or equipment policy is involved.
namespace kja_wholebody_native {
inline bool complete_body_update(uintptr_t who, uintptr_t desired) {
    __try {
        if (!who || !desired) return false;
        const auto live = *reinterpret_cast<const uintptr_t*>(who + 0x224);
        const auto row = *reinterpret_cast<const uint16_t*>(desired + 0x18);
        if (!live || !kja_wholebody::find(row) || *reinterpret_cast<const uint16_t*>(live + 0x18) != row) return false;
        const auto vt = *reinterpret_cast<const uintptr_t*>(who);
        const auto get = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t, int)>(
            *reinterpret_cast<const uintptr_t*>(vt + 0x98));
        if (get(who, 0xfeu, 0)) {
            const auto remove = reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t)>(
                *reinterpret_cast<const uintptr_t*>(vt + 0x7c));
            remove(who, 0xfeu);
        }
        if (get(who, 0xfeu, 0)) return false;
        *reinterpret_cast<uint8_t*>(live + 0x34) = 0xff;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}

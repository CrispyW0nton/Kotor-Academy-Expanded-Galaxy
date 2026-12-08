#pragma once
// Included inside kja_chargen5 after snapshot helpers. Exact retail evidence: 91641a/916435/91643b: chargen adds to
// (creature+310)->stats+b8 via CExoArrayList<uint16>::AddUnique 6c0a70. 76b988..76ba0a exports that list as FeatList;
// 76b459 exports stats+30 as SubraceIndex. Server GrantFeat/AddFeat operates on a DIFFERENT stats layout and is not
// used.
namespace wookiee_native {
struct Store {
    uintptr_t stats = 0;
    bool layout() {
        if (!on_thread() || !stats) return false;
        __try {
            const auto count = at<int>(stats, 0xbc), capacity = at<int>(stats, 0xc0);
            return count >= 0 && count <= 4096 && capacity >= count && capacity <= 65536 &&
                   (!count || at<uintptr_t>(stats, 0xb8));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool get_subrace(uint8_t& value) {
        if (!layout()) return false;
        __try {
            value = at<uint8_t>(stats, 0x30);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool set_subrace(uint8_t value) {
        if (!layout()) return false;
        __try {
            at<uint8_t>(stats, 0x30) = value;
            return at<uint8_t>(stats, 0x30) == value;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool has(uint16_t feat, bool& found) {
        found = false;
        if (!layout()) return false;
        __try {
            const auto list = at<uintptr_t>(stats, 0xb8);
            const auto count = at<int>(stats, 0xbc);
            for (int i = 0; i < count; ++i)
                if (at<uint16_t>(list, unsigned(i) * 2) == feat) found = true;
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool add(uint16_t feat) {
        if (!layout()) return false;
        __try {
            if (memcmp(reinterpret_cast<const void*>(va(0x6c0a70)), "\x55\x8b\xec\x51\x89\x4d\xfc\x0f\xb7\x45\x08\x50",
                       12))
                return false;
            reinterpret_cast<void(__thiscall*)(uintptr_t, uint16_t)>(va(0x6c0a70))(stats + 0xb8, feat);
            bool found = false;
            return has(feat, found) && found;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool remove(uint16_t feat) {
        if (!layout()) return false;
        __try {
            // Native removal by value, also used on the client feat array at 8148d8..8148de. Engine retains its own
            // allocator/capacity.
            if (memcmp(reinterpret_cast<const void*>(va(0x5aa100)), "\x55\x8b\xec\x83\xec\x08\x89\x4d\xf8", 9))
                return false;
            reinterpret_cast<void(__thiscall*)(uintptr_t, uint16_t)>(va(0x5aa100))(stats + 0xb8, feat);
            bool found = true;
            return has(feat, found) && !found;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
};
inline uintptr_t creature = 0, stats = 0;
inline uint32_t actor = 0;
inline kja_c4_wookiee::Ownership ownership{};
inline bool accept(const NativeState& n, uint16_t row) {
    if (creature != n.identity.creature || stats != n.identity.stats || actor != n.identity.actor) {
        creature = n.identity.creature;
        stats = n.identity.stats;
        actor = n.identity.actor;
        ownership = {};
    }
    Store store{stats};
    const bool ok = kja_c4_wookiee::accept(store, row, ownership);
    if (!ok)
        notef("C4 v020 race feats refused: row=%u stats=%08x", unsigned(row), unsigned(stats));
    else if (kja_c4_wookiee::player(row))
        notef("C4 v020 Wookiee feats read back: row=%u feats=95,231", unsigned(row));
    return ok;
}
inline void finished() {
    creature = stats = 0;
    actor = 0;
    ownership = {};
}
}

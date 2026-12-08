// Retail OnHit material lookup. The other lookup in this function handles parries.
namespace body_sound349 {
constexpr uintptr_t lookup_site = 0x772819;
constexpr uintptr_t cell = 0x71b1d0;

inline bool body_hit(bool action, bool creature, unsigned result, bool ranged) {
    return action && creature && !ranged && (result == 1 || result == 2 || result == 3 || result == 5);
}

inline const kja_fb::ExoString* material(const kja_fb::ExoString* key) {
    if (GetCurrentThreadId() != game_thread || !native_enabled || !control.requested || !control.active ||
        control.combat_mode != KJA_COMBAT_ACTION || !key)
        return key;
    // The guarded call passes &material at EBP-40h, after the retail selector resolves its target at EBP-28h. EBP+8 is
    // the original attack record.
    __try {
        const uintptr_t base = reinterpret_cast<uintptr_t>(key);
        const auto target = kja_fb::at<uintptr_t>(base, 0x18);
        const auto attack = kja_fb::at<uintptr_t>(base, 0x48);
        if (!target || !attack) return key;
        const bool creature = kja_fb::at<uint8_t>(target, 8) == kja_fb::at<uint8_t>(0x994474);
        if (!body_hit(true, creature, kja_fb::at<uint8_t>(attack, 0x0c), kja_fb::at<uint32_t>(attack, 0x20) != 0))
            return key;
        const size_t length = key->text ? strnlen(key->text, 24) : 0;
        if (length < 2 || length == 24) return key;
        const char variant = key->text[length - 1];
        static const kja_fb::ExoString soft[2] = {{"leather0", 8}, {"leather1", 8}};
        return variant == '0' || variant == '1' ? &soft[variant - '0'] : key;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return key;
    }
}

inline int __fastcall lookup(uintptr_t table, void*, int row, const kja_fb::ExoString* key, kja_fb::ExoString* out) {
    return reinterpret_cast<kja_fb::Cell2DA>(cell)(table, row, material(key), out);
}

static kja_droidsnd2_native::Site binding{lookup_site, cell, reinterpret_cast<void*>(&lookup),
                                          uint32_t(cell - (lookup_site + 5)), false};

inline bool install(bool pinned) {
    if (!pinned || reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) != 0x400000u ||
        GetCurrentThreadId() != game_thread)
        return false;
    // Match the address of both string locals, row, table and original call.
    constexpr uint8_t sequence[] = {0x8d, 0x55, 0xdc, 0x52, 0x8d, 0x45, 0xc0, 0x50, 0x8b, 0x4d, 0xe8, 0x51,
                                    0x8b, 0x8d, 0xd0, 0xfe, 0xff, 0xff, 0xe8, 0xb2, 0x89, 0xfa, 0xff};
    __try {
        if (memcmp(reinterpret_cast<const void*>(0x772807), sequence, sizeof(sequence))) return false;
        binding.patched = kja_droidsnd2_native::write_rel(
            lookup_site, uint32_t(reinterpret_cast<uintptr_t>(&lookup) - (lookup_site + 5)));
        return binding.patched;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline void uninstall() {
    // The inherited remover restores only a call that still points to this module.
    kja_droidsnd2_native::unpatch(binding);
}
}

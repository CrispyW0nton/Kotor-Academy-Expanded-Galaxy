namespace ksecon02_native {
namespace vm = kja_testkit_native;
namespace native = console04_native;

struct Pin {
    uintptr_t address;
    const char* bytes;
};

constexpr Pin feat_remaining{0x6b8440, "\x55\x8b\xec\x83\xec\x28\x89\x4d\xe4\xc6\x45\xfa\x00\xc6\x45\xfb"};
constexpr Pin feat_use{0x6b8580, "\x55\x8b\xec\x83\xec\x10\x89\x4d\xf0\xc7\x45\xfc\x00\x00\x00\x00"};
constexpr Pin feat_check{0x6c0aa0, "\x55\x8b\xec\x83\xec\x0c\x89\x4d\xf4\xc7\x45\xfc\x00\x00\x00\x00"};
constexpr Pin spell_check{0x6a41c0, "\x55\x8b\xec\x83\xec\x0c\x89\x4d\xf4\xc7\x45\xfc\x00\x00\x00\x00"};
constexpr Pin spell_add{0x6b86a0, "\x55\x8b\xec\x83\xec\x14\x89\x4d\xec\x0f\xb6\x45\x08\x8b\x4d\xec"};
constexpr Pin retail_availability{0x5fa960, "\x55\x8b\xec\x51\x89\x4d\xfc\x83\x7d\x08\x00\x7c\x06\x83\x7d\x08"};

inline bool pinned(Pin pin) {
    return memcmp(reinterpret_cast<const void*>(pin.address), pin.bytes, 16) == 0;
}

inline uintptr_t rules() {
    return vm::at<uintptr_t>(0xa1b4d0, 0);
}
inline uintptr_t stats(const Console04Context& c) {
    return vm::at<uintptr_t>(c.identity, 0x1198);
}

inline bool feat_limit(const Console04Context& c, int& count) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        auto owner = rules();
        if (!owner || !ksecon01::pinned(ksecon01::Owner::feat_definition)) return ksecon01::owner_unavailable();
        count = vm::at<uint16_t>(owner, 0x11c);
        return count > 0 || ksecon01::owner_unavailable();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}

// A non-admitted definition is a native hole. A negative daily value denotes it.
inline bool feat_definition(const Console04Context& c, int id, int& daily) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        const auto fn = ksecon01::pinned(ksecon01::Owner::feat_definition);
        auto owner = rules();
        if (!fn || !owner) return ksecon01::owner_unavailable();
        const auto row =
            reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint16_t)>(fn)(owner, static_cast<uint16_t>(id));
        daily = row ? vm::at<uint8_t>(row, 0x33) : -1;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}

inline bool feat_uses(const Console04Context& c, int id, int& uses, int spend = 0) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        const auto owner = stats(c);
        if (!owner || !pinned(feat_remaining) || (spend && !pinned(feat_use))) return ksecon01::owner_unavailable();
        auto read = reinterpret_cast<uint8_t(__thiscall*)(uintptr_t, uint16_t)>(feat_remaining.address);
        auto use = reinterpret_cast<void(__thiscall*)(uintptr_t, uint16_t)>(feat_use.address);
        uses = read(owner, static_cast<uint16_t>(id));
        if (spend > uses) return ksecon01::owner_unavailable();
        for (int n = 0; n < spend; ++n) use(owner, static_cast<uint16_t>(id));
        if (spend) uses = read(owner, static_cast<uint16_t>(id));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}

inline bool feat_learned(const Console04Context& c, int id, int& value) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        const auto owner = stats(c);
        if (!owner || !pinned(feat_check)) return ksecon01::owner_unavailable();
        value = reinterpret_cast<int(__thiscall*)(uintptr_t, uint16_t)>(feat_check.address)(
                    owner, static_cast<uint16_t>(id)) != 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}

inline bool reversal_uses_ready(const Console04Context& c) {
    __try {
        return ksecon01::admitted(c) && pinned(feat_use);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}

inline bool class_count(const Console04Context& c, int& count) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        auto owner = stats(c);
        if (!owner) return ksecon01::owner_unavailable();
        count = vm::at<uint8_t>(owner, 0x8d);
        return (count >= 1 && count <= 2) || ksecon01::owner_unavailable();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}

inline bool class_exists(const Console04Context& c, int id) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        const auto owner = rules();
        const auto rows = owner ? vm::at<uintptr_t>(owner, 0x124) : 0;
        if (!rows || id < 0 || id >= vm::at<uint8_t>(owner, 0x121)) return false;
        const auto name = vm::at<int>(rows, id * 0x238);
        return name >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}

// The level history and VM grant owners both address the class-relative known list.
inline bool spell(const Console04Context& c, int slot, int id, int& acquired, int request = -1) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        auto owner = stats(c);
        if (!owner || slot < 0 || slot >= vm::at<uint8_t>(owner, 0x8d) || slot >= 2 || !pinned(spell_check))
            return ksecon01::owner_unavailable();
        const auto check = reinterpret_cast<int(__thiscall*)(uintptr_t, uint8_t, int)>(spell_check.address);
        if (request == 1) {
            if (!pinned(spell_add)) return ksecon01::owner_unavailable();
            reinterpret_cast<void(__thiscall*)(uintptr_t, uint8_t, int)>(spell_add.address)(
                owner, static_cast<uint8_t>(slot), id);
        } else if (request == 0) {
            const auto remove = ksecon01::pinned(ksecon01::Owner::remove_power);
            if (!remove || vm::at<int>(c.identity, 0x1110) == id) return ksecon01::owner_unavailable();
            reinterpret_cast<void(__thiscall*)(uintptr_t, int, int)>(remove)(owner, slot, id);
        }
        acquired = check(owner + 0x90 + slot * 0x28, 0, id) != 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}

inline bool current_form(const Console04Context& c, int& id) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        id = vm::at<int>(c.identity, 0x1110);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}

inline uintptr_t party_table() {
    const auto fn = ksecon01::pinned(ksecon01::Owner::party_table);
    const auto server = kja_vert_native::server();
    return fn && server ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(fn)(server) : 0;
}

inline bool hp_base(const Console04Context& c, int& base, int& raw) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        const auto owner = stats(c);
        const auto party = party_table();
        if (!owner || !party) return ksecon01::owner_unavailable();
        if (vm::at<int>(owner, 0x6c) == 1 && vm::at<int>(party, 0x118) == -1) {
            native::fail("native maximum HP is derived solely from level history in this state");
            return false;
        }
        base = vm::at<int>(c.identity, 0xe4);
        raw = vm::at<int>(c.identity, 0xe0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}

inline bool temporary_fp(const Console04Context& c, int& layer) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        const auto owner = stats(c);
        if (!owner) return ksecon01::owner_unavailable();
        layer = vm::at<int16_t>(owner, 0x132);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}

inline bool retail_party_capacity(const Console04Context& c, int& count) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        // An unknown or detoured availability entry cannot supply the retail limit. Positive capacity requires reading
        // the owner that supplies it.
        if (!pinned(retail_availability)) {
            native::fail("party capacity unavailable: patched roster needs a capacity export");
            return false;
        }
        const auto last = vm::at<uint8_t>(retail_availability.address, 16);
        if (last != 0x0b) return ksecon01::owner_unavailable();
        count = last + 1;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}

} // namespace ksecon02_native

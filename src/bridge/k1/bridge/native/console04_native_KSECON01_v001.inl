// Included after Console04Context and its existing VM and scope guards.
namespace ksecon01 {
namespace vm = kja_testkit_native;
namespace native = console04_native;

enum class Owner {
    remove_feat, remove_power, current_hp,
    get_components, set_components, get_chemicals, set_chemicals,
    party_table, played_seconds, debug_used, feat_definition
};

struct OwnerPin {
    uintptr_t address;
    const char* bytes;
};

// Steam/Aspyr detached pristine PE, image base 0x00400000. Check on each use.
constexpr OwnerPin owners[] = {
    {0x6b85f0, "\x55\x8b\xec\x83\xec\x18\x89\x4d\xe8\x0f\xb7\x45\x08\x50\x8b\x4d"},
    {0x6b8760, "\x55\x8b\xec\x83\xec\x0c\x89\x4d\xf4\xa1\xd0\xb4\xa1\x00\x89\x45"},
    {0x54a610, "\x55\x8b\xec\x83\xec\x08\x89\x4d\xf8\x8b\x45\xf8\x8b\x4d\x08\x89"},
    {0x581580, "\x55\x8b\xec\x83\xec\x10\x89\x4d\xf0\x8b\x45\xf0\x83\xb8\xac\x11"},
    {0x5815d0, "\x55\x8b\xec\x83\xec\x0c\x89\x4d\xf4\x81\x7d\x08\xff\xc9\x9a\x3b"},
    {0x5817f0, "\x55\x8b\xec\x83\xec\x10\x89\x4d\xf0\x8b\x45\xf0\x83\xb8\xac\x11"},
    {0x581840, "\x55\x8b\xec\x83\xec\x0c\x89\x4d\xf4\x81\x7d\x08\xff\xc9\x9a\x3b"},
    {0x51c8d0, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\xfc\x8b\x40\x04\x05\xb4\xf0"},
    {0x5fee60, "\x55\x8b\xec\x83\xec\x14\x56\x89\x4d\xec\x8d\x45\xf8\x50\xff\x15"},
    {0x407380, "\x55\x8b\xec\x51\x0f\xb6\x05\x7c\xb4\xa1\x00\x85\xc0\x75\x12\x83"},
    {0x6a20f0, "\x55\x8b\xec\x51\x89\x4d\xfc\x0f\xb7\x45\x08\x8b\x4d\xfc\x0f\xb7"},
};

inline uintptr_t pinned(Owner owner) {
    const auto& pin = owners[static_cast<unsigned>(owner)];
    return !memcmp(reinterpret_cast<const void*>(pin.address), pin.bytes, 16) ? pin.address : 0;
}

inline bool admitted(const Console04Context& c) {
    native::failure[0] = 0;
    if (!native::scope(c.p) || !c.identity || !native::code() ||
        console01_native::identity(c.target) != c.identity) {
        native::fail("target, game-thread scope, or bridge code pin changed");
        return false;
    }
    if (vm::depth(c.vm) != 0 || vm::at<int>(c.vm.in, vm::in_level) != -1) {
        native::fail("native VM is busy");
        return false;
    }
    return true;
}

inline bool owner_fault() {
    native::faulted = true;
    native::fail("native owner fault; session quarantined");
    return false;
}

inline bool owner_unavailable() {
    native::fail("native owner preimage or object unavailable");
    return false;
}

inline bool removal_ready(const Console04Context& c, bool feat) {
    __try {
        if (!admitted(c)) return false;
        if (!pinned(feat ? Owner::remove_feat : Owner::remove_power))
            return owner_unavailable();
        return vm::at<uintptr_t>(c.identity, 0x1198) != 0 || owner_unavailable();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return owner_fault();
    }
}

// These owners have C++ instance arguments. They do not use the NWScript
// argument stack, command mode or OBJECT_SELF. Only the inherited VM adapter
// stages and restores those fields when calling a script handler.
inline bool feat_definition(const Console04Context& c, int id, int name_ref, int desc_ref,
                            bool passive_only) {
    __try {
        if (!admitted(c)) return false;
        const auto fn = pinned(Owner::feat_definition);
        const auto rules = vm::at<uintptr_t>(0xa1b4d0, 0);
        if (!fn || !rules) return owner_unavailable();
        const auto row = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint16_t)>(fn)(
            rules, static_cast<uint16_t>(id));
        if (!row || vm::at<int>(row, 8) != name_ref || vm::at<int>(row, 0xc) != desc_ref ||
            (passive_only && vm::at<uint8_t>(row, 0x33) != 0)) {
            native::fail("loaded feat row does not match the admitted definition or has uses to preserve");
            return false;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return owner_fault();
    }
}

inline bool class_slot(const Console04Context& c, int& id) {
    __try {
        if (!admitted(c)) return false;
        const auto stats = vm::at<uintptr_t>(c.identity, 0x1198);
        if (!stats || vm::at<uint8_t>(stats, 0x8d) != 1) {
            native::fail("power change needs exactly one native class for unambiguous undo");
            return false;
        }
        id = vm::at<uint8_t>(stats, 0xab);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return owner_fault();
    }
}

inline bool remove_acquired(const Console04Context& c, bool feat, int id) {
    __try {
        if (!admitted(c)) return false;
        const auto fn = pinned(feat ? Owner::remove_feat : Owner::remove_power);
        const auto stats = vm::at<uintptr_t>(c.identity, 0x1198);
        if (!fn || !stats) return owner_unavailable();
        if (feat) {
            reinterpret_cast<void(__thiscall*)(uintptr_t, uint16_t)>(fn)(
                stats, static_cast<uint16_t>(id));
        } else {
            // Native level restoration invokes this owner with a class position.
            // class_slot restricts this command to position zero.
            if (vm::at<uint8_t>(stats, 0x8d) != 1) return owner_unavailable();
            if (vm::at<int>(c.identity, 0x1110) == id) {
                native::fail("that form is active; switch forms before removing it");
                return false;
            }
            reinterpret_cast<void(__thiscall*)(uintptr_t, int, int)>(fn)(stats, 0, id);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return owner_fault();
    }
}

inline bool current_hp(const Console04Context& c, int visible, int* value) {
    __try {
        if (!admitted(c)) return false;
        const auto fn = pinned(Owner::current_hp);
        if (!fn) return owner_unavailable();
        // An effective HP value different from the base owner can include
        // temporary HP. There is no receipt here for the temporary layer.
        if (visible < 1 || vm::at<int>(c.identity, 0xe0) != visible) {
            native::fail("current HP has a temporary or defeated state");
            return false;
        }
        if (value) reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(fn)(c.identity, *value);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return owner_fault();
    }
}

inline bool materials(const Console04Context& c, bool chemicals, int& result, const int* value,
                      int* bank = nullptr) {
    __try {
        if (!admitted(c)) return false;
        const auto getter = pinned(chemicals ? Owner::get_chemicals : Owner::get_components);
        const auto setter = value ? pinned(chemicals ? Owner::set_chemicals : Owner::set_components) : 0;
        if (!getter || (value && !setter) || !pinned(Owner::party_table))
            return owner_unavailable();
        if (bank) *bank = vm::at<int>(c.identity, 0x11ac) != 0;
        if (value) reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(setter)(c.identity, *value);
        result = reinterpret_cast<int(__thiscall*)(uintptr_t)>(getter)(c.identity);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return owner_fault();
    }
}

inline bool world_value(const Console04Context& c, bool cheat, uint32_t& result) {
    __try {
        if (!admitted(c)) return false;
        const auto get_party = pinned(Owner::party_table);
        const auto fn = pinned(cheat ? Owner::debug_used : Owner::played_seconds);
        const auto server = kja_vert_native::server();
        if (!get_party || !fn || !server) return owner_unavailable();
        const auto party = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(get_party)(server);
        if (!party) return owner_unavailable();
        if (cheat) {
            // 534600/53af20 serialize the byte at server internals +1f2f0
            // (party table +23c), combined with the process indicator.
            result = vm::at<uint8_t>(party, 0x23c) |
                     (uint32_t(reinterpret_cast<uint8_t(__cdecl*)()>(fn)() != 0) << 1);
        } else {
            result = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(fn)(party);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return owner_fault();
    }
}
}

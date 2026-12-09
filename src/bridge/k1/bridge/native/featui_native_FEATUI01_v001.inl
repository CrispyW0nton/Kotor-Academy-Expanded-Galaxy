// Included after CONSOLE04. Both campaign projections use the Steam/Aspyr ABI.
namespace featui01_native {
namespace vm = kja_testkit_native;
using ksecon02_native::Pin;

constexpr Pin class_choices{0x6be0a0, "\x55\x8b\xec\x83\xec\x18\x89\x4d\xe8\xc7\x45\xf8\x00\x00\x00\x00"};
constexpr Pin can_choose{0x6be150, "\x55\x8b\xec\x6a\xff\x68\x48\xc4\x95\x00\x64\xa1\x00\x00\x00\x00"};
constexpr Pin requirements{0x6beb10, "\x55\x8b\xec\x83\xec\x44\x56\x89\x4d\xbc\xc7\x45\xf4\x00\x00\x00"};
constexpr Pin character_level{0x6a4e00, "\x55\x8b\xec\x6a\xff\x68\x00\xba\x95\x00\x64\xa1\x00\x00\x00\x00"};
constexpr Pin base_attack{0x6a6f80, "\x55\x8b\xec\x6a\xff\x68\x38\xbb\x95\x00\x64\xa1\x00\x00\x00\x00"};
constexpr Pin can_use_skill{0x6b7a00, "\x55\x8b\xec\x83\xec\x14\x89\x4d\xec\x0f\xb6\x45\x08\x83\xf8\x64"};
constexpr Pin class_grant_level{0x6f2580, "\x55\x8b\xec\x83\xec\x08\x89\x4d\xf8\x33\xc0\x66\x89\x45\xfc\xeb"};
constexpr Pin tlk_fetch{0x71df90, "\x55\x8b\xec\x83\xec\x0c\x89\x4d\xf4\x8b\x45\x08\x50\xe8\x3e\x31"};
constexpr Pin string_dtor{0x733780, "\x55\x8b\xec\x83\xec\x08\x89\x4d\xf8\x8b\x45\xf8\x83\x38\x00\x74"};
constexpr Pin spell_definition{0x6c1450, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\xfc\x83\x78\x04\x00\x74\x21"};
constexpr Pin spell_minimum{0x6c10a0, "\x55\x8b\xec\x83\xec\x14\x89\x4d\xf0\x0f\xb6\x45\x08\x89\x45\xec"};
constexpr Pin spell_class{0x6f2a30, "\x55\x8b\xec\x51\x83\x7d\x08\x03\x74\x39\x83\x7d\x08\x04\x74\x33"};
// The picker refused to open for Force powers in both games ("native owner preimage or object unavailable"):
// custom-class-extension-k2.dll replaces CSWSpell::GetLevelForClass (0x6C10A0) and the Force-class test (0x6F2A30) with
// a detour at their first bytes (patch_config.toml), so these two never matched their retail bytes at run time. A
// detour there is the rule the game itself now uses: it is admitted when the jump lands in executable memory and the
// bytes behind the patched nine are still retail. The calls go through the address, as the game's own calls do.
inline bool pinned_or_replaced(Pin pin) {
    if (ksecon02_native::pinned(pin)) return true;
    const auto* p = reinterpret_cast<const unsigned char*>(pin.address);
    if (memcmp(p + 9, pin.bytes + 9, 7)) return false;
    uintptr_t to = 0;
    if (p[0] == 0xe9) {
        int32_t rel = 0;
        memcpy(&rel, p + 1, 4);
        to = pin.address + 5u + static_cast<uintptr_t>(rel);
    } else if (p[0] == 0x68 && p[5] == 0xc3)
        memcpy(&to, p + 1, 4);
    else
        return false;
    MEMORY_BASIC_INFORMATION m{};
    return VirtualQuery(reinterpret_cast<const void*>(to), &m, sizeof m) && m.State == MEM_COMMIT &&
           (m.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
}

constexpr uint16_t no_row = 0xffff;
constexpr int max_choices = 16;
constexpr int max_rows = 4096;
constexpr int max_tlk = 8192;
struct NativeList {
    const uint16_t* elements;
    int count;
    int capacity;
};
static_assert(sizeof(NativeList) == 12, "Steam/Aspyr x86 feat list ABI");

struct Actor {
    uintptr_t rules, stats, class_rules;
    int row_count, level, bab, class_id;
    int ability[4];
    bool bao_dur, kreia;
    uintptr_t spells;
    int class_count;
    uint8_t classes[2], class_levels[2];
    bool casting[2];
};

struct Rule {
    uint32_t name, description;
    uint8_t level, bab, ability[4], spell;
    uint16_t required[2], alternative[5], skill;
    bool offered, character_excluded;
    int class_level;
    bool skill_met, engine_nonfeat_met;
    char icon[17];
    int power_slot, power_level;
    int power_required[10];
};

inline bool actor(const Console04Context& c, Actor& out, bool powers) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        for (const auto pin : {class_choices, can_choose, requirements, character_level, base_attack, can_use_skill,
                               class_grant_level, tlk_fetch, string_dtor}) {
            if (!ksecon02_native::pinned(pin)) return ksecon01::owner_unavailable();
        }
        out.rules = ksecon02_native::rules();
        out.stats = ksecon02_native::stats(c);
        if (!out.rules || !out.stats) return ksecon01::owner_unavailable();
        const int class_count = vm::at<uint8_t>(out.stats, 0x8d);
        if (class_count < 1 || class_count > 2) return ksecon01::owner_unavailable();
        out.class_count = class_count;
        for (int slot = 0; slot < class_count; ++slot) {
            out.classes[slot] = vm::at<uint8_t>(out.stats, 0xab + slot * 0x28);
            out.class_levels[slot] = vm::at<uint8_t>(out.stats, 0xac + slot * 0x28);
        }
        out.class_id = vm::at<uint8_t>(out.stats, 0xab + (class_count - 1) * 0x28);
        if (vm::at<uintptr_t>(out.stats, 0x24) != c.identity) return ksecon01::owner_unavailable();
        const auto tag = vm::at<vm::ExoStr>(c.identity, 0x18).c;
        out.bao_dur = tag && !_stricmp(tag, "baodur");
        out.kreia = tag && !_stricmp(tag, "kreia");
        const auto classes = vm::at<uintptr_t>(out.rules, 0x124);
        if (!classes || out.class_id == 0xff) return ksecon01::owner_unavailable();
        out.class_rules = classes + out.class_id * 0x238;
        out.level = reinterpret_cast<uint8_t(__thiscall*)(uintptr_t, int)>(character_level.address)(out.stats, 0);
        out.bab = reinterpret_cast<int(__thiscall*)(uintptr_t)>(base_attack.address)(out.stats);
        const int offsets[] = {0xed, 0xef, 0xf3, 0xf5};
        for (int n = 0; n < 4; ++n) out.ability[n] = vm::at<uint8_t>(out.stats, offsets[n]);
        if (powers) {
            for (const auto pin : {spell_definition, ksecon02_native::spell_check})
                if (!ksecon02_native::pinned(pin)) return ksecon01::owner_unavailable();
            for (const auto pin : {spell_minimum, spell_class})
                if (!pinned_or_replaced(pin)) {
                    const auto* b = reinterpret_cast<const unsigned char*>(pin.address);
                    log("POWERPICK50 refused pin=%06x bytes=%02x %02x %02x %02x %02x %02x", unsigned(pin.address), b[0],
                        b[1], b[2], b[3], b[4], b[5]);
                    return ksecon01::owner_unavailable();
                }
            out.spells = vm::at<uintptr_t>(out.rules, 0x104);
            if (!out.spells || !vm::at<uintptr_t>(out.spells, 4)) return ksecon01::owner_unavailable();
            out.row_count = vm::at<int>(out.spells, 0);
            for (int slot = 0; slot < class_count; ++slot)
                out.casting[slot] = reinterpret_cast<int(__cdecl*)(int)>(spell_class.address)(out.classes[slot]) != 0;
        } else if (!ksecon02_native::feat_limit(c, out.row_count)) {
            return false;
        }
        return (out.row_count > 0 && out.row_count <= max_rows) || ksecon01::owner_unavailable();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}

// The live feat.2da loader builds these definitions. The holes and class flags come from the loaded rules for this
// host, including Override providers.
inline bool rule(const Actor& a, uint16_t id, Rule& out, bool& defined) {
    __try {
        const auto fn = ksecon01::pinned(ksecon01::Owner::feat_definition);
        if (!fn || id >= a.row_count) return ksecon01::owner_unavailable();
        const auto row = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint16_t)>(fn)(a.rules, id);
        defined = row != 0;
        if (!defined) return true;
        out.name = vm::at<uint32_t>(row, 8);
        out.description = vm::at<uint32_t>(row, 0xc);
        memcpy(out.icon, reinterpret_cast<const void*>(row + 0x18), 16);
        out.bab = vm::at<uint8_t>(row, 0x2c);
        out.level = vm::at<uint8_t>(row, 0x2d);
        for (int n = 0; n < 4; ++n) out.ability[n] = vm::at<uint8_t>(row, 0x2e + n);
        out.spell = vm::at<uint8_t>(row, 0x32);
        for (int n = 0; n < 2; ++n) out.required[n] = vm::at<uint16_t>(row, 0x38 + n * 2);
        for (int n = 0; n < 5; ++n) out.alternative[n] = vm::at<uint16_t>(row, 0x3c + n * 2);
        out.skill = vm::at<uint16_t>(row, 0x46);
        int general = 0, bonus = 0;
        reinterpret_cast<void(__thiscall*)(uintptr_t, uint16_t, int*, int*)>(class_choices.address)(a.stats, id,
                                                                                                    &general, &bonus);
        out.offered = (general || bonus) && id != 0xcf && id != 0xee;
        if (!out.offered) return true;
        out.character_excluded =
            (a.bao_dur && vm::at<int8_t>(row, 0x49) == -1) || (a.kreia && vm::at<int8_t>(row, 0x4e) == -1);
        out.class_level =
            reinterpret_cast<uint8_t(__thiscall*)(uintptr_t, uint16_t)>(class_grant_level.address)(a.class_rules, id);
        out.skill_met = out.skill == no_row ||
                        (out.skill < 0xff && reinterpret_cast<int(__thiscall*)(uintptr_t, uint8_t)>(
                                                 can_use_skill.address)(a.stats, static_cast<uint8_t>(out.skill)) != 0);
        // Supply the prerequisite IDs only to the read-only requirements query so the list can distinguish Force/class
        // restrictions from missing feats.
        uint16_t prerequisites[7]{};
        int count = 0;
        for (auto req : out.required)
            if (req != no_row) prerequisites[count++] = req;
        for (auto req : out.alternative)
            if (req != no_row) prerequisites[count++] = req;
        const NativeList assumed{prerequisites, count, count};
        out.engine_nonfeat_met = reinterpret_cast<int(__thiscall*)(uintptr_t, uint16_t, const NativeList*, int)>(
                                     requirements.address)(a.stats, id, &assumed, 0) != 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}

// The stock power panel tests UserType, the selected class's minimum total character level and both prerequisite lists.
// Hidden master/group rows use -2.
inline bool power_rule(const Actor& a, uint16_t id, Rule& out, bool& defined) {
    __try {
        if (id >= a.row_count) return ksecon01::owner_unavailable();
        const auto row =
            reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(spell_definition.address)(a.spells, id);
        const int type = row ? vm::at<uint8_t>(row, 0x14c) : 0;
        defined = row && (type == 1 || type == 5) && vm::at<int>(row, 0x180) != -2;
        if (!defined) return true;
        out.name = vm::at<uint32_t>(row, 0xc);
        out.description = vm::at<uint32_t>(row, 0x10);
        if (!out.name || out.name == 0xffffffffu) {
            defined = false;
            return true;
        }
        if ((id >= 286 && id <= 298) || (out.name >= 136488u && out.name <= 136513u)) {
            defined = false;
            return true;
        } // KPM_XARIA_* (Dathomir) powers are never listed
        memcpy(out.icon, reinterpret_cast<const void*>(row + 0x14), 16);
        std::fill(std::begin(out.power_required), std::end(out.power_required), -1);
        for (int group = 0; group < 2; ++group) {
            for (int index = 0; index < 5; ++index) {
                const int req = vm::at<int>(row, (group ? 0x180 : 0x16c) + index * 4);
                if (req == -1) break;
                out.power_required[group * 5 + index] = req;
            }
        }
        out.power_slot = -1;
        out.power_level = 255;
        for (int slot = a.class_count - 1; slot >= 0; --slot) {
            if (!a.casting[slot] || !a.class_levels[slot]) continue;
            const int level =
                reinterpret_cast<uint8_t(__thiscall*)(uintptr_t, uint8_t)>(spell_minimum.address)(row, a.classes[slot]);
            if (level == 255) continue;
            if (out.power_slot < 0 || level <= a.level) {
                out.power_slot = slot;
                out.power_level = level;
            }
            if (level <= a.level) break;
        }
        out.offered = out.power_slot >= 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}

// Compare exact native multiplicity against KSECON02's acquired predicate. An existing duplicate can be displayed as
// learned and never receives a grant.
inline bool power_counts(const Console04Context& c, const Actor& a, int id, std::array<int, 2>& counts) {
    counts = {};
    for (int slot = 0; slot < a.class_count; ++slot) {
        int learned = 0;
        if (!ksecon02_native::spell(c, slot, id, learned)) return false;
        __try {
            const auto list = a.stats + 0x90 + slot * 0x28;
            const auto ids = vm::at<const int*>(list, 0);
            const int length = vm::at<int>(list, 4), capacity = vm::at<int>(list, 8);
            if (length < 0 || length > max_rows || length > capacity || (length && !ids))
                return ksecon01::owner_unavailable();
            for (int index = 0; index < length; ++index)
                if (ids[index] == id) ++counts[slot];
            if (bool(counts[slot]) != bool(learned)) return ksecon01::owner_unavailable();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return ksecon01::owner_fault();
        }
    }
    return true;
}

inline bool ready_to_write(const Console04Context& c, bool powers) {
    if (!ksecon01::removal_ready(c, !powers)) return false;
    return powers ? (ksecon02_native::pinned(ksecon02_native::spell_add) || ksecon01::owner_unavailable())
                  : console04_native::handler(c.vm, 786);
}

inline bool eligible(const Actor& a, uint16_t id, const uint16_t* previous, int count, bool& yes) {
    __try {
        if (count < 0 || count >= max_choices || id >= a.row_count) return ksecon01::owner_unavailable();
        const NativeList picked{previous, count, count};
        // Development grants do not spend a level-up slot. Give each native category sufficient capacity for this
        // bounded batch.
        yes = reinterpret_cast<int(__thiscall*)(uintptr_t, uint16_t, uint8_t, uint8_t, const NativeList*, int)>(
                  can_choose.address)(a.stats, id, max_choices, max_choices, &picked, 0) != 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}

// CTlkTable::Fetch takes a 28-byte STR_RES. The first member is an empty CExoString. Pair it with the engine destructor
// even on fault paths.
struct TlkEntry {
    vm::ExoStr text;
    uint32_t annotation[5];
};
static_assert(sizeof(TlkEntry) == 28, "Steam/Aspyr x86 STR_RES ABI");

inline bool text(uint32_t ref, char (&out)[max_tlk + 1]) {
    out[0] = 0;
    if (ref == 0xffffffffu) return true;
    TlkEntry entry{};
    __try {
        const auto talk = vm::at<uintptr_t>(0xa1b4b0, 0);
        if (!talk) return ksecon01::owner_unavailable();
        const auto old_gender = vm::at<uint8_t>(talk, 0x3c);
        __try {
            reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t, TlkEntry*, uint8_t)>(tlk_fetch.address)(talk, ref,
                                                                                                            &entry, 0);
            if (entry.text.c) {
                const auto bytes = strnlen(entry.text.c, max_tlk);
                memcpy(out, entry.text.c, bytes);
                out[bytes] = 0;
            }
        } __finally {
            vm::at<uint8_t>(talk, 0x3c) = old_gender;
            reinterpret_cast<void(__thiscall*)(vm::ExoStr*)>(string_dtor.address)(&entry.text);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ksecon01::owner_fault();
    }
}
} // namespace featui01_native

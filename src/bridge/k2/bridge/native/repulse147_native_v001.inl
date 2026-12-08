// Repulse only. K2 action 269 writes XYZ, then the stock effect-60 consumer reads float slot 3 as distance and calls
// TestMovementPath with direct-line testing.
namespace kja_repulse147_native {
constexpr uintptr_t call_site = 0x0067798b;
constexpr uintptr_t setter = 0x005e4ec0;
constexpr unsigned char original[] = {0xe8, 0x30, 0xd5, 0xf6, 0xff};
constexpr float classic_distance_m = 6.f;
inline DWORD thread = 0;
inline void (*report)(const char*, ...) = nullptr;

inline void __fastcall centre_z(uintptr_t effect, uintptr_t, int index, float value) {
    const auto set = reinterpret_cast<void(__thiscall*)(uintptr_t, int, float)>(setter);
    set(effect, index, value);
    if (index != 2 || GetCurrentThreadId() != thread) return;
    __try {
        const auto kind = *reinterpret_cast<const uint16_t*>(effect + 8);
        const auto creator = *reinterpret_cast<const uint32_t*>(effect + 0x18);
        const auto spell = *reinterpret_cast<const uint32_t*>(effect + 0x1c);
        if (kind != 60 || !creator || creator == 0x7f000000u || (spell != 304 && spell != 305)) return;
        const auto count = *reinterpret_cast<const int*>(effect + 0x30);
        const auto ints = *reinterpret_cast<const int* const*>(effect + 0x34);
        if (count < 2 || !ints || ints[0] != 1 || ints[1] != 0) return;
        set(effect, 3, classic_distance_m);
        if (report)
            report("POWERSET147 native_repulse spell=%u caster=%08x max_m=%.2f collision=retail", spell, creator,
                   double(classic_distance_m));
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

inline bool install(DWORD owner, bool exact, void (*log)(const char*, ...)) {
    if (!exact || !owner || GetModuleHandleW(nullptr) != reinterpret_cast<HMODULE>(0x400000)) return false;
    auto* site = reinterpret_cast<unsigned char*>(call_site);
    if (memcmp(site, original, sizeof(original))) return false;
    DWORD before = 0;
    if (!VirtualProtect(site, sizeof(original), PAGE_EXECUTE_READWRITE, &before)) return false;
    bool installed = false;
    if (!memcmp(site, original, sizeof(original))) {
        thread = owner;
        report = log;
        const uint32_t relative = uint32_t(reinterpret_cast<uintptr_t>(&centre_z) - (call_site + 5));
        memcpy(site + 1, &relative, sizeof(relative));
        installed = FlushInstructionCache(GetCurrentProcess(), site, sizeof(original)) != 0;
        if (!installed) {
            memcpy(site, original, sizeof(original));
            FlushInstructionCache(GetCurrentProcess(), site, sizeof(original));
            thread = 0;
        }
    }
    DWORD unused = 0;
    const BOOL protected_again = VirtualProtect(site, sizeof(original), before, &unused);
    if (!protected_again && log) log("POWERSET147 native_repulse page_protection_restore=refused");
    return installed;
}
}

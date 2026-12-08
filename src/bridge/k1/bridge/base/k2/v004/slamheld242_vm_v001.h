#pragma once

// The call inside K2 action 580 already has the popped CExoString and the native signed byte output address. Action 578
// and all other number lookups stay stock.
namespace kja_slamheld_vm {
namespace tn = kja_testkit_native;
constexpr uintptr_t lookup_call = 0x67dc45, stock_lookup = 0x654860;
constexpr uintptr_t run_script = 0x6fd8d0, immune_handler = 0x67fec0;
inline DWORD thread = 0;
inline bool ready = false;
inline unsigned (*aj308Query)(const char*) = nullptr;
inline bool (*live_selected)() = nullptr;
inline unsigned (*fdLookup)(const char*) = nullptr;
inline uint32_t arm_cast = 0;
inline int (*classic_query)(const char*) = nullptr;

struct Settlement {
    uint32_t target = 0;
    unsigned tier = 0, ticket = 0;
    bool consumed = false, done = false;
};
inline Settlement settlement;

inline void __fastcall lookup(uintptr_t table, uintptr_t, const tn::ExoStr* key, signed char* out) {
    const char* name = key ? key->c : nullptr;
    if (ready && name && out && GetCurrentThreadId() == thread) {
        if (fdLookup && !std::strncmp(name, "KJFD_", 5)) {
            *out = static_cast<signed char>(fdLookup(name));
            return;
        }
        if (!std::strncmp(name, "KJA_SC294_", 10)) {
            *out = static_cast<signed char>(classic_query ? classic_query(name + 10) : 0);
            return;
        }
        if (aj308Query && !std::strncmp(name, "AJ308_", 6)) {
            *out = static_cast<signed char>(aj308Query(name));
            return;
        }
        if (!_stricmp(name, "KJA_MODE") && live_selected) {
            *out = live_selected() ? 1 : 0;
            return;
        }
        if (!std::strcmp(name, "KJA_SH_ARM")) {
            *out = static_cast<signed char>(arm_cast ? 1u + arm_cast % 100u : 0u);
            return;
        }
        if (!std::strncmp(name, "KJA_SH_", 7)) {
            auto& s = settlement;
            unsigned value = 0;
            if (s.target) {
                if (!s.consumed && !std::strcmp(name, "KJA_SH_TIER"))
                    value = s.tier;
                else if (!s.consumed && !std::strcmp(name, "KJA_SH_TICKET"))
                    value = s.ticket;
                else if (!s.consumed && name[7] == 'I' && name[8] >= '0' && name[8] <= '4' && !name[9])
                    value = (s.target >> (unsigned(name[8] - '0') * 7)) & 127u;
                else if (!s.consumed && !std::strcmp(name, "KJA_SH_TAKE")) {
                    s.consumed = true;
                    value = 1;
                } else if (s.consumed && !s.done && !std::strcmp(name, "KJA_SH_DONE")) {
                    s.done = true;
                    value = 1;
                }
            }
            *out = static_cast<signed char>(value);
            return;
        }
    }
    reinterpret_cast<void(__thiscall*)(uintptr_t, const tn::ExoStr*, signed char*)>(stock_lookup)(table, key, out);
}

inline bool signature(uintptr_t address, const char* expected, size_t size) {
    __try {
        return std::memcmp(reinterpret_cast<const void*>(address), expected, size) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool install(DWORD game_thread, bool exact, bool (*selected)()) {
    if (!exact || !game_thread || !selected || !signature(lookup_call, "\xe8\x16\x6c\xfd\xff", 5) ||
        !signature(run_script, "\x55\x8b\xec\x83\xec\x08\x89\x4d\xf8\x83\x7d\x08", 12) ||
        !signature(immune_handler, "\x55\x8b\xec\x83\xec\x30\x89\x4d", 8))
        return false;
    unsigned char patch[5]{};
    kja_headtex_native::relative_jump(patch, 0xe8, lookup_call, reinterpret_cast<uintptr_t>(&lookup));
    auto* site = reinterpret_cast<void*>(lookup_call);
    DWORD old = 0, discard = 0;
    if (!VirtualProtect(site, sizeof patch, PAGE_EXECUTE_READWRITE, &old)) return false;
    std::memcpy(site, patch, sizeof patch);
    const bool flushed = FlushInstructionCache(GetCurrentProcess(), site, sizeof patch) != 0;
    const bool protected_ok = VirtualProtect(site, sizeof patch, old, &discard) != 0;
    thread = game_thread;
    live_selected = selected;
    ready = flushed && protected_ok;
    return ready;
}

inline bool eligible(uint32_t caster, uint32_t target) {
    if (!ready || GetCurrentThreadId() != thread) return false;
    tn::Vm vm{};
    if (tn::open(vm) != tn::Open::ok || tn::depth(vm) != 0) return false;
    bool ok = false;
    __try {
        int immune = -1;
        using Pop = int(__thiscall*)(uintptr_t, int*);
        // GetIsImmune(target, IMMUNITY_TYPE_KNOCKDOWN, caster). This is an immunity read, never another resistance
        // check or saving throw.
        ok = reinterpret_cast<const uintptr_t*>(vm.table)[274] == immune_handler && tn::push_object(vm, caster) &&
             tn::push_int(vm, 28) && tn::push_object(vm, target) && tn::run(vm, 274, 3) >= 0 &&
             reinterpret_cast<Pop>(0x6fd9a0)(vm.vm, &immune) && immune == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(vm, 0);
    return ok;
}

inline bool native_land(uint32_t caster, uint32_t target, unsigned tier, unsigned ticket) {
    tn::Vm vm{};
    if (!ready || GetCurrentThreadId() != thread || settlement.target || tn::open(vm) != tn::Open::ok ||
        tn::depth(vm) != 0)
        return false;
    char name[] = "kjf_cast";
    tn::ExoStr script{name, sizeof(name) - 1};
    settlement = {target, tier, ticket};
    __try {
        using Run = int(__thiscall*)(uintptr_t, tn::ExoStr*, uint32_t, int);
        reinterpret_cast<Run>(run_script)(vm.vm, &script, caster, 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    const bool done = settlement.done;
    settlement = {};
    tn::restore(vm, 0);
    return done;
}
} // namespace kja_slamheld_vm

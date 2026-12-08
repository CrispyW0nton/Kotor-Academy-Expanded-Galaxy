#pragma once
// HEADTEX01 S3 lifecycle forwarding adapters + diagnostic bootstrap. Qualified installer available; not activated by
// diagnostic patch. Resource loader available; native implementation available; HOOKREG/live acceptance still pending.
#include "headtex_core_HEADTEX01_v010.h"
#include <windows.h>
#include <cstdio>
#include <intrin.h>
namespace kja_headtex_native {
using namespace kja_headtex;
inline constexpr const char* expected_exe_sha256 = "306f3cf9c45b8d9a086afe10964a3512fc202477d7f8398511b297550990ae51";
using Logger = void (*)(const char*);
inline DWORD game_thread = 0;
inline bool exact_gate = false, requested = false, loader_faulted = false;
inline Logger logger = nullptr;
inline Runtime runtime{};
inline bool qualification_preview_only = false;
inline const char* loader_state = "AVAILABLE-NOT-CALLED";
inline const char* hooks_state = "NOT-RUN";
// The bridge calls this only AFTER its file SHA-256/site gate passed, on its game thread. This is a gate result
// handoff, not a second hash implementation.
inline void configure(DWORD thread, bool exact_exe_passed, bool enable, bool preview, bool logging, Logger log) {
    game_thread = thread;
    exact_gate = exact_exe_passed;
    requested = enable;
    logger = log;
    runtime.preview = preview;
    runtime.logging = logging;
    runtime.enabled = false; // Deliberate: no lifecycle installer or qualified preview classifier connected.
}
inline bool allowed() {
    return runtime.enabled && exact_gate && game_thread != 0 && GetCurrentThreadId() == game_thread &&
           GetModuleHandleW(nullptr) == reinterpret_cast<HMODULE>(0x400000);
}
#if defined(_MSC_VER) && defined(_M_IX86)
using SetTextureOverride = uint32_t(__thiscall*)(uintptr_t, uint32_t, const ResRef*, const ResRef*, int);
using Exists = int(__thiscall*)(uintptr_t, const ResRef*, uint32_t, int*);
// GAME THREAD, SEH, synchronous only. Never cache controller/Gob/material pointers.
inline bool raw_head(uintptr_t creature) {
    if (!allowed() || !creature) return false;
    __try {
        if (!*reinterpret_cast<uintptr_t*>(creature + 0x68)) return false;
        const auto vt = *reinterpret_cast<uintptr_t*>(creature);
        if (!vt) return false;
        const auto get = *reinterpret_cast<uintptr_t*>(vt + 0x98);
        return get && reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t, int)>(get)(creature, 0xfe, 1) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool raw_exists(const ResRef& ref, uint16_t type) {
    if (!allowed() || (type != 3 && type != 0xbbf)) return false;
    __try {
        const auto manager = *reinterpret_cast<uintptr_t*>(0xa1b490);
        return manager && reinterpret_cast<Exists>(0x711ed0)(manager, &ref, type, nullptr) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool raw_apply(uintptr_t creature, const ResRef& match, const ResRef& replacement) {
    if (!allowed() || !raw_head(creature)) return false;
    __try {
        return reinterpret_cast<SetTextureOverride>(0x7ed890)(creature, 0xfe, &match, &replacement, 1) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Confirmed UpdateAppearance 0x76D200 reads clientStats+0x80, then passes the short to SetAppearanceAlignment. There is
// no accessor call in that path. The future alignment wrapper must retain its supplied short for direct callers.
inline bool raw_alignment(uintptr_t creature, int& alignment) {
    if (!allowed() || !creature) return false;
    __try {
        const auto stats = *reinterpret_cast<uintptr_t*>(creature + 0x310);
        if (!stats) return false;
        alignment = *reinterpret_cast<int16_t*>(stats + 0x80);
        return tier(alignment) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Borrowed C2DA adapter. Caller must keep an ALREADY LOADED native table alive synchronously and release it afterward
// through its qualified resource owner. No C2DA is created, loaded, released, cached or inferred from a rules slot
// here. This adapter is not called by configure, status or the integration patch.
struct NativeExo {
    char* text = nullptr;
    uint32_t size = 0;
};
static_assert(sizeof(NativeExo) == 8, "x86 CExoString");
inline bool read_context() {
    return requested && exact_gate && !loader_faulted && game_thread && GetCurrentThreadId() == game_thread &&
           GetModuleHandleW(nullptr) == reinterpret_cast<HMODULE>(0x400000);
}
inline bool decoded_shape(uintptr_t table, int& rows, int& count) {
    if (!read_context() || !table) return false;
    __try {
        if (*reinterpret_cast<int*>(table + 0x2c) != 1) return false;
        rows = *reinterpret_cast<int*>(table + 0x24);
        count = *reinterpret_cast<int*>(table + 0x28);
        return rows >= 0 && rows <= static_cast<int>(max_rows) && count == 10;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool decoded_column(uintptr_t table, const char* name, int& index) {
    if (!read_context() || !table || !name) return false;
    NativeExo key{const_cast<char*>(name), static_cast<uint32_t>(strlen(name))};
    __try {
        index = reinterpret_cast<int(__thiscall*)(uintptr_t, const NativeExo*)>(0x71aef0)(table, &key);
        return index >= 0 && index < 10;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// No C++ objects in this SEH helper. The native temporary is destroyed even after a read fault; its memory must NEVER
// be freed by our DLL's C++ allocator.
inline bool decoded_cell(uintptr_t table, int row, const char* name, char (&out)[256]) {
    out[0] = 0;
    if (!read_context() || !table || !name) return false;
    NativeExo key{const_cast<char*>(name), static_cast<uint32_t>(strlen(name))}, value{};
    int rows = 0, count = 0, index = -1;
    if (!decoded_shape(table, rows, count) || row < 0 || row >= rows || !decoded_column(table, name, index))
        return false;
    bool ok = false;
    __try {
        // False also means a valid empty cell, so it is NOT a read-failure test.
        reinterpret_cast<bool(__thiscall*)(uintptr_t, int, const NativeExo*, NativeExo*)>(0x71b1d0)(table, row, &key,
                                                                                                    &value);
        if (!value.text)
            ok = value.size == 0;
        else {
            const size_t length = strnlen(value.text, sizeof(out));
            if (length < sizeof(out)) {
                memcpy(out, value.text, length + 1);
                ok = true;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    __try {
        if (value.text) reinterpret_cast<void(__thiscall*)(NativeExo*)>(0x733780)(&value);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    if (!ok) out[0] = 0;
    return ok;
}
struct BorrowedC2DA {
    uintptr_t table; // stack-only; owner controls demand/release lifetime
    bool shape(int& rows, int& count) const { return decoded_shape(table, rows, count); }
    bool column_index(const char* name, int& index) const { return decoded_column(table, name, index); }
    bool cell(int row, const char* name, std::string& out) const {
        char buffer[256]{};
        if (!decoded_cell(table, row, name, buffer)) return false;
        out = buffer;
        return true;
    }
};
inline bool import_borrowed_c2da(uintptr_t table, Table& out, Error& error) {
    if (!read_context()) {
        error = {0, "native read gate closed"};
        return false;
    }
    try {
        BorrowedC2DA reader{table};
        return read_decoded_table(reader, out, error);
    } catch (...) {
        error = {0, "native decoded import exception"};
        return false;
    }
}

// C2DA consumes a 16-byte CResRef BY VALUE, then request=0; ret 0x14. :~C2DA is the NON-deleting destructor, safe for
// our stack object storage.
// 0x71c3d0 returns EAX and also sets loadedFlag +0x2c; check both.
using ConstructTable = uintptr_t(__thiscall*)(uintptr_t, ResRef, int);
using LoadTable = int(__thiscall*)(uintptr_t);
using DestroyTable = void(__thiscall*)(uintptr_t);
struct alignas(4) NativeTableStorage {
    unsigned char bytes[0x54]{};
};
static_assert(sizeof(NativeTableStorage) == 0x54, "native C2DA allocation size");
inline bool loader_bytes_match() {
    if (!read_context()) return false;
    __try {
        return memcmp(reinterpret_cast<void*>(0x71ad40), "\x55\x8b\xec\x6a\xff\x68\x23\x00\x96\x00", 10) == 0 &&
               memcmp(reinterpret_cast<void*>(0x71ae3f), "\xc2\x14\x00", 3) == 0 &&
               memcmp(reinterpret_cast<void*>(0x71ae80), "\x55\x8b\xec\x6a\xff\x68\x53\x00\x96\x00", 10) == 0 &&
               memcmp(reinterpret_cast<void*>(0x71c3d0), "\x55\x8b\xec\x6a\xff\x68\x9a\x00\x96\x00", 10) == 0 &&
               memcmp(reinterpret_cast<void*>(0x71aef0), "\x55\x8b\xec\x83\xec\x08\x89\x4d\xf8", 9) == 0 &&
               memcmp(reinterpret_cast<void*>(0x71b1d0), "\x55\x8b\xec\x83\xec\x10\x89\x4d\xf0", 9) == 0 &&
               memcmp(reinterpret_cast<void*>(0x733780), "\x55\x8b\xec\x83\xec\x08\x89\x4d\xf8", 9) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool table_exists(const ResRef& name) {
    if (!read_context()) return false;
    __try {
        const auto manager = *reinterpret_cast<uintptr_t*>(0xa1b490);
        return manager && reinterpret_cast<Exists>(0x711ed0)(manager, &name, 2017, nullptr) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        loader_faulted = true;
        return false;
    }
}
inline bool construct_table(NativeTableStorage& storage, const ResRef& name, bool& constructed) {
    constructed = false;
    if (!read_context()) return false;
    __try {
        const auto self = reinterpret_cast<uintptr_t>(&storage);
        const auto result = reinterpret_cast<ConstructTable>(0x71ad40)(self, name, 0);
        constructed = true;
        return result == self;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // A constructor that did not return is not safe to destruct twice; its internal EH owns partial cleanup. Latch
        // failure; no subsequent loads.
        loader_faulted = true;
        return false;
    }
}
inline bool decode_table(NativeTableStorage& storage) {
    if (!read_context()) return false;
    __try {
        const auto self = reinterpret_cast<uintptr_t>(&storage);
        if (!*reinterpret_cast<uintptr_t*>(self + 8)) return false;
        return reinterpret_cast<LoadTable>(0x71c3d0)(self) != 0 && *reinterpret_cast<int*>(self + 0x2c) == 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        loader_faulted = true;
        return false;
    }
}
inline bool destroy_table(NativeTableStorage& storage) {
    // Acquired storage must be released even when a preceding read/load set the fault latch. Do not call a deleting
    // destructor on stack storage.
    if (!exact_gate || !game_thread || GetCurrentThreadId() != game_thread) return false;
    __try {
        reinterpret_cast<DestroyTable>(0x71ae80)(reinterpret_cast<uintptr_t>(&storage));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        loader_faulted = true;
        return false;
    }
}
struct NativeTableApi {
    using Storage = NativeTableStorage;
    bool allowed() const { return loader_bytes_match(); }
    bool exists(const char* name) const { return table_exists(resref(name)); }
    bool construct(Storage& s, const char* name, bool& made) const { return construct_table(s, resref(name), made); }
    bool load(Storage& s) const { return decode_table(s); }
    bool destroy(Storage& s) const { return destroy_table(s); }
    bool shape(Storage& s, int& rows, int& count) const {
        return decoded_shape(reinterpret_cast<uintptr_t>(&s), rows, count);
    }
    bool column_index(Storage& s, const char* name, int& index) const {
        return decoded_column(reinterpret_cast<uintptr_t>(&s), name, index);
    }
    bool cell(Storage& s, int row, const char* name, std::string& out) const {
        BorrowedC2DA reader{reinterpret_cast<uintptr_t>(&s)};
        return reader.cell(row, name, out);
    }
};
// Callable by a future qualified game-thread bootstrap. The diagnostic patch does not invoke this function or activate
// hooks; no raw table survives it.
inline bool load_native_table(Table& out, Error& error) {
    NativeTableApi api;
    OwnedDecodedTable<NativeTableApi> owner(api);
    return load_resource_table(owner, out, error);
}

struct Engine {
    uintptr_t creature; // stack-only engine; never stored in runtime
    bool allowed() const { return kja_headtex_native::allowed(); }
    bool supports_named_match() const { return false; } // native cache alias fixture NOT-RUN
    bool head_present() const { return raw_head(creature); }
    bool exists(const ResRef& ref, uint16_t type) const { return raw_exists(ref, type); }
    bool apply(const ResRef& match, const ResRef& replacement) const { return raw_apply(creature, match, replacement); }
    void missing(const std::string& name, bool error) const {
        if (!logger) return;
        char text[160];
        sprintf_s(text, "HEADTEX01 missing tex=%s severity=%s native-kept", name.c_str(), error ? "error" : "warning");
        logger(text);
    }
    void applied(const Apply& a) const {
        if (!logger) return;
        char text[256];
        sprintf_s(text, "HEADTEX01 apply row=%u part=fe tier=%d %s selected=%d match=%s tex=%s path=%s serial=%llu",
                  unsigned(a.appearance), a.requested, a.dispatched ? "ok" : "failed", a.selected,
                  a.match.empty() ? "****" : a.match.c_str(), a.texture.c_str(),
                  a.path == Path::preview ? "preview" : "game", static_cast<unsigned long long>(a.serial));
        logger(text);
    }
};

// S3 forwarding adapters. The integrator's single shared hook owner must supply qualified trampolines for
// outer/alignment, and the direct original for the head call-wrap. These helpers DO NOT write hooks, enable runtime or
// load data. Original calls use __finally: an original SEH fault propagates unchanged while aborting our stack frame.
// Never call the original twice after partial work.
using UpdateAppearance = uint32_t(__thiscall*)(uintptr_t, uintptr_t, uint8_t, int, int);
using UpdateHead = uint32_t(__thiscall*)(uintptr_t, uint8_t, uintptr_t);
using AlignAppearance = uint32_t(__thiscall*)(uintptr_t, int16_t);
using ClassifyPath = bool (*)(uintptr_t, Path&);
inline ClassifyPath classify_path = nullptr;
inline Lifecycle lifecycle{};
inline Table table{};
inline bool lifecycle_faulted = false;
inline bool tracking() {
    return allowed() && !lifecycle_faulted;
}
// Native field access and the supplied read-only classifier run on game thread, under SEH. No controller, material,
// head Gob or appearance pointer is cached.
inline Capture capture(uintptr_t creature, uintptr_t desired, int supplied_alignment = -1) {
    Capture c;
    if (!tracking() || !creature) return c;
    __try {
        c.creature = creature;
        const auto appearance = *reinterpret_cast<uintptr_t*>(creature + 0x224);
        const auto stats = *reinterpret_cast<uintptr_t*>(creature + 0x310);
        if (!appearance || !stats || *reinterpret_cast<uintptr_t*>(appearance + 0x3c) != creature) return c;
        c.row = *reinterpret_cast<uint16_t*>((desired ? desired : appearance) + 0x18);
        c.alignment = supplied_alignment == -1 ? *reinterpret_cast<int16_t*>(stats + 0x80) : supplied_alignment;
        c.classified = classify_path && classify_path(creature, c.path);
        c.valid = c.row != 0xffff && tier(c.alignment) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        c.valid = false;
        lifecycle_faulted = true;
    }
    return c;
}
inline uintptr_t appearance_owner(uintptr_t appearance) {
    if (!tracking() || !appearance) return 0;
    __try {
        return *reinterpret_cast<uintptr_t*>(appearance + 0x3c);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        lifecycle_faulted = true;
        return 0;
    }
}
inline void emit_completion_cpp(const Completion& result) noexcept {
    if (!result.emit || !tracking()) return;
    // Controlled preview qualification cannot apply to gameplay, even when a table row has bit2.
    if (qualification_preview_only && result.event.path != Path::preview) return;
    try {
        Engine engine{result.creature};
        after_native(runtime, table, result.event, engine);
    } catch (...) {
        lifecycle_faulted = true;
    }
}
inline void emit_completion(const Completion& result) {
    __try {
        emit_completion_cpp(result);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        lifecycle_faulted = true;
    }
}
inline void finish_lifecycle(LifecycleFrame& frame, bool native_ok) {
    if (!frame.linked) return;
    const auto current = native_ok ? capture(frame.creature, 0) : Capture{};
    const auto result = lifecycle.end(frame, current, native_ok);
    emit_completion(result);
}
inline uint32_t forward_update(UpdateAppearance original, uintptr_t creature, uintptr_t desired, uint8_t mask,
                               int refresh, int suppress_alignment, uintptr_t caller = 0) {
    LifecycleFrame frame{};
    if (tracking()) {
        auto c = capture(creature, desired);
        if (!c.classified) c.classified = classify_update_caller(caller, c.path);
        lifecycle.begin(frame, Operation::appearance, c, (mask & 2) != 0);
    }
    uint32_t result = 0;
    bool complete = false;
    __try {
        result = original(creature, desired, mask, refresh, suppress_alignment);
        complete = true;
    } __finally {
        finish_lifecycle(frame, complete && result != 0);
    }
    return result;
}
inline uint32_t forward_head(UpdateHead original, uintptr_t appearance, uint8_t model_type, uintptr_t desired) {
    LifecycleFrame frame{};
    if (tracking()) lifecycle.begin(frame, Operation::head, capture(appearance_owner(appearance), desired));
    uint32_t result = 0;
    bool complete = false;
    __try {
        result = original(appearance, model_type, desired);
        complete = true;
    } __finally {
        finish_lifecycle(frame, complete && result != 0);
    }
    return result;
}
inline uint32_t forward_alignment(AlignAppearance original, uintptr_t appearance, int16_t alignment,
                                  uintptr_t caller = 0) {
    LifecycleFrame frame{};
    if (tracking()) {
        auto c = capture(appearance_owner(appearance), 0);
        c.alignment = alignment;
        c.valid = c.valid && tier(alignment) >= 0;
        if (!c.classified) c.classified = classify_alignment_caller(caller, c.path);
        lifecycle.begin(frame, Operation::alignment, c);
    }
    uint32_t result = 0;
    bool complete = false;
    // Native alignment is semantically void: EAX is preserved for ABI fidelity, but it must not be interpreted as a
    // success boolean.
    __try {
        result = original(appearance, alignment);
        complete = true;
    } __finally {
        finish_lifecycle(frame, complete);
    }
    return result;
}

inline UpdateAppearance original_update = nullptr;
inline AlignAppearance original_alignment = nullptr;
inline bool install_attempted = false, installed = false;
inline void* update_trampoline = nullptr;
inline void* alignment_trampoline = nullptr;
inline uint32_t __fastcall hook_update(uintptr_t self, void*, uintptr_t desired, uint8_t mask, int refresh,
                                       int suppress) {
    return forward_update(original_update, self, desired, mask, refresh, suppress,
                          reinterpret_cast<uintptr_t>(_ReturnAddress()));
}
inline uint32_t __fastcall hook_head(uintptr_t self, void*, uint8_t model_type, uintptr_t desired) {
    return forward_head(reinterpret_cast<UpdateHead>(0x85a9e0), self, model_type, desired);
}
inline uint32_t __fastcall hook_alignment(uintptr_t self, void*, int16_t alignment) {
    return forward_alignment(original_alignment, self, alignment, reinterpret_cast<uintptr_t>(_ReturnAddress()));
}
struct HookSite {
    uintptr_t address;
    size_t size;
    unsigned char before[6], after[6];
};
inline HookSite sites[3] = {{0x76d200, 6, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x74}, {}},
                            {0x85a78c, 5, {0xe8, 0x4f, 0x02, 0, 0}, {}},
                            {0x85d430, 5, {0x55, 0x8b, 0xec, 0x6a, 0xff}, {}}};
inline void relative_jump(unsigned char* out, unsigned char opcode, uintptr_t site, uintptr_t target) noexcept {
    out[0] = opcode;
    const uint32_t displacement = uint32_t(target) - uint32_t(site + 5);
    memcpy(out + 1, &displacement, 4);
}
struct NativeHookMemory {
    DWORD original_protection[3]{};
    bool protection_saved[3]{};
    bool matches(size_t i, bool original) const noexcept {
        if (!read_context() || i >= 3) return false;
        __try {
            return memcmp(reinterpret_cast<void*>(sites[i].address), original ? sites[i].before : sites[i].after,
                          sites[i].size) == 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool write(size_t i, bool restore) noexcept {
        if (!read_context() || i >= 3) return false;
        const auto& s = sites[i];
        DWORD old = 0, ignored = 0;
        bool copied = false;
        if (!VirtualProtect(reinterpret_cast<void*>(s.address), s.size, PAGE_EXECUTE_READWRITE, &old)) return false;
        if (!protection_saved[i]) {
            original_protection[i] = old;
            protection_saved[i] = true;
        }
        __try {
            memcpy(reinterpret_cast<void*>(s.address), restore ? s.before : s.after, s.size);
            copied = true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            copied = false;
        }
        const bool protected_ok =
            VirtualProtect(reinterpret_cast<void*>(s.address), s.size, original_protection[i], &ignored) != 0;
        const bool flushed =
            FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(s.address), s.size) != 0;
        return copied && protected_ok && flushed;
    }
};
inline void* make_trampoline(const HookSite& site) {
    // Each copied prefix comprises complete nonrelative instructions. Outer = push ebp/mov ebp,esp/sub esp,74;
    // alignment = push ebp/mov ebp,esp/push -1.
    auto* memory =
        static_cast<unsigned char*>(VirtualAlloc(nullptr, site.size + 5, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!memory) return nullptr;
    memcpy(memory, site.before, site.size);
    relative_jump(memory + site.size, 0xe9, reinterpret_cast<uintptr_t>(memory + site.size), site.address + site.size);
    DWORD old = 0;
    if (!VirtualProtect(memory, site.size + 5, PAGE_EXECUTE_READ, &old) ||
        !FlushInstructionCache(GetCurrentProcess(), memory, site.size + 5)) {
        VirtualFree(memory, 0, MEM_RELEASE);
        return nullptr;
    }
    return memory;
}
inline void release_uninstalled_trampolines() {
    if (update_trampoline) VirtualFree(update_trampoline, 0, MEM_RELEASE);
    if (alignment_trampoline) VirtualFree(alignment_trampoline, 0, MEM_RELEASE);
    update_trampoline = alignment_trampoline = nullptr;
    original_update = nullptr;
    original_alignment = nullptr;
}
inline bool install(bool hook_registry_qualified, bool preview_only = false) {
    // Integrator owns current registry admission; preview_only keeps native gameplay untouched. This is NOT a user
    // bypass INI. No retry, even after an install/load failure.
    if (installed) return tracking();
    if (!hook_registry_qualified) {
        hooks_state = "HOOKREG-NOT-RUN";
        return false;
    }
    if (install_attempted || !read_context()) return false;
    install_attempted = true;
    if (!classify_path) {
        hooks_state = "CLASSIFIER-MISSING";
        return false;
    }
    NativeHookMemory memory;
    for (size_t i = 0; i < 3; ++i)
        if (!memory.matches(i, true)) {
            hooks_state = "BYTE-MISMATCH";
            return false;
        }
    // All hook qualifications precede resource work. Loading is synchronous and once-only; no resource pointer is
    // retained after this call.
    Error error;
    if (!load_native_table(table, error)) {
        loader_state = "FAILED";
        hooks_state = "NOT-INSTALLED";
        if (logger) logger("HEADTEX01 native table load failed; native appearance retained");
        return false;
    }
    loader_state = "LOADED";
    update_trampoline = make_trampoline(sites[0]);
    alignment_trampoline = make_trampoline(sites[2]);
    if (!update_trampoline || !alignment_trampoline) {
        release_uninstalled_trampolines();
        hooks_state = "ALLOC-FAILED";
        return false;
    }
    original_update = reinterpret_cast<UpdateAppearance>(update_trampoline);
    original_alignment = reinterpret_cast<AlignAppearance>(alignment_trampoline);
    relative_jump(sites[0].after, 0xe9, sites[0].address, reinterpret_cast<uintptr_t>(&hook_update));
    sites[0].after[5] = 0x90;
    relative_jump(sites[1].after, 0xe8, sites[1].address, reinterpret_cast<uintptr_t>(&hook_head));
    relative_jump(sites[2].after, 0xe9, sites[2].address, reinterpret_cast<uintptr_t>(&hook_alignment));
    const auto result = install_hook_batch(memory, 3, true);
    if (!result.installed) {
        if (result.rollback_complete) release_uninstalled_trampolines();
        hooks_state = result.rollback_complete ? "ROLLED-BACK" : "ROLLBACK-UNVERIFIED-PASSTHROUGH";
        return false;
    }
    qualification_preview_only = preview_only;
    installed = true;
    runtime.enabled = true;
    hooks_state = preview_only ? "INSTALLED-PREVIEW-QUALIFICATION" : "INSTALLED";
    return true;
}

#endif
inline void status() {
    if (!logger || GetCurrentThreadId() != game_thread) return;
    char text[1024];
    sprintf_s(
        text,
        "HEADTEX01 status requested=%d active=%d exact=%d loader=%s hooks=%s lifecycle=AVAILABLE named_match=UNQUALIFIED C010-CUT=PARTIAL events=%llu attempts=%llu dispatched=%llu missing=%llu failed=%llu skipped=%llu invalid=%llu absent_head=%llu missing_logs=%llu last=%zu",
        int(requested), int(runtime.enabled), int(exact_gate), loader_state, hooks_state,
        static_cast<unsigned long long>(runtime.count.events), static_cast<unsigned long long>(runtime.count.attempts),
        static_cast<unsigned long long>(runtime.count.dispatched),
        static_cast<unsigned long long>(runtime.count.missing), static_cast<unsigned long long>(runtime.count.failed),
        static_cast<unsigned long long>(runtime.count.skipped), static_cast<unsigned long long>(runtime.count.invalid),
        static_cast<unsigned long long>(runtime.count.absent_head),
        static_cast<unsigned long long>(runtime.count.missing_logs), runtime.last_count);
    logger(text);
#if defined(_MSC_VER) && defined(_M_IX86)
    sprintf_s(
        text,
        "HEADTEX01 lifecycle entered=%llu coalesced=%llu emitted=%llu suppressed=%llu native_failed=%llu capture_failed=%llu unclassified=%llu idle=%d faulted=%d",
        static_cast<unsigned long long>(lifecycle.count.entered),
        static_cast<unsigned long long>(lifecycle.count.coalesced),
        static_cast<unsigned long long>(lifecycle.count.emitted),
        static_cast<unsigned long long>(lifecycle.count.suppressed),
        static_cast<unsigned long long>(lifecycle.count.failed_native),
        static_cast<unsigned long long>(lifecycle.count.invalid_capture),
        static_cast<unsigned long long>(lifecycle.count.unclassified), int(lifecycle.idle()), int(lifecycle_faulted));
    logger(text);
#endif
    for (size_t i = 0; i < runtime.last_count; ++i) {
        const auto& a = runtime.last[(runtime.next + 8 - runtime.last_count + i) % 8];
        sprintf_s(text, "HEADTEX01 last serial=%llu row=%u requested=%d selected=%d match=%s tex=%s dispatched=%d",
                  static_cast<unsigned long long>(a.serial), unsigned(a.appearance), a.requested, a.selected,
                  a.match.empty() ? "****" : a.match.c_str(), a.texture.c_str(), int(a.dispatched));
        logger(text);
    }
}
} // namespace kja_headtex_native

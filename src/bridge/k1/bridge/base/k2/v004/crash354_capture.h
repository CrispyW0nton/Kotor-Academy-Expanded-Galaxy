#pragma once
// x86 retail host. The VEH only observes dispatch. A handled probe is valid evidence of a first chance and must never
// disable capture of the next fault.
#include <windows.h>
#include <dbghelp.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace crash354 {
#ifdef KJA_LEVELPICK_K1
constexpr wchar_t game[] = L"k1";
#else
constexpr wchar_t game[] = L"k2";
#endif
// This dictionary is embedded in each ring so it can be read without a matching DLL.
enum Stage {
    start,
    input,
    equipment,
    handoff,
    holster,
    authority,
    panel,
    draw_input,
    holster_trace,
    baton,
    player_droid,
    footstep,
    throw_input,
    force_target,
    judgment,
    force_cast,
    stealth,
    enemy,
    ragdoll,
    powers,
    combat,
    slam,
    dism_droid,
    dism_parts,
    npc_post,
    hud,
    gear,
    publish,
    classic_hold,
    telemetry,
    overlays,
    body_end,
    console,
    retail,
    render,
    npc_render,
    cull,
    skin,
    skin_holster,
    skin_ragdoll,
    skin_dism,
    skin_npc,
    skin_judgment,
    skin_mesh,
    player_takeover,
    skin_player,
    input_tail,
    count
};
constexpr char names[][24] = {"frame/start",
                              "input",
                              "equipment",
                              "handoff",
                              "holster",
                              "authority",
                              "hud/mode",
                              "draw/input",
                              "HOLSTER326",
                              "BATON01",
                              "PLAYDROID",
                              "FOOTSTEP01",
                              "throw/input",
                              "force/target",
                              "JUDGMENT",
                              "force/cast",
                              "stealth",
                              "ENEMY01",
                              "RAGDOLL",
                              "force/powers",
                              "CB01/combat",
                              "SLAM",
                              "DISMDROID",
                              "DISM04",
                              "NPC/post-combat",
                              "HUD02",
                              "gear",
                              "publish",
                              "CLASSICHOLD",
                              "telemetry",
                              "overlays",
                              "frame/body-end",
                              "console/services",
                              "retail/between-hooks",
                              "render",
                              "NPC/render",
                              "cull",
                              "skin",
                              "skin/holster",
                              "skin/ragdoll",
                              "skin/DISM04",
                              "skin/NPC",
                              "skin/JUDGMENT",
                              "skin/mesh",
                              "player/takeover",
                              "skin/player",
                              "input/after-baton"};
static_assert(sizeof(names) / sizeof(names[0]) == count, "stage dictionary");
struct Ring {
    DWORD magic, version, pid, game_thread, stages, slots;
    char dictionary[count][24];
    alignas(8) volatile LONG64 last;
    alignas(8) volatile LONG64 history[128];
};
inline Ring* ring;
inline volatile LONG owner;
inline wchar_t prefix[MAX_PATH];
inline DWORD setup_error;
inline PVOID veh;
inline LPTOP_LEVEL_EXCEPTION_FILTER previous;
inline decltype(&MiniDumpWriteDump) rich_writer;
inline DWORD tls_index = FLS_OUT_OF_INDEXES;
inline thread_local bool busy;
inline volatile LONG rich_claim;

template <typename Frame> inline void mark(const Frame& frame, Stage stage) {
    if (!ring || GetCurrentThreadId() != owner) return;
    const LONG64 value = (static_cast<LONG64>(frame) << 32) | static_cast<DWORD>(stage);
    if (stage != retail) InterlockedExchange64(&ring->history[frame % 128], value);
    InterlockedExchange64(&ring->last, value);
}
struct ReturnToRetail {
    const uint32_t& frame;
    static inline thread_local unsigned depth;
    Stage restore;
    explicit ReturnToRetail(const uint32_t& current) : frame(current), restore(retail) {
        if (depth++ && ring && GetCurrentThreadId() == owner)
            restore = static_cast<Stage>(static_cast<DWORD>(ring->last));
    }
    ~ReturnToRetail() {
        --depth;
        mark(frame, restore);
    }
};
inline void* mapped(const wchar_t* path, DWORD size, DWORD disposition) {
    HANDLE file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr, disposition,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return nullptr;
    HANDLE map = CreateFileMappingW(file, nullptr, PAGE_READWRITE, 0, size, nullptr);
    DWORD error = map ? ERROR_SUCCESS : GetLastError();
    void* view = map ? MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, size) : nullptr;
    if (map && !view) error = GetLastError();
    if (map) CloseHandle(map);
    CloseHandle(file);
    if (!view) SetLastError(error);
    return view;
}

// Fixed x86 minidump, written directly to pre-sized mapped pages. None of the DbgHelp, module enumeration, symbol
// lookup or raw EBP walking runs in the VEH.
#pragma pack(push, 4)
struct Mini {
    MINIDUMP_HEADER h;
    MINIDUMP_DIRECTORY dir[4];
    MINIDUMP_SYSTEM_INFO sys;
    MINIDUMP_EXCEPTION_STREAM ex;
    DWORD threads;
    MINIDUMP_THREAD thread;
    BYTE context[sizeof(CONTEXT)];
    BYTE stack[2048];
    DWORD modules;
    MINIDUMP_MODULE module[192];
    struct Name {
        DWORD bytes;
        wchar_t text[MAX_PATH];
    } paths[192];
};
#pragma pack(pop)
static_assert(sizeof(void*) == 4, "retail context must be x86");
static_assert(offsetof(Mini, thread) == offsetof(Mini, threads) + 4, "thread list layout");
static_assert(offsetof(Mini, module) == offsetof(Mini, modules) + 4, "module list layout");
inline Mini images; // published once, outside the loader lock
inline volatile LONG image_count;
inline void list_images() {
    // Older hosts can still use the compact reporter without a module catalogue.
    const HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
    const auto snapshot_modules =
        reinterpret_cast<decltype(&CreateToolhelp32Snapshot)>(GetProcAddress(kernel, "CreateToolhelp32Snapshot"));
    const auto first_module = reinterpret_cast<decltype(&Module32FirstW)>(GetProcAddress(kernel, "Module32FirstW"));
    const auto next_module = reinterpret_cast<decltype(&Module32NextW)>(GetProcAddress(kernel, "Module32NextW"));
    if (!snapshot_modules || !first_module || !next_module) return;
    HANDLE snapshot = snapshot_modules(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snapshot == INVALID_HANDLE_VALUE) return;
    MODULEENTRY32W e{};
    e.dwSize = sizeof(e);
    for (BOOL ok = first_module(snapshot, &e); ok && images.modules < 192; ok = next_module(snapshot, &e)) {
        DWORD i = images.modules++;
        auto& m = images.module[i];
        auto& name = images.paths[i];
        m.BaseOfImage = reinterpret_cast<uintptr_t>(e.modBaseAddr);
        m.SizeOfImage = e.modBaseSize;
        m.ModuleNameRva = offsetof(Mini, paths) + i * sizeof(name);
        wcsncpy_s(name.text, e.szExePath, _TRUNCATE);
        name.bytes = DWORD(wcslen(name.text) * sizeof(wchar_t));
    }
    CloseHandle(snapshot);
    InterlockedExchange(&image_count, static_cast<LONG>(images.modules));
}
struct Pair {
    char* text;
    Mini* dump;
    DWORD tid;
};
inline void NTAPI release_pair(void* value) {
    auto* p = static_cast<Pair*>(value);
    if (!p) return;
    if (p->dump) UnmapViewOfFile(p->dump);
    if (p->text) UnmapViewOfFile(p->text);
    VirtualFree(p, 0, MEM_RELEASE);
}
inline Pair* pair(DWORD tid) {
    if (tls_index == FLS_OUT_OF_INDEXES || !prefix[0]) return nullptr;
    auto* p = static_cast<Pair*>(FlsGetValue(tls_index));
    if (!p) {
        p = static_cast<Pair*>(VirtualAlloc(nullptr, sizeof(Pair), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        if (!p) return nullptr;
        if (!FlsSetValue(tls_index, p)) {
            release_pair(p);
            return nullptr;
        }
        p->tid = tid;
    }
    wchar_t path[MAX_PATH];
    if (!p->text && _snwprintf_s(path, _TRUNCATE, L"%s_t%lu.txt", prefix, tid) > 0)
        p->text = static_cast<char*>(mapped(path, 512, OPEN_ALWAYS));
    if (!p->dump && _snwprintf_s(path, _TRUNCATE, L"%s_t%lu.dmp", prefix, tid) > 0) {
        p->dump = static_cast<Mini*>(mapped(path, sizeof(Mini), OPEN_ALWAYS));
    }
    const DWORD n = InterlockedCompareExchange(&image_count, 0, 0);
    if (p->dump && p->dump->modules != n) {
        memcpy(p->dump->module, images.module, n * sizeof(MINIDUMP_MODULE));
        memcpy(p->dump->paths, images.paths, n * sizeof(Mini::Name));
        p->dump->modules = n;
    }
    return p;
}
inline bool severe(DWORD c) {
    return (c >> 30) == 3 || c == EXCEPTION_DATATYPE_MISALIGNMENT;
}
inline void observe(EXCEPTION_POINTERS* ep, bool terminal) {
    const auto& er = *ep->ExceptionRecord;
    const auto& ctx = *ep->ContextRecord;
    const DWORD tid = GetCurrentThreadId();
    Pair* p = pair(tid);
    if (!p) return;
    LARGE_INTEGER qpc;
    QueryPerformanceCounter(&qpc);
    const auto crumb = ring ? static_cast<ULONGLONG>(InterlockedCompareExchange64(&ring->last, 0, 0)) : 0;
    const DWORD stage = static_cast<DWORD>(crumb);
    MEMORY_BASIC_INFORMATION image{};
    VirtualQuery(er.ExceptionAddress, &image, sizeof(image));
    if (p->text) {
        const wchar_t* module = L"?";
        const DWORD modules = InterlockedCompareExchange(&image_count, 0, 0);
        for (DWORD i = 0; i < modules; ++i) {
            if (images.module[i].BaseOfImage != reinterpret_cast<uintptr_t>(image.AllocationBase)) continue;
            const wchar_t* slash = wcsrchr(images.paths[i].text, L'\\');
            module = slash ? slash + 1 : images.paths[i].text;
            break;
        }
        char line[512]{};
        int n = _snprintf_s(
            line, _TRUNCATE,
            "CRASH354 dispatch=%s pid=%lu tid=%lu qpc=%lld code=%08lX pc=%08lX allocation_base=%p "
            "module=%.48ls+%lX operation=%lu operand=%08lX game_tid=%lu game_frame=%lu last_entered=%s "
            "eax=%08lX ebx=%08lX ecx=%08lX edx=%08lX esi=%08lX edi=%08lX ebp=%08lX esp=%08lX dump=%s\r\n",
            terminal ? "top_level" : "first_chance", GetCurrentProcessId(), tid, qpc.QuadPart, er.ExceptionCode,
            ctx.Eip, image.AllocationBase, module, ctx.Eip - reinterpret_cast<uintptr_t>(image.AllocationBase),
            er.NumberParameters ? er.ExceptionInformation[0] : 0,
            er.NumberParameters > 1 ? er.ExceptionInformation[1] : 0, owner, static_cast<DWORD>(crumb >> 32),
            ring && stage < count ? names[stage] : "unknown", ctx.Eax, ctx.Ebx, ctx.Ecx, ctx.Edx, ctx.Esi, ctx.Edi,
            ctx.Ebp, ctx.Esp, p->dump ? "context" : "unavailable");
        if (n > 0) {
            memset(p->text, ' ', 512);
            memcpy(p->text, line, n);
            p->text[511] = '\n';
        }
    }
    if (!p->dump) return;
    Mini& d = *p->dump;
    d.h.Signature = 0;
    MemoryBarrier();
    d.h.Version = MINIDUMP_VERSION;
    d.h.NumberOfStreams = 4;
    d.h.StreamDirectoryRva = offsetof(Mini, dir);
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER utc;
    utc.LowPart = now.dwLowDateTime;
    utc.HighPart = now.dwHighDateTime;
    d.h.TimeDateStamp = DWORD(utc.QuadPart / 10000000 - 11644473600ULL);
    d.dir[0] = {SystemInfoStream, {sizeof(d.sys), offsetof(Mini, sys)}};
    d.dir[1] = {ExceptionStream, {sizeof(d.ex), offsetof(Mini, ex)}};
    d.dir[2] = {ThreadListStream, {sizeof(DWORD) + sizeof(d.thread), offsetof(Mini, threads)}};
    d.dir[3] = {ModuleListStream, {DWORD(4 + d.modules * sizeof(MINIDUMP_MODULE)), offsetof(Mini, modules)}};
    d.sys.ProcessorArchitecture = PROCESSOR_ARCHITECTURE_INTEL;
    d.sys.PlatformId = VER_PLATFORM_WIN32_NT;
    d.ex.ThreadId = tid;
    auto& record = d.ex.ExceptionRecord;
    record.ExceptionCode = er.ExceptionCode;
    record.ExceptionFlags = er.ExceptionFlags;
    record.ExceptionAddress = reinterpret_cast<uintptr_t>(er.ExceptionAddress);
    record.NumberParameters =
        er.NumberParameters < EXCEPTION_MAXIMUM_PARAMETERS ? er.NumberParameters : EXCEPTION_MAXIMUM_PARAMETERS;
    for (DWORD i = 0; i < EXCEPTION_MAXIMUM_PARAMETERS; ++i)
        record.ExceptionInformation[i] = i < record.NumberParameters ? er.ExceptionInformation[i] : 0;
    memcpy(d.context, &ctx, sizeof(ctx));
    d.ex.ThreadContext = {sizeof(ctx), offsetof(Mini, context)};
    d.threads = 1;
    d.thread.ThreadId = tid;
    d.thread.ThreadContext = d.ex.ThreadContext;
    auto& stack = d.thread.Stack;
    stack.StartOfMemoryRange = ctx.Esp;
    SIZE_T copied = 0;
    MEMORY_BASIC_INFORMATION region{};
    if (VirtualQuery(reinterpret_cast<void*>(ctx.Esp), &region, sizeof(region)) && region.State == MEM_COMMIT &&
        !(region.Protect & (PAGE_GUARD | PAGE_NOACCESS))) {
        const SIZE_T avail = region.RegionSize - (ctx.Esp - reinterpret_cast<uintptr_t>(region.BaseAddress));
        ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(ctx.Esp), d.stack,
                          avail < sizeof(d.stack) ? avail : sizeof(d.stack), &copied);
    }
    if (copied < sizeof(d.stack)) memset(d.stack + copied, 0, sizeof(d.stack) - copied);
    stack.Memory = {static_cast<DWORD>(copied), offsetof(Mini, stack)};
    MemoryBarrier();
    d.h.Signature = MINIDUMP_SIGNATURE;
}
inline LONG WINAPI first(EXCEPTION_POINTERS* ep) {
    // 355: a C++ throw (E06D7363) that somebody catches is normal; it is written only when it stays unhandled
    // (final_filter).
    if (!busy && ep && ep->ExceptionRecord && ep->ContextRecord && ep->ExceptionRecord->ExceptionCode != 0xE06D7363u &&
        severe(ep->ExceptionRecord->ExceptionCode)) {
        DWORD saved_error = GetLastError();
        busy = true;
        __try {
            observe(ep, false);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            OutputDebugStringA("CRASH354 first-chance writer fault\n");
        }
        busy = false;
        SetLastError(saved_error);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
inline LONG WINAPI final_filter(EXCEPTION_POINTERS* ep) {
    if (busy || !ep || !ep->ExceptionRecord || !ep->ContextRecord) return EXCEPTION_CONTINUE_SEARCH;
    busy = true;
    __try {
        __try {
            observe(ep, true);
            if (rich_writer && InterlockedCompareExchange(&rich_claim, 1, 0) == 0) {
                wchar_t out[MAX_PATH];
                if (_snwprintf_s(out, _TRUNCATE, L"%s_t%lu_full.dmp", prefix, GetCurrentThreadId()) > 0) {
                    HANDLE file = CreateFileW(out, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW,
                                              FILE_ATTRIBUTE_NORMAL, nullptr);
                    if (file != INVALID_HANDLE_VALUE) {
                        MINIDUMP_EXCEPTION_INFORMATION ex{GetCurrentThreadId(), ep, FALSE};
                        if (!rich_writer(GetCurrentProcess(), GetCurrentProcessId(), file, MiniDumpNormal, &ex, nullptr,
                                         nullptr))
                            OutputDebugStringA("CRASH354 full dump failed; consult compact pair\n");
                        CloseHandle(file);
                    }
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            OutputDebugStringA("CRASH354 terminal writer fault\n");
        }
        return previous ? previous(ep) : EXCEPTION_CONTINUE_SEARCH;
    } __finally {
        busy = false;
    }
}
inline bool open_ring(const wchar_t* dir) {
    FILETIME creation{}, exit_time{}, kernel{}, user{};
    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exit_time, &kernel, &user)) return false;
    if (_snwprintf_s(prefix, _TRUNCATE, L"%s\\kja_%s_crash_%08lx%08lx_p%lu", dir, game, creation.dwHighDateTime,
                     creation.dwLowDateTime, GetCurrentProcessId()) <= 0)
        return false;
    wchar_t filename[MAX_PATH];
    if (_snwprintf_s(filename, _TRUNCATE, L"%s.ring", prefix) <= 0) return false;
    ring = static_cast<Ring*>(mapped(filename, sizeof(Ring), CREATE_NEW));
    if (!ring) return false;
    ring->version = 1;
    ring->pid = GetCurrentProcessId();
    ring->game_thread = owner;
    ring->stages = count;
    ring->slots = 128;
    memcpy(ring->dictionary, names, sizeof(names));
    MemoryBarrier();
    ring->magic = 0x34353343;
    return true;
}
// Both retail admission gates have passed. Pin before registering callbacks which Windows can dispatch on arbitrary
// threads. No library load or module walk here.
inline void arm(const wchar_t* directory) {
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(&first), &self)) {
        setup_error = GetLastError();
        return;
    }
    if (!open_ring(directory)) {
        setup_error = GetLastError();
        wchar_t temp[MAX_PATH];
        const auto temp_path = reinterpret_cast<decltype(&GetTempPathW)>(
            GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetTempPathW"));
        DWORD len = temp_path ? temp_path(MAX_PATH, temp) : 0;
        if (len && len < MAX_PATH && temp[len - 1] == L'\\') temp[len - 1] = 0;
        if (!len || len >= MAX_PATH || !open_ring(temp)) prefix[0] = 0;
    }
    tls_index = FlsAlloc(release_pair);
    const auto add_handler = reinterpret_cast<decltype(&AddVectoredExceptionHandler)>(
        GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "AddVectoredExceptionHandler"));
    veh = add_handler ? add_handler(1, first) : nullptr;
    if (!veh && !setup_error) setup_error = add_handler ? GetLastError() : ERROR_PROC_NOT_FOUND;
    previous = SetUnhandledExceptionFilter(final_filter);
}
inline void game_thread_ready() {
    InterlockedExchange(&owner, static_cast<LONG>(GetCurrentThreadId()));
    if (ring) ring->game_thread = owner;
    list_images();
    auto dll = LoadLibraryExW(L"dbghelp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (dll) rich_writer = reinterpret_cast<decltype(rich_writer)>(GetProcAddress(dll, "MiniDumpWriteDump"));
}
} // namespace crash354

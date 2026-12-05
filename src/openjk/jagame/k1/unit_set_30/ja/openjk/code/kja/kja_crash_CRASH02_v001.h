#pragma once
// CRASH02 v001 (Claude 2026-10-05): crash capture for the hidden JA. On 2026-10-04 23:58:32 JA died silently: no WER
// event, no dump, qconsole just stops (the Sith's Stasis on a blaster-wielding player). On the first unhandled
// exception this writes, beside jagamex86_64.dll:
//   kja_crash_<time>.txt: code, address, faulting module+offset, and a 32-frame unwound stack as module+offset;
//   kja_crash_<time>.dmp: a minidump (dbghelp loaded at runtime, no link dependency).
// Resolve jagame offsets with the linker map (build with LINK=/MAP). Include once, from kja_game.cpp only.
#include <windows.h>
#include <cstdio>
#include <ctime>

namespace kja_crash {

inline void module_of(DWORD64 addr, char* out, size_t n, DWORD64* off) {
    HMODULE m = nullptr; *off = addr;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCSTR>(addr), &m) && m) {
        char path[MAX_PATH] = {}; GetModuleFileNameA(m, path, MAX_PATH);
        const char* base = strrchr(path, '\\'); strncpy_s(out, n, base ? base + 1 : path, _TRUNCATE);
        *off = addr - reinterpret_cast<DWORD64>(m);
    } else strncpy_s(out, n, "?", _TRUNCATE);
}

inline LONG WINAPI filter(EXCEPTION_POINTERS* ep) {
    static volatile LONG once = 0;
    if (InterlockedExchange(&once, 1) || !ep || !ep->ExceptionRecord || !ep->ContextRecord) return EXCEPTION_CONTINUE_SEARCH;
    char dir[MAX_PATH] = {}; HMODULE self = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCSTR>(&filter), &self);
    GetModuleFileNameA(self, dir, MAX_PATH); if (char* s = strrchr(dir, '\\')) s[1] = 0;
    char stamp[32]; const time_t t = time(nullptr); tm lt{}; localtime_s(&lt, &t); strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", &lt);
    char txt[MAX_PATH], dmp[MAX_PATH];
    sprintf_s(txt, "%skja_crash_%s.txt", dir, stamp); sprintf_s(dmp, "%skja_crash_%s.dmp", dir, stamp);
    FILE* f = nullptr; fopen_s(&f, txt, "w");
    const EXCEPTION_RECORD* er = ep->ExceptionRecord; char mod[128]; DWORD64 off = 0;
    module_of(reinterpret_cast<DWORD64>(er->ExceptionAddress), mod, sizeof mod, &off);
    if (f) {
        fprintf(f, "CRASH02 code=0x%08lX addr=%p %s+0x%llX", er->ExceptionCode, er->ExceptionAddress, mod, off);
        if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2)
            fprintf(f, " %s 0x%llX", er->ExceptionInformation[0] ? "write" : "read", (unsigned long long)er->ExceptionInformation[1]);
        fprintf(f, "\nstack:\n");
        CONTEXT c = *ep->ContextRecord;
        for (int i = 0; i < 32 && c.Rip; ++i) {
            module_of(c.Rip, mod, sizeof mod, &off); fprintf(f, "  #%02d %s+0x%llX\n", i, mod, off);
            DWORD64 image = 0; PRUNTIME_FUNCTION fn = RtlLookupFunctionEntry(c.Rip, &image, nullptr);
            if (!fn) { // leaf: return address at [rsp]
                if (!c.Rsp || IsBadReadPtr(reinterpret_cast<void*>(c.Rsp), 8)) break;
                c.Rip = *reinterpret_cast<DWORD64*>(c.Rsp); c.Rsp += 8; continue;
            }
            void* handler = nullptr; DWORD64 frame = 0;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, image, c.Rip, fn, &c, &handler, &frame, nullptr);
        }
        fclose(f);
    }
    typedef BOOL (WINAPI *WriteDump)(HANDLE, DWORD, HANDLE, int, void*, void*, void*);
    if (HMODULE dh = LoadLibraryA("dbghelp.dll")) {
        if (auto write = reinterpret_cast<WriteDump>(GetProcAddress(dh, "MiniDumpWriteDump"))) {
            HANDLE h = CreateFileA(dmp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (h != INVALID_HANDLE_VALUE) {
#pragma pack(push, 4) // dbghelp declares MINIDUMP_EXCEPTION_INFORMATION under pack(4): pointer at offset 4
                struct Mei { DWORD tid; EXCEPTION_POINTERS* ep; BOOL client; };
#pragma pack(pop)
                Mei mei{GetCurrentThreadId(), ep, FALSE};
                write(GetCurrentProcess(), GetCurrentProcessId(), h, 0x00000040 /*IndirectlyReferencedMemory*/, &mei, nullptr, nullptr);
                CloseHandle(h);
            }
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

inline void install() { // cheap: re-assert every call in case the engine/SDL replaced the top-level filter
    LPTOP_LEVEL_EXCEPTION_FILTER prev = SetUnhandledExceptionFilter(filter); (void)prev;
}

} // namespace kja_crash

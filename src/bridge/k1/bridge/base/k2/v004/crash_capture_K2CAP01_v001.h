#pragma once
// Crash capture for the K2 host process (32-bit), as CRASH02 does for JA. UA2 lost K2 silently: no WER event, no dump,
// the bridge log just stops (0.6 s after Breath Control, spell 270). On the first unhandled exception this writes,
// beside kja-bridge-k2.dll in patches/: kja_k2_crash_<time>.txt: code, address, faulting module+offset, 32 EBP-chain
// frames as module+offset; kja_k2_crash_<time>.dmp: a minidump (dbghelp loaded at runtime). Install once from bridge
// initialize; the previous top-level filter is chained.
#include <windows.h>
#include <cstdio>
#include <ctime>

namespace kja_k2cap {

inline LPTOP_LEVEL_EXCEPTION_FILTER prev = nullptr; // chained: other patches' filters still run

inline void module_of(DWORD addr, char* out, size_t n, DWORD* off) {
    HMODULE m = nullptr;
    *off = addr;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCSTR>(static_cast<uintptr_t>(addr)), &m) &&
        m) {
        char path[MAX_PATH] = {};
        GetModuleFileNameA(m, path, MAX_PATH);
        const char* base = strrchr(path, '\\');
        strncpy_s(out, n, base ? base + 1 : path, _TRUNCATE);
        *off = addr - static_cast<DWORD>(reinterpret_cast<uintptr_t>(m));
    } else
        strncpy_s(out, n, "?", _TRUNCATE);
}

inline void capture(EXCEPTION_POINTERS* ep) {
    char dir[MAX_PATH] = {};
    HMODULE self = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCSTR>(&capture), &self);
    GetModuleFileNameA(self, dir, MAX_PATH);
    if (char* s = strrchr(dir, '\\')) s[1] = 0;
    char stamp[32];
    const time_t t = time(nullptr);
    tm lt{};
    localtime_s(&lt, &t);
    strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", &lt);
    char txt[MAX_PATH], dmp[MAX_PATH];
    sprintf_s(txt, "%skja_k2_crash_%s.txt", dir, stamp);
    sprintf_s(dmp, "%skja_k2_crash_%s.dmp", dir, stamp);
    const EXCEPTION_RECORD* er = ep->ExceptionRecord;
    char mod[128];
    DWORD off = 0;
    module_of(static_cast<DWORD>(reinterpret_cast<uintptr_t>(er->ExceptionAddress)), mod, sizeof mod, &off);
    FILE* f = nullptr;
    fopen_s(&f, txt, "w");
    if (f) {
        fprintf(f, "K2CAP01 code=0x%08lX addr=%p %s+0x%lX", er->ExceptionCode, er->ExceptionAddress, mod, off);
        if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2)
            fprintf(f, " %s 0x%lX", er->ExceptionInformation[0] ? "write" : "read",
                    static_cast<unsigned long>(er->ExceptionInformation[1]));
        const CONTEXT& c = *ep->ContextRecord;
        fprintf(
            f,
            "\neax=%08lX ebx=%08lX ecx=%08lX edx=%08lX esi=%08lX edi=%08lX ebp=%08lX esp=%08lX\nstack (ebp chain):\n",
            c.Eax, c.Ebx, c.Ecx, c.Edx, c.Esi, c.Edi, c.Ebp, c.Esp);
        DWORD ebp = c.Ebp;
        for (int i = 0; i < 32 && ebp; ++i) {
            if (IsBadReadPtr(reinterpret_cast<void*>(static_cast<uintptr_t>(ebp)), 8)) break;
            const DWORD ret = reinterpret_cast<const DWORD*>(static_cast<uintptr_t>(ebp))[1];
            const DWORD next = reinterpret_cast<const DWORD*>(static_cast<uintptr_t>(ebp))[0];
            module_of(ret, mod, sizeof mod, &off);
            fprintf(f, "  #%02d %08lX %s+0x%lX\n", i, ret, mod, off);
            if (next <= ebp) break;
            ebp = next;
        }
        fprintf(f, "raw stack words (return-address candidates):\n");
        const DWORD* sp = reinterpret_cast<const DWORD*>(static_cast<uintptr_t>(c.Esp));
        for (int i = 0, shown = 0; i < 256 && shown < 24; ++i) {
            if (IsBadReadPtr(sp + i, 4)) break;
            module_of(sp[i], mod, sizeof mod, &off);
            if (mod[0] != '?' && off > 0x1000) {
                fprintf(f, "  [esp+%03X] %08lX %s+0x%lX\n", i * 4, sp[i], mod, off);
                ++shown;
            }
        }
        fclose(f);
    }
    typedef BOOL(WINAPI * WriteDump)(HANDLE, DWORD, HANDLE, int, void*, void*, void*);
    if (HMODULE dh = LoadLibraryA("dbghelp.dll")) {
        if (auto write = reinterpret_cast<WriteDump>(GetProcAddress(dh, "MiniDumpWriteDump"))) {
            HANDLE h = CreateFileA(dmp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (h != INVALID_HANDLE_VALUE) {
#pragma pack(push, 4)
                struct Mei {
                    DWORD tid;
                    EXCEPTION_POINTERS* ep;
                    BOOL client;
                };
#pragma pack(pop)
                Mei mei{GetCurrentThreadId(), ep, FALSE};
                write(GetCurrentProcess(), GetCurrentProcessId(), h, 0x00000040, &mei, nullptr, nullptr);
                CloseHandle(h);
            }
        }
    }
}

inline LONG WINAPI filter(EXCEPTION_POINTERS* ep) {
    static volatile LONG captured = 0;
    static thread_local bool handling = false;
    if (handling || !ep || !ep->ExceptionRecord || !ep->ContextRecord) return EXCEPTION_CONTINUE_SEARCH;

    handling = true;
    __try {
        // Limit the diagnostic write to one. Each independent dispatch still chains.
        if (InterlockedCompareExchange(&captured, 1, 0) == 0) capture(ep);
        return prev ? prev(ep) : EXCEPTION_CONTINUE_SEARCH;
    } __finally {
        handling = false;
    }
}

inline void install() {
    static bool done = false;
    if (done) return;
    done = true;
    prev = SetUnhandledExceptionFilter(filter);
}

} // namespace kja_k2cap

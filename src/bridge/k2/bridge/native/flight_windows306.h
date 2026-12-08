//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <windows.h>
#include <memory>
#include <new>
#include <utility>

namespace kja::flight_win306 {
template <class Fn> inline Fn api(const wchar_t* module, const char* name) {
    const auto loaded = GetModuleHandleW(module);
    return loaded ? reinterpret_cast<Fn>(GetProcAddress(loaded, name)) : nullptr;
}

inline HWND ancestor(HWND window, UINT kind) {
    static const auto get = api<decltype(&::GetAncestor)>(L"user32.dll", "GetAncestor");
    return get ? get(window, kind) : nullptr;
}

// CRT data used by a Win32 thread is initialized lazily. The callable owns its captures until completion, independently
// of the host game thread.
template <class Work> DWORD WINAPI runWork(void* context) {
    std::unique_ptr<Work> job(static_cast<Work*>(context));
    (*job)();
    return 0;
}

template <class Work> void startWorker(Work work) {
    auto* job = new Work(std::move(work));
    const auto thread = CreateThread(nullptr, 0, &runWork<Work>, job, 0, nullptr);
    if (!thread) {
        delete job;
        throw std::bad_alloc();
    }
    CloseHandle(thread);
}
}

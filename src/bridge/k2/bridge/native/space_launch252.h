//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <windows.h>
#include <atomic>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace kja::space_window251 {
struct LaunchHandle {
    HANDLE value{};
    ~LaunchHandle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    bool valid() const { return value && value != INVALID_HANDLE_VALUE; }
    HANDLE release() { return std::exchange(value, nullptr); }
};

// The worker owns the result and handles until done is published. The host
// game thread alone opens the window session and takes/releases game input.
struct PendingLaunch {
    std::atomic<bool> done{false}, cancelled{false};
    HANDLE job{}, process{};
    DWORD pid{}, error{}, inheritedJob{};
    bool published{}, sealed{};
    const char* stage{"worker"};

    ~PendingLaunch()
    {
        if (job) CloseHandle(job);
        if (process) CloseHandle(process);
    }

    void fail(const char* at, DWORD code) { stage = at; error = code; }
};

template<class Product>
struct PendingProduct {
    std::atomic<bool> done{false};
    std::unique_ptr<Product> product;
    const char* stage{"product_worker"};

    template<class Check>
    static std::shared_ptr<PendingProduct> start(Check check) noexcept
    {
        try {
            auto pending = std::make_shared<PendingProduct>();
            ::kja::flight_win306::startWorker([pending, check = std::move(check)] {
                try { pending->product = check(pending->stage); }
                catch (...) { pending->stage = "product_worker_exception"; }
                pending->done.store(true, std::memory_order_release);
            });
            return pending;
        } catch (...) {
            return {};
        }
    }
};

inline DWORD publishNew(const std::filesystem::path& path, std::string_view bytes)
{
    LaunchHandle file{CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr)};
    if (!file.valid()) return GetLastError();
    DWORD written{};
    if (!WriteFile(file.value, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr))
        return GetLastError();
    if (written != bytes.size()) return ERROR_WRITE_FAULT;
    return FlushFileBuffers(file.value) ? ERROR_SUCCESS : GetLastError();
}

inline void spawn(PendingLaunch& state, const std::filesystem::path& executable,
                  std::wstring& command, const std::filesystem::path& logPath,
                  wchar_t* detachedDesktop = nullptr)
{
    const auto work = executable.parent_path();
    static const auto inJobQuery = flight_win306::api<decltype(&::IsProcessInJob)>(L"kernel32.dll", "IsProcessInJob");
    static const auto initAttributes = flight_win306::api<decltype(&::InitializeProcThreadAttributeList)>(L"kernel32.dll", "InitializeProcThreadAttributeList");
    static const auto updateAttributes = flight_win306::api<decltype(&::UpdateProcThreadAttribute)>(L"kernel32.dll", "UpdateProcThreadAttribute");
    static const auto freeAttributes = flight_win306::api<decltype(&::DeleteProcThreadAttributeList)>(L"kernel32.dll", "DeleteProcThreadAttributeList");
    if (!initAttributes || !updateAttributes || !freeAttributes || !inJobQuery)
        return state.fail("process_attributes_unavailable", ERROR_PROC_NOT_FOUND);
    BOOL inJob{};
    if (inJobQuery(GetCurrentProcess(), nullptr, &inJob)) state.inheritedJob = inJob ? 1 : 0;
    else state.inheritedJob = 2;

    LaunchHandle group{CreateJobObjectW(nullptr, nullptr)};
    if (!group.valid()) return state.fail("create_job", GetLastError());
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(group.value, JobObjectExtendedLimitInformation, &limits, sizeof(limits)))
        return state.fail("configure_job", GetLastError());

    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    LaunchHandle log{CreateFileW(logPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &inherit, CREATE_NEW, 0, nullptr)};
    if (!log.valid()) return state.fail("child_log", GetLastError());
    LaunchHandle input{CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ, &inherit, OPEN_EXISTING, 0, nullptr)};
    if (!input.valid()) return state.fail("child_stdin", GetLastError());
    SIZE_T bytes{};
    initAttributes(nullptr, 1, 0, &bytes);
    if (!bytes) return state.fail("attribute_size", GetLastError());
    const auto storage = HeapAlloc(GetProcessHeap(), 0, bytes);
    if (!storage) return state.fail("attribute_memory", ERROR_NOT_ENOUGH_MEMORY);
    struct Attributes {
        void* storage;
        LPPROC_THREAD_ATTRIBUTE_LIST list{};
        ~Attributes()
        {
            if (list) freeAttributes(list);
            HeapFree(GetProcessHeap(), 0, storage);
        }
    } attributes{storage};
    const auto list = static_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage);
    if (!initAttributes(list, 1, 0, &bytes))
        return state.fail("attribute_init", GetLastError());
    attributes.list = list;
    HANDLE handles[]{log.value, input.value};
    if (!updateAttributes(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles, sizeof(handles), nullptr, nullptr))
        return state.fail("attribute_handles", GetLastError());

    STARTUPINFOEXW start{};
    start.StartupInfo.cb = sizeof(start);
    start.StartupInfo.lpDesktop = detachedDesktop;
    start.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    start.StartupInfo.hStdError = start.StartupInfo.hStdOutput = log.value;
    start.StartupInfo.hStdInput = input.value;
    start.lpAttributeList = list;
    PROCESS_INFORMATION child{};
    if (state.cancelled.load(std::memory_order_acquire)) return state.fail("before_create", ERROR_CANCELLED);
    if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, TRUE,
                        CREATE_SUSPENDED | CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr,
                        work.c_str(), &start.StartupInfo, &child))
        return state.fail("create_process", GetLastError());

    LaunchHandle proc{child.hProcess}, thread{child.hThread};
    state.pid = child.dwProcessId;
    if (!AssignProcessToJobObject(group.value, proc.value)) {
        const auto error = GetLastError();
        TerminateProcess(proc.value, 2);
        WaitForSingleObject(proc.value, INFINITE); // Keep return pending until this unassigned child exits.
        return state.fail("assign_job", error);
    }
    // Transfer before testing cancellation. The collecting game thread always
    // retains a job handle until every assigned process has exited.
    state.job = group.release();
    state.process = proc.release();
    if (state.cancelled.load(std::memory_order_acquire)) return state.fail("before_resume", ERROR_CANCELLED);
    const auto suspendCount = ResumeThread(thread.value);
    if (suspendCount != 1)
        return state.fail("resume_thread", suspendCount == DWORD(-1) ? GetLastError() : ERROR_INVALID_STATE);
    state.stage = "resumed";
}

inline void runLaunch(PendingLaunch& state, const std::filesystem::path& requestPath,
                      std::string_view request, const std::filesystem::path& readyPath,
                      std::string_view seal, const std::filesystem::path& executable,
                      std::wstring& command, const std::filesystem::path& logPath,
                      wchar_t* detachedDesktop = nullptr)
{
    try {
        if (state.cancelled.load(std::memory_order_acquire)) state.fail("before_request", ERROR_CANCELLED);
        else if (const auto error = publishNew(requestPath, request)) state.fail("publish_request", error);
        else {
            state.published = true;
            if (const auto error = publishNew(readyPath, seal)) state.fail("publish_ready", error);
            else {
                state.sealed = true;
                spawn(state, executable, command, logPath, detachedDesktop);
            }
        }
    } catch (...) {
        state.fail("worker_exception", ERROR_UNHANDLED_EXCEPTION);
    }
    state.done.store(true, std::memory_order_release);
}
}

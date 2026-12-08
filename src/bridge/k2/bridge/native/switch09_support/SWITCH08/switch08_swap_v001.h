#pragma once
#include "../SWITCH06/switch06_win32_v001.h"
#include "../SWITCH06/switch06_bridge_api_v001.h"
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <utility>

namespace switch06::swap {
// Native EXP2 primitives. No game hooks, no automatic registration, no active capability assertion.
template <class T> struct Com {
    T* p = nullptr;
    ~Com() {
        if (p) p->Release();
    }
    Com() = default;
    Com(const Com&) = delete;
    Com& operator=(const Com&) = delete;
    Com(Com&& b) noexcept : p(b.p) { b.p = nullptr; }
    T** out() {
        if (p) {
            p->Release();
            p = nullptr;
        }
        return &p;
    }
};
struct Placement {
    RECT rect{};
    wchar_t monitor[CCHDEVICENAME]{};
    UINT dpi = 0;
    DPI_AWARENESS_CONTEXT awareness = nullptr;
};
struct DpiScope {
    DPI_AWARENESS_CONTEXT old = nullptr;
    DpiScope() { old = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); }
    ~DpiScope() {
        if (old) SetThreadDpiAwarenessContext(old);
    }
    explicit operator bool() const { return old != nullptr; }
};
inline bool owned(HWND h) {
    DWORD pid = 0;
    return h && GetWindowThreadProcessId(h, &pid) && pid == GetCurrentProcessId();
}
inline bool capture(HWND window, Placement& p) {
    if (!owned(window)) return false;
    DpiScope dpi;
    if (!dpi) return false;
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    auto m = MonitorFromWindow(window, MONITOR_DEFAULTTONULL);
    if (!m || !GetMonitorInfoW(m, &info) || !GetWindowRect(window, &p.rect)) return false;
    if (p.rect.right <= p.rect.left || p.rect.bottom <= p.rect.top) return false;
    p.awareness = GetWindowDpiAwarenessContext(window);
    p.dpi = GetDpiForWindow(window);
    wcscpy_s(p.monitor, info.szDevice);
    return p.awareness && p.dpi;
}
inline bool place_hidden(HWND window, const Placement& from) {
    if (!owned(window) || IsWindowVisible(window) || !from.dpi ||
        !AreDpiAwarenessContextsEqual(from.awareness, GetWindowDpiAwarenessContext(window)))
        return false;
    DpiScope dpi;
    if (!dpi) return false;
    auto m = MonitorFromRect(&from.rect, MONITOR_DEFAULTTONULL);
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (!m || !GetMonitorInfoW(m, &info) || wcscmp(info.szDevice, from.monitor)) return false;
    if (!SetWindowPos(window, nullptr, from.rect.left, from.rect.top, from.rect.right - from.rect.left,
                      from.rect.bottom - from.rect.top, SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER))
        return false;
    Placement actual;
    return capture(window, actual) && EqualRect(&actual.rect, &from.rect) && actual.dpi == from.dpi &&
           !wcscmp(actual.monitor, from.monitor);
}
inline bool show_owned(HWND window, const Placement& p, HGLRC expected, HDC dc) {
    if (GetWindowThreadProcessId(window, nullptr) != GetCurrentThreadId() || !expected || !dc ||
        wglGetCurrentContext() != expected || wglGetCurrentDC() != dc || !place_hidden(window, p))
        return false;
    ShowWindow(window, SW_SHOWNOACTIVATE);
    if (!SetForegroundWindow(window) || GetForegroundWindow() != window || !IsWindowVisible(window)) return false;
    Placement actual;
    return capture(window, actual) && EqualRect(&actual.rect, &p.rect) && actual.dpi == p.dpi;
}
// Mute only this process's existing WASAPI sessions on every active render endpoint. Pair with the E1 native submission
// fence before enumerating; never mute system/Steam/other-PID sessions.
class Audio {
    struct Entry {
        ISimpleAudioVolume* volume = nullptr;
        BOOL previous = FALSE;
    };
    std::vector<Entry> entries_;
    bool held_ = false;

public:
    Audio() = default;
    Audio(const Audio&) = delete;
    ~Audio() {
        for (auto& e : entries_)
            if (e.volume) e.volume->Release();
    } // never silently unmute on destructor/error
    bool mute(bool native_submission_fenced) {
        if (held_ || !native_submission_fenced) return false;
        Com<IMMDeviceEnumerator> devices;
        if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                                    __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(devices.out()))))
            return false;
        Com<IMMDeviceCollection> endpoints;
        if (FAILED(devices.p->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, endpoints.out()))) return false;
        UINT count = 0;
        if (FAILED(endpoints.p->GetCount(&count))) return false;
        for (UINT i = 0; i < count; ++i) {
            Com<IMMDevice> device;
            Com<IAudioSessionManager2> manager;
            Com<IAudioSessionEnumerator> sessions;
            if (FAILED(endpoints.p->Item(i, device.out())) ||
                FAILED(device.p->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                                          reinterpret_cast<void**>(manager.out()))) ||
                FAILED(manager.p->GetSessionEnumerator(sessions.out())))
                return false;
            int n = 0;
            if (FAILED(sessions.p->GetCount(&n))) return false;
            for (int j = 0; j < n; ++j) {
                Com<IAudioSessionControl> control;
                Com<IAudioSessionControl2> identity;
                if (FAILED(sessions.p->GetSession(j, control.out())) ||
                    FAILED(control.p->QueryInterface(__uuidof(IAudioSessionControl2),
                                                     reinterpret_cast<void**>(identity.out()))))
                    return false;
                DWORD pid = 0;
                if (FAILED(identity.p->GetProcessId(&pid))) return false;
                if (pid != GetCurrentProcessId()) continue;
                Entry e;
                if (FAILED(
                        control.p->QueryInterface(__uuidof(ISimpleAudioVolume), reinterpret_cast<void**>(&e.volume))))
                    return false;
                if (FAILED(e.volume->GetMute(&e.previous)) || FAILED(e.volume->SetMute(TRUE, nullptr))) {
                    e.volume->Release();
                    return false;
                }
                entries_.push_back(e);
            }
        }
        held_ = true;
        return true;
    }
    bool resume(HWND window, bool lease_committed) {
        if (!held_ || !lease_committed || !owned(window) || GetForegroundWindow() != window || !IsWindowVisible(window))
            return false;
        bool ok = true;
        for (auto& e : entries_) {
            BOOL actual = FALSE;
            if (FAILED(e.volume->SetMute(e.previous, nullptr)) || FAILED(e.volume->GetMute(&actual)) ||
                actual != e.previous)
                ok = false;
        }
        if (ok) {
            for (auto& e : entries_) e.volume->Release();
            entries_.clear();
            held_ = false;
        }
        return ok;
    }
    bool held() const { return held_; }
};
// A complete transition requires these actual owners; null/failed callbacks refuse BEFORE changing the source.
struct Owners {
    BridgePorts bridge{};
    bool (*submission_fence)(bool) = nullptr;
    bool (*release_input)() = nullptr;
    bool (*renderer_park)() = nullptr;
    bool (*renderer_activate)() = nullptr;
    bool (*pause_clock)() = nullptr;
    bool (*reset_clock)() = nullptr;
    bool (*release_ipc)() = nullptr;
    bool (*acquire_ipc)(std::uint64_t) = nullptr;
    bool (*peer_exit_handle_signaled)() = nullptr;
    bool complete() const {
        return bridge.sample && bridge.peer_absent && bridge.quiesce_peer && bridge.resume_peer &&
               bridge.select_own_tab && bridge.own_tab && submission_fence && release_input && renderer_park &&
               renderer_activate && pause_clock && reset_clock && release_ipc && acquire_ipc &&
               peer_exit_handle_signaled;
    }
};
enum class Result { ok, unbound, unsafe, needs_fence, recovery_required };
class Adapter {
    Owners owners_;
    Audio audio_;
    bool parked_ = false;

public:
    explicit Adapter(Owners owners) : owners_(owners) {}
    Result park(HWND window) {
        if (!owners_.complete()) return Result::unbound;
        if (!active_idle(owners_.bridge.sample()) || !owned(window) || GetForegroundWindow() != window)
            return Result::unsafe;
        if (!owners_.submission_fence(true)) return Result::recovery_required;
        if (!owners_.bridge.quiesce_peer() || !owners_.peer_exit_handle_signaled() || !owners_.bridge.peer_absent() ||
            !owners_.release_ipc() || !audio_.mute(true) || !owners_.release_input() || !owners_.renderer_park() ||
            !owners_.pause_clock())
            return Result::needs_fence;
        ShowWindow(window, SW_HIDE);
        if (IsWindowVisible(window) || GetForegroundWindow() == window) return Result::needs_fence;
        parked_ = true;
        return Result::ok;
    }
    Result activate(HWND window, const Placement& placement, HGLRC context, HDC dc, std::uint64_t generation,
                    bool source_fenced) {
        if (!owners_.complete()) return Result::unbound;
        if (!parked_ || !source_fenced || !hidden_idle(owners_.bridge.sample()) || !owners_.bridge.peer_absent())
            return Result::unsafe;
        if (!owners_.bridge.select_own_tab() || !owners_.bridge.own_tab() || !place_hidden(window, placement) ||
            !owners_.acquire_ipc(generation) || !owners_.bridge.resume_peer(generation) || !owners_.reset_clock() ||
            !owners_.renderer_activate() || !show_owned(window, placement, context, dc))
            return Result::needs_fence;
        if (!active_idle(owners_.bridge.sample()) || !audio_.resume(window, true) || !owners_.submission_fence(false))
            return Result::needs_fence;
        parked_ = false;
        return Result::ok;
    }
};
} // namespace switch06::swap

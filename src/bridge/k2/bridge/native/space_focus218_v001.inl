// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// Included in kja::space_return after HostPort.
inline HWND ownedWindow(const HostPort& host)
{
    const auto window = host.window ? host.window(host.context) : nullptr;
    DWORD pid{};
    return window && GetWindowThreadProcessId(window, &pid) && pid == GetCurrentProcessId()
        ? window : nullptr;
}

inline void serviceHostWindow(HWND window)
{
    // This can run on an active native script stack. Service sent Win32 window
    // messages, but leave posted input, paint, timers and quit to the game pump.
    if (window && GetWindowThreadProcessId(window, nullptr) == GetCurrentThreadId()) {
        MSG unused{};
        PeekMessageW(&unused, window, WM_NULL, WM_NULL, PM_NOREMOVE | PM_QS_SENDMESSAGE);
    }
}

inline void requestHostAttention(HWND window)
{
    if (window && GetForegroundWindow() != window) {
        FLASHWINFO attention{sizeof(attention), window, FLASHW_TRAY, 3, 0};
        FlashWindowEx(&attention);
    }
}

enum class RetryChoice { retry, cancel, owner_lost };

inline RetryChoice retryFlight(const HostPort& host, const wchar_t* text)
{
    const auto window = ownedWindow(host);
    if (!window || !host.releasedControls) return RetryChoice::owner_lost;
    // A held legacy story edge cannot unwind without advancing the stock
    // transition. Wait here for a user decision, outside the child deadline.
    // The player may switch to another application for as long as they need.
    while (ownedWindow(host) == window) {
        serviceHostWindow(window);
        if (GetForegroundWindow() == window && host.releasedControls(host.context)) {
            const auto choice = MessageBoxW(window, text, L"Campaign space flight", MB_RETRYCANCEL | MB_ICONWARNING);
            if (choice == IDRETRY) return RetryChoice::retry;
            if (choice == IDCANCEL) return RetryChoice::cancel;
            return RetryChoice::owner_lost;
        }
        Sleep(25);
    }
    return RetryChoice::owner_lost;
}

inline bool releaseHostSnapshot(const HostPort& host)
{
    auto window = ownedWindow(host);
    if (!window || !host.restoreSnapshot || GetWindowThreadProcessId(window, nullptr) != GetCurrentThreadId()) return false;
    serviceHostWindow(window);
    if (ownedWindow(host) != window) return false;
    // Try normal Windows activation only when there is no foreground. A live
    // external application's foreground stays with that application.
    if (!GetForegroundWindow()) SetForegroundWindow(window);
    const bool active = GetForegroundWindow() == window;
    if (active && GetWindowThreadProcessId(window, nullptr) == GetCurrentThreadId()) {
        static const auto focus = flight_win306::api<decltype(&::SetFocus)>(L"user32.dll", "SetFocus");
        if (!focus) return false;
        focus(window);
    }
    host.restoreSnapshot(host.context, active);
    if (!active) requestHostAttention(window);
    return true;
}

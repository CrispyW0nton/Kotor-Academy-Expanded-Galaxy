//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <windows.h>
#include "flight_windows306.h"
#include <cstdint>
#include <cstdio>
#include <string>

namespace kja::space_window251 {

struct Wire {
    LONG magic, sequence, child, size, focused;
};
static_assert(sizeof(Wire) == 20);
inline constexpr LONG magic = 0x3157534b;
inline PVOID volatile inputOwner{};

inline bool inputHeld() {
    return InterlockedCompareExchangePointer(&inputOwner, nullptr, nullptr) != nullptr;
}

enum class Pulse { waiting, live, failed };

class Session {
public:
    Session() = default;
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    ~Session() { close(); }

    bool open(HWND parent, const std::string& ticket) {
        if (window_ || !owned(parent) || GetWindowThreadProcessId(parent, nullptr) != GetCurrentThreadId())
            return false;
        const std::wstring name = L"Local\\KJA.SpaceWindow.v1." + std::wstring(ticket.begin(), ticket.end());
        mapping_ = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Wire), name.c_str());
        if (!mapping_) return false;
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            close();
            return false;
        }
        wire_ = static_cast<Wire*>(MapViewOfFile(mapping_, FILE_MAP_WRITE, 0, 0, sizeof(Wire)));
        if (!wire_) {
            close();
            return false;
        }
        InterlockedExchange(&wire_->magic, magic);
        const auto style = GetWindowLongW(parent, GWL_STYLE);
        window_ = parent;
        addedClip_ = !(style & WS_CLIPCHILDREN);
        if (addedClip_) SetWindowLongW(parent, GWL_STYLE, style | WS_CLIPCHILDREN);
        if (!(GetWindowLongW(parent, GWL_STYLE) & WS_CLIPCHILDREN)) {
            close();
            return false;
        }
        sequence_ = size_ = 0;
        since_ = last_ = GetTickCount64();
        return true;
    }

    Pulse poll(HWND current, DWORD childPid, bool eligible, ULONGLONG startup = 90000, ULONGLONG stale = 15000) {
        if (!wire_ || current != window_ || !owned(current) || !(GetWindowLongW(current, GWL_STYLE) & WS_CLIPCHILDREN))
            return Pulse::failed;
        const auto now = GetTickCount64();
        const auto seq = InterlockedCompareExchange(&wire_->sequence, 0, 0);
        const auto size = InterlockedCompareExchange(&wire_->size, 0, 0);
        if (seq != sequence_) {
            const auto token = static_cast<std::uint32_t>(InterlockedCompareExchange(&wire_->child, 0, 0));
            const auto child = reinterpret_cast<HWND>(static_cast<std::uintptr_t>(token));
            DWORD pid{};
            const bool belongs = token && GetWindowThreadProcessId(child, &pid) && pid == childPid &&
                                 flight_win306::ancestor(child, GA_PARENT) == current &&
                                 flight_win306::ancestor(child, GA_ROOT) == current &&
                                 (GetWindowLongW(child, GWL_STYLE) & (WS_CHILD | WS_POPUP)) == WS_CHILD &&
                                 !(GetWindowLongW(child, GWL_EXSTYLE) & WS_EX_APPWINDOW);
            if (!belongs || !size || seq < sequence_) return Pulse::failed;
            if (IsWindowVisible(child)) {
                if (size != size_) {
                    char line[180];
                    std::snprintf(line, sizeof(line),
                                  "SPACEWINDOW251 %s parent=%p child=%p seq=%ld size=%ux%u elapsed_ms=%llu\n",
                                  sequence_ ? "resize_present" : "first_present", current, child, seq,
                                  unsigned(size) >> 16, unsigned(size) & 0xffff, now - since_);
                    OutputDebugStringA(line);
                }
                sequence_ = seq;
                size_ = size;
                last_ = now;
            }
        }
        if (!sequence_) return now - since_ < startup ? Pulse::waiting : Pulse::failed;
        if (!eligible || IsIconic(current) || !IsWindowVisible(current)) last_ = now;
        return now - last_ < stale ? Pulse::live : Pulse::failed;
    }

    void close() {
        if (window_ && addedClip_ && owned(window_)) {
            const auto style = GetWindowLongW(window_, GWL_STYLE);
            SetWindowLongW(window_, GWL_STYLE, style & ~WS_CLIPCHILDREN);
        }
        window_ = nullptr;
        InterlockedCompareExchangePointer(&inputOwner, nullptr, this);
        addedClip_ = false;
        if (wire_) {
            UnmapViewOfFile(wire_);
            wire_ = nullptr;
        }
        if (mapping_) {
            CloseHandle(mapping_);
            mapping_ = nullptr;
        }
    }

    HWND window() const { return window_; }
    bool armInput() { return window_ && InterlockedCompareExchangePointer(&inputOwner, this, nullptr) == nullptr; }
    bool starting(HWND current) const {
        return current == window_ && owned(current) && GetTickCount64() - since_ < 90000;
    }
    bool presented() const { return sequence_ != 0; }
    LONG sequence() const { return sequence_; }
    LONG size() const { return size_; }
    LONG focused() const { return wire_ ? InterlockedCompareExchange(&wire_->focused, 0, 0) : 0; }
    static bool owned(HWND window) {
        DWORD pid{};
        return window && GetWindowThreadProcessId(window, &pid) && pid == GetCurrentProcessId() &&
               flight_win306::ancestor(window, GA_ROOT) == window;
    }

private:
    HWND window_{};
    HANDLE mapping_{};
    Wire* wire_{};
    bool addedClip_{};
    LONG sequence_{}, size_{};
    ULONGLONG since_{}, last_{};
};
}

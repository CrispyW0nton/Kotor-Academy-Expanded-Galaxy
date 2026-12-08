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
        failure_ = "window_owner";
        error_ = ERROR_INVALID_WINDOW_HANDLE;
        if (window_ || !owned(parent) || GetWindowThreadProcessId(parent, nullptr) != GetCurrentThreadId())
            return false;
        const std::wstring name = L"Local\\KJA.SpaceWindow.v1." + std::wstring(ticket.begin(), ticket.end());
        mapping_ = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Wire), name.c_str());
        if (!mapping_) return fail("create_mapping", GetLastError());
        if (GetLastError() == ERROR_ALREADY_EXISTS) return fail("duplicate_mapping", ERROR_ALREADY_EXISTS);
        wire_ = static_cast<Wire*>(MapViewOfFile(mapping_, FILE_MAP_WRITE, 0, 0, sizeof(Wire)));
        if (!wire_) return fail("map_view", GetLastError());
        InterlockedExchange(&wire_->magic, magic);
        const auto style = GetWindowLongW(parent, GWL_STYLE);
        window_ = parent;
        addedClip_ = !(style & WS_CLIPCHILDREN);
        if (addedClip_) SetWindowLongW(parent, GWL_STYLE, style | WS_CLIPCHILDREN);
        if (!(GetWindowLongW(parent, GWL_STYLE) & WS_CLIPCHILDREN)) return fail("clip_children", GetLastError());
        failure_ = "";
        error_ = 0;
        sequence_ = size_ = 0;
        since_ = last_ = GetTickCount64();
        return true;
    }

    Pulse poll(HWND current, DWORD childPid, bool eligible, ULONGLONG startup = 90000, ULONGLONG stale = 15000) {
        if (!wire_ || current != window_ || !owned(current) || !(GetWindowLongW(current, GWL_STYLE) & WS_CLIPCHILDREN))
            return badPulse("parent_lost");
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
            if (!belongs) return badPulse("foreign_child_window");
            if (!size || seq < sequence_) return badPulse("invalid_present");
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
        if (!sequence_) return now - since_ < startup ? Pulse::waiting : badPulse("first_present_timeout");
        if (!eligible || IsIconic(current) || !IsWindowVisible(current)) last_ = now;
        return now - last_ < stale ? Pulse::live : badPulse("present_stalled");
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

    const char* failure() const { return failure_; }
    DWORD error() const { return error_; }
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
    bool fail(const char* stage, DWORD error) {
        failure_ = stage;
        error_ = error;
        close();
        return false;
    }

    Pulse badPulse(const char* stage) {
        failure_ = stage;
        return Pulse::failed;
    }

    const char* failure_{""};
    DWORD error_{};
    HWND window_{};
    HANDLE mapping_{};
    Wire* wire_{};
    bool addedClip_{};
    LONG sequence_{}, size_{};
    ULONGLONG since_{}, last_{};
};
}

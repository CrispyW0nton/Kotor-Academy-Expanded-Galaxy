#pragma once
#include <windows.h>

namespace optionspair150 {
class GuardPreferences {
    wchar_t path_[MAX_PATH]{};
    DWORD owner_ = 0;
    int mode_ = 0;

    int read_profile(const wchar_t* path, const wchar_t* fallback) const {
        wchar_t value[8]{};
        if (GetPrivateProfileStringW(L"kja", L"manual_block01", fallback, value, 8, path) != 1) return -1;
        return value[0] == L'0' ? 0 : value[0] == L'1' ? 1 : -1;
    }

public:
    void configure(const wchar_t* path, DWORD owner, const wchar_t* writable = nullptr) {
        owner_ = 0;
        mode_ = 0;
        path_[0] = 0;
        if (!path || !*path || !owner || GetCurrentThreadId() != owner || (writable && !*writable) ||
            wcsncpy_s(path_, writable ? writable : path, _TRUNCATE) != 0)
            return;
        const int chosen = read_profile(path_, L"");
        mode_ = (chosen >= 0 ? chosen : read_profile(path, L"0")) == 1 ? 1 : 0;
        owner_ = owner;
    }

    int read() const { return owner_ && GetCurrentThreadId() == owner_ ? mode_ : -1; }

    bool write(int requested, bool qualified) {
        const int current = read();
        if (current < 0 || (requested != 0 && requested != 1) || (requested == 1 && !qualified)) return false;
        if (current == requested) return true;
        if (!WritePrivateProfileStringW(L"kja", L"manual_block01", requested ? L"1" : L"0", path_) ||
            read_profile(path_, L"") != requested)
            return false;
        mode_ = requested;
        return true;
    }
};
}

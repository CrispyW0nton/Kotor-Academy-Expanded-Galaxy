#pragma once
#include <windows.h>
#include <map>
#include <string>
#include <vector>

namespace kja_fp365 {
struct ProfileKeys {
    struct Less {
        bool operator()(const std::wstring& a, const std::wstring& b) const {
            return _wcsicmp(a.c_str(), b.c_str()) < 0;
        }
    };
    std::map<std::wstring, std::string, Less> rows;
    bool complete = false;
    WIN32_FILE_ATTRIBUTE_DATA stamp{};
    bool stamped = false;

    template <class Read> void sync(const wchar_t* ini, bool force, Read read) {
        WIN32_FILE_ATTRIBUTE_DATA current{};
        if (!GetFileAttributesExW(ini, GetFileExInfoStandard, &current)) {
            stamped = complete = false;
            rows.clear();
            return;
        }
        if (!force && stamped && current.nFileSizeLow == stamp.nFileSizeLow &&
            current.nFileSizeHigh == stamp.nFileSizeHigh &&
            !CompareFileTime(&current.ftLastWriteTime, &stamp.ftLastWriteTime) &&
            !CompareFileTime(&current.ftCreationTime, &stamp.ftCreationTime))
            return;
        load([&](wchar_t* buf, DWORD cap) { return GetPrivateProfileStringW(L"kja", nullptr, L"", buf, cap, ini); },
             read);
        stamp = current;
        stamped = true;
    }

    template <class Enumerate, class Read> void load(Enumerate list, Read read) {
        complete = false;
        rows.clear();
        std::vector<wchar_t> names(4096);
        for (;;) {
            DWORD used = list(names.data(), static_cast<DWORD>(names.size()));
            if (used < names.size() - 2) break;
            if (names.size() >= 1024 * 1024) return; // retain per-key API semantics on overflow
            names.resize(names.size() * 2);
        }
        for (const wchar_t* p = names.data(); *p; p += wcslen(p) + 1) {
            if (_wcsnicmp(p, L"fp_present_", 11)) continue;
            const auto size = wcslen(p);
            const wchar_t* tag = wcsrchr(p, L'@');
            const auto suffix = tag ? size_t(tag - p) : size;
            if (suffix < 2 || _wcsnicmp(p + suffix - 2, L"_w", 2)) continue;
            if (!rows.count(p)) rows.emplace(p, read(p));
        }
        complete = true;
    }
    template <class Read> std::string value(const wchar_t* key, Read read) const {
        if (!complete) return read(key);
        if (rows.empty()) return {};
        const auto i = rows.find(key);
        return i == rows.end() ? std::string{} : i->second;
    }
};
}

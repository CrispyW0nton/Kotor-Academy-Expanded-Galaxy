#pragma once
#include <cwchar>
namespace kja_profile_path {
// Relative INI values are relative to the bridge directory. Existing full paths remain valid.
inline bool resolve(wchar_t (&value)[MAX_PATH], const wchar_t* directory) {
    if (!value[0]) return false;
    if ((value[1] == L':' && (value[2] == L'\\' || value[2] == L'/')) ||
        (value[0] == L'\\' && value[1] == L'\\')) return true;
    wchar_t full[MAX_PATH]{};
    if (value[0] == L'\\' || value[0] == L'/' || value[1] == L':' ||
        _snwprintf_s(full, MAX_PATH, _TRUNCATE, L"%ls\\%ls", directory, value) < 0) {
        value[0] = 0;
        return false;
    }
    wcscpy_s(value, full);
    return true;
}
}

#pragma once

#include "space_options_SBOPTION01_v001.h"
#include <windows.h>
#include <cwchar>
#include "FLIGHTHOST306_PINS.h"

namespace sboption01 {

enum class Preference { battles, encounters };

inline wchar_t ini_path[MAX_PATH]{}, legacy_ini_path[MAX_PATH]{};
inline DWORD owner_thread = 0;
inline bool publishedFlightBound = false;
inline bool (*live_mode)() = nullptr;
inline bool stored_bit(const wchar_t* name, const wchar_t* fallback)
{
    wchar_t value[8]{};
    if (GetPrivateProfileStringW(L"kja", name, L"", value, 8, ini_path) == 0)
        return GetPrivateProfileStringW(L"kja", name, fallback, value, 8, legacy_ini_path) == 1 &&
            value[0] == L'1';
    return value[0] == L'1' && value[1] == 0;
}

inline bool write_bit(const wchar_t* name, bool enabled)
{
    const wchar_t* value = enabled ? L"1" : L"0";
    if (!WritePrivateProfileStringW(L"kja", name, value, ini_path)) return false;
    wchar_t stored[8]{};
    return GetPrivateProfileStringW(L"kja", name, L"", stored, 8, ini_path) == 1 &&
        stored[0] == value[0];
}

inline void configure(const wchar_t* path, DWORD thread, const wchar_t* writable = nullptr)
{
    owner_thread = 0;
    publishedFlightBound = false;
    ini_path[0] = legacy_ini_path[0] = 0;
    if (!writable) writable = path;
    if (path && *path && writable && *writable &&
        std::wcslen(path) < MAX_PATH && std::wcslen(writable) < MAX_PATH) {
        wcscpy_s(legacy_ini_path, MAX_PATH, path);
        wcscpy_s(ini_path, MAX_PATH, writable);
        owner_thread = thread;
        publishedFlightBound = kja::flight_pins306::allBound();
    }
}

inline bool available()
{
    return owner_thread && GetCurrentThreadId() == owner_thread && *ini_path;
}

inline const wchar_t* key(Preference preference)
{
    return preference == Preference::battles ? L"space_battles" : L"travel_encounters";
}

inline Options preferences()
{
    if (!available()) return {};
    return {stored_bit(key(Preference::battles), L"1"),
            stored_bit(key(Preference::encounters), L"1")};
}

inline bool jka_selected()
{
    return available() && live_mode && live_mode();
}

// Admission callers use this snapshot. The menu always reads the raw preferences.
inline Options current() { return publishedFlightBound && jka_selected() ? preferences() : Options{}; }
inline bool kja_space_battles_enabled() { return current().kja_space_battles_enabled(); }
inline bool kja_space_encounters_enabled() { return current().kja_space_encounters_enabled(); }

inline bool toggle(Preference preference)
{
    if (!available()) return false;
    const auto options = preferences();
    if (preference == Preference::encounters && !options.battles) return false;
    const bool before = preference == Preference::battles ? options.battles : options.random;
    return write_bit(key(preference), !before);
}

// Use after the peer's +exec commands and before +devmap. Every character
// derives from the admitted snapshot, with no dependence on combat mode.
inline void witness_value(Options options, wchar_t (&value)[2])
{
    value[0] = static_cast<wchar_t>(options.wire());
    value[1] = 0;
}

} // namespace sboption01

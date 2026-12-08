#pragma once
#include <windows.h>
namespace kja_combat02 {
struct Flags {
    bool k2_deflection_only = true, ranged_reactions = true, input_release = true, body_impact_audio = true;
};
inline Flags read_config(const wchar_t* p) {
    return {GetPrivateProfileIntW(L"kja", L"combat02_k2_deflection_only", 1, p) == 1,
            GetPrivateProfileIntW(L"kja", L"combat02_ranged_reactions", 1, p) == 1,
            GetPrivateProfileIntW(L"kja", L"combat02_input_release", 1, p) == 1,
            GetPrivateProfileIntW(L"kja", L"combat02_body_impact_audio", 1, p) == 1};
}
inline Flags read_config(const char* p) {
    return {GetPrivateProfileIntA("kja", "combat02_k2_deflection_only", 1, p) == 1,
            GetPrivateProfileIntA("kja", "combat02_ranged_reactions", 1, p) == 1,
            GetPrivateProfileIntA("kja", "combat02_input_release", 1, p) == 1,
            GetPrivateProfileIntA("kja", "combat02_body_impact_audio", 1, p) == 1};
}
}

#pragma once
#include <windows.h>
namespace kja_combat01 {
struct Flags {
    bool k2_deflection_only = false, impact_audio_owner = false;
};
// Deliberately narrow numeric 0/1 contract, matching existing [kja] switches. The caller supplies root
// patch_config.toml, not patches/kja_bridge.ini. Reading only two profile keys does not rewrite or reinterpret renderer
// data.
inline Flags read_config(const wchar_t* patch_config) {
    return {GetPrivateProfileIntW(L"kja", L"combat01_k2_deflection_only", 0, patch_config) == 1,
            GetPrivateProfileIntW(L"kja", L"combat01_impact_audio_owner", 0, patch_config) == 1};
}
}

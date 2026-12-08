#pragma once
#include <cstring>

namespace hkcombat187 {
constexpr unsigned appearance = 22401;
constexpr char model[] = "p_hk50_uc182";
inline bool encounter(const char* module, const char* tag) {
    return (!_stricmp(module, "261tel") && !_stricmp(tag, "HK501")) ||
           (!_stricmp(module, "261tel") && !_stricmp(tag, "HK502")) ||
           (!_stricmp(module, "261tel") && !_stricmp(tag, "HK503")) ||
           (!_stricmp(module, "kja_foundry") && !_stricmp(tag, "HK501")) ||
           (!_stricmp(module, "kja_foundry") && !_stricmp(tag, "tm01_hk50"));
}
inline bool selected(unsigned row, const char* body, const char* module, const char* tag) {
    return row == appearance && !_stricmp(body, model) && encounter(module, tag);
}
}

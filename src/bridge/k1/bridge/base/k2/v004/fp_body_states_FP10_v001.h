#pragma once
namespace kja_fp10_body {
inline bool flourish_wield(int wield, bool qualified_unarmed) {
    return (wield >= 2 && wield <= 7) || wield == 9 || (wield == 1 && qualified_unarmed);
}
}

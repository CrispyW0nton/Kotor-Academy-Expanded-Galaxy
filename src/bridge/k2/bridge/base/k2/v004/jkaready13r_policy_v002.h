#pragma once
//  JKAREADY13R: preparation is never permission to take control. GPL-2.0-only.
#include <cstdint>
#include <cstring>
namespace kja_ready13r {
enum Stage : uint32_t { cancelled = 0, announced = 1, loading = 2 };
enum State : uint32_t { idle = 0, verified = 1, queued = 2, resident = 3, refused = 4, consumed = 5 };
inline bool quiet_area_note(bool enabled, bool scene, bool ready, bool arming) {
    return enabled && !scene && ready && !arming;
}
inline bool can_load(bool wanted, bool native_loading, bool ja_active, bool k2_owner) {
    return wanted && native_loading && !ja_active && k2_owner;
}
// Exact module resref only: no paths, extensions, aliases, truncation or commands.
inline bool module_name(const char* p, uint32_t n, char (&out)[32]) {
    if (!p || !n || n > 16) return false;
    for (uint32_t i = 0; i < n; ++i) {
        unsigned char c = p[i];
        if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c + 32);
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
        out[i] = char(c);
    }
    out[n] = 0;
    return true;
}
}

#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cmath>
namespace kja_pose {
struct Cache;
}
namespace kja_dlgpose13s {
inline bool enabled = true;
inline bool native_control = false;
inline void (*restored)(uint32_t, unsigned) = nullptr;
inline double now_s = 0.;
inline float blend_s = .080f;
inline void (*capture)(const kja_pose::Cache&, uint32_t, unsigned, const char*) = nullptr;
// Each native controller owns a whole channel (quaternion, position, scale), rather than the whole PartTRS. Preserve a
// later native channel; retire ours.
template <class T> T restore_channels(const T& cur, const T& written, const T& saved) {
    T out = cur;
    if (!std::memcmp(cur.q, written.q, sizeof(cur.q))) std::memcpy(out.q, saved.q, sizeof(out.q));
    if (!std::memcmp(cur.p, written.p, sizeof(cur.p))) std::memcpy(out.p, saved.p, sizeof(out.p));
    if (!std::memcmp(&cur.scale, &written.scale, sizeof(cur.scale))) out.scale = saved.scale;
    return out;
}
template <class T> void observe_channels(T& saved, const T& cur, const T& written) {
    if (std::memcmp(cur.q, written.q, sizeof(cur.q))) std::memcpy(saved.q, cur.q, sizeof(saved.q));
    if (std::memcmp(cur.p, written.p, sizeof(cur.p))) std::memcpy(saved.p, cur.p, sizeof(saved.p));
    if (std::memcmp(&cur.scale, &written.scale, sizeof(cur.scale))) saved.scale = cur.scale;
}
inline float share(double elapsed) {
    if (!std::isfinite(elapsed) || elapsed <= 0.) return 0.f;
    return std::clamp(float(elapsed) / blend_s, 0.f, 1.f);
}
// Counterrotate gaze/neck branches, but let clothing, armour and rigid chest attachments inherit the posed chest. No
// mesh weights or bind pose change.
inline char lower(char c) {
    return c >= 'A' && c <= 'Z' ? char(c + 32) : c;
}
inline bool equal(const char* a, const char* b) {
    for (; *a && *b; ++a, ++b)
        if (lower(*a) != lower(*b)) return false;
    return *a == *b;
}
inline bool gaze_branch(const char* n) {
    return equal(n, "headhook") || equal(n, "necklwr_g") || equal(n, "neck_g") || equal(n, "hturn_g") ||
           equal(n, "head_g");
}
}

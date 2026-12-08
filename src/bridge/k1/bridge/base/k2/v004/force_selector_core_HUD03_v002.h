#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace kja_hud03 {
struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
};
inline bool valid(Rect r) {
    return r.w > 0 && r.h > 0 && r.w <= 16384 && r.h <= 16384 && r.x >= -16384 && r.x <= 16384 && r.y >= -16384 &&
           r.y <= 16384;
}
inline bool contains(Rect a, Rect b) {
    return valid(a) && valid(b) && b.x >= a.x && b.y >= a.y && b.x + b.w <= a.x + a.w && b.y + b.h <= a.y + a.h;
}
inline bool overlaps(Rect a, Rect b) {
    return valid(a) && valid(b) && a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}
inline Rect unite(Rect a, Rect b) {
    if (!valid(a)) return b;
    if (!valid(b)) return a;
    int x = std::min(a.x, b.x), y = std::min(a.y, b.y);
    return {x, y, std::max(a.x + a.w, b.x + b.w) - x, std::max(a.y + a.h, b.y + b.h) - y};
}
struct Layout {
    bool shown = false;
    Rect bounds, clip, slot[3], arrow[2], caption, refusal;
    int pitch = 0;
};
// Coordinates are local to the current main HUD viewport. Keep the native slot size/aspect, arrow size, and font;
// refuse a gap too small for those controls.
inline Layout layout(int width, int height, Rect queue, Rect portraits, Rect donor, Rect up, Rect down, int line) {
    Layout l;
    Rect screen{0, 0, width, height};
    if (width < 320 || height < 240 || width > 16384 || height > 16384 || !contains(screen, queue) ||
        !contains(screen, portraits) || !valid(donor) || !valid(up) || !valid(down) || line < 8 || line > 128)
        return l;
    int gap = std::max(2, int(std::lround(height / 270.f))), pad = 2 * gap;
    int aw = std::max(up.w, down.w), ah = std::max(up.h, down.h), left = queue.x + queue.w + pad,
        right = portraits.x - pad;
    l.pitch = donor.w + gap;
    const int slots = 3 * donor.w + 2 * gap;
    const int w = std::max(slots + 2 * aw + 4 * gap, int(std::lround(240.f * height / 1080.f)));
    const int top_h = std::max(donor.h, ah), h = top_h + 3 * line + 2 * gap;
    if (right - left < w || h + 2 * pad > height) return l;
    const int cx = right - w / 2, y = height - pad - h;
    l.bounds = {right - w, y, w, h};
    l.clip = {cx - slots / 2, y + (top_h - donor.h) / 2, slots, donor.h};
    for (int i = 0; i < 3; ++i) l.slot[i] = {l.clip.x + i * l.pitch, l.clip.y, donor.w, donor.h};
    l.arrow[0] = {l.clip.x - gap - up.w, y + (top_h - up.h) / 2, up.w, up.h};
    l.arrow[1] = {l.clip.x + slots + gap, y + (top_h - down.h) / 2, down.w, down.h};
    l.caption = {l.bounds.x, y + top_h + gap, w, 2 * line};
    l.refusal = {l.bounds.x, l.caption.y + l.caption.h + gap, w, line};
    l.shown = contains(screen, l.bounds) && !overlaps(l.bounds, queue) && !overlaps(l.bounds, portraits);
    return l;
}
struct Visibility {
    bool enabled = true, live = false, fresh = false, foreground = false, paused = false, menu = false,
         dialogue = false, known = false, fault = false;
};
inline bool visible(const Visibility& v) {
    return v.enabled && v.live && v.fresh && v.foreground && !v.paused && !v.menu && !v.dialogue && v.known && !v.fault;
}
// Inline CResRef storage is 16 bytes, not a pointer/CExoString. Preserve a mod's legal 16-character name;
// blank/****/NULL gets the native generic Force icon.
struct ResRef {
    char data[16]{};
};
inline bool valid_icon(const ResRef& r) {
    if (!r.data[0]) return false;
    if (!std::memcmp(r.data, "****", 4)) return false;
    if ((r.data[0] == 'n' || r.data[0] == 'N') && (r.data[1] == 'u' || r.data[1] == 'U') &&
        (r.data[2] == 'l' || r.data[2] == 'L') && (r.data[3] == 'l' || r.data[3] == 'L') && !r.data[4])
        return false;
    // Resource references are names, never filesystem paths.
    for (char c : r.data) {
        if (!c) break;
        if (c == '/' || c == '\\' || c == ':' || static_cast<unsigned char>(c) < 32) return false;
    }
    return true;
}
inline ResRef icon(const ResRef& loaded) {
    if (valid_icon(loaded)) return loaded;
    ResRef r{};
    std::memcpy(r.data, "i_powerm", 8);
    return r;
}
// Resolution ordering is deliberately delegated: read loaded row, choose its ResRef (generic only for an invalid cell),
// bind through the native GUI loader.
template <class Read, class Bind> inline void resolve_icon(uint32_t id, Read read, Bind bind) {
    ResRef r{};
    read(id, r);
    bind(icon(r));
}
inline int wrapped(int64_t i, int n) {
    if (n <= 0) return -1;
    return int((i % n + n) % n);
}
struct Motion {
    uint64_t at = 0;
    float offset = 0;
    uint32_t serial = 0, epoch = 0;
    bool ready = false;
    int64_t position = 0;
    void observe_position(uint32_t context, uint32_t event, int64_t total, bool show, uint64_t now, unsigned step_ms) {
        const bool reset = !show || !ready || context != epoch;
        int delta = reset ? 0 : int(std::clamp<int64_t>(total - position, -128, 128));
        observe(context, event, delta, show, now, step_ms);
        position = total;
    }
    float value(uint64_t now, unsigned step_ms) const {
        if (!ready || now < at || !step_ms) return 0;
        float travel = float(now - at) / float(step_ms);
        return offset > 0 ? std::max(0.f, offset - travel) : std::min(0.f, offset + travel);
    }
    void observe(uint32_t context, uint32_t event, int steps, bool show, uint64_t now, unsigned step_ms) {
        if (!show || !ready || context != epoch) {
            ready = show;
            epoch = context;
            serial = event;
            offset = 0;
            at = now;
            return;
        }
        if (event != serial) {
            offset = value(now, step_ms) + float(std::clamp(steps, -128, 128));
            at = now;
            serial = event;
        }
    }
};
// Exact two-phase 100 ms native quickslot activation envelope (00741780/7D0).
inline float pulse(uint64_t now, uint64_t cast_at) {
    if (!cast_at || now < cast_at || now - cast_at >= 200) return 1.f;
    float t = float(now - cast_at) / 100.f;
    return t < 1.f ? 1.f - t : t - 1.f;
}
inline int wheel_steps(bool active, int remainder, uint32_t before, uint32_t total) {
    const int32_t delta = int32_t(total - before);
    return !active || delta > 120 * 128 || delta < -120 * 128 ? 0 : (remainder + delta) / 120;
}
} // namespace kja_hud03

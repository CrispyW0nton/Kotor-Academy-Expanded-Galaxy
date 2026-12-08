#pragma once
#include <cstdint>
#include <cwchar>
#include <algorithm>
namespace kja_gui03 {
inline constexpr char title[] = "Live Combat";
inline constexpr char description[] =
    "Play combat in real time with Jedi Academy movement and combat. Hits and misses still use KOTOR's dice.";
inline bool parse(const wchar_t* value) {
    return !value || wcscmp(value, L"0") != 0;
}
// Preference is distinct from transient ownership (menus, pending landing, stale peer). Only user changes persist. A
// fault cannot cause an every-frame retry.
struct Preference {
    bool live = true, armed = true;
    uint32_t epoch = 0;
    void changed(bool value) {
        live = value;
        armed = true;
    }
    void world(uint32_t value) {
        if (value != epoch) {
            epoch = value;
            armed = true;
        }
    }
    bool activate(bool requested, bool pending, bool ready) {
        if (!live || pending || !ready || !armed) return false;
        armed = false;
        return !requested;
    }
};
struct Rect {
    int x, y, w, h;
};
inline bool valid(Rect r) {
    return r.w > 0 && r.h > 0 && r.w <= 16384 && r.h <= 16384 && r.x >= -16384 && r.y >= -16384 && r.x <= 16384 &&
           r.y <= 16384;
}
inline bool contains(Rect a, Rect b) {
    return valid(a) && valid(b) && b.x >= a.x && b.y >= a.y && b.x + b.w <= a.x + a.w && b.y + b.h <= a.y + a.h;
}
inline bool overlaps(Rect a, Rect b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}
// Preserve row dimensions/fonts and mod ordering. Consume gaps only. No scaling of fonts, guessing at resolution, or
// movement of right/bottom controls.
inline bool layout(Rect panel, Rect box, const Rect (&old)[7], Rect added, Rect (&rows)[8]) {
    if (!contains(panel, box) || !valid(added)) return false;
    int height = added.h;
    for (int i = 0; i < 7; ++i) {
        if (!contains(box, old[i])) return false;
        height += old[i].h;
        rows[i] = old[i];
        if (i && old[i].y < old[i - 1].y + old[i - 1].h) return false;
    }
    if (height > box.h) return false;
    const int gap = std::min(4, (box.h - height) / 9);
    int y = box.y + (box.h - height - gap * 7) / 2;
    for (int i = 0; i < 8; ++i) {
        if (i == 7) rows[i] = added;
        rows[i].y = y;
        y += rows[i].h + gap;
        if (!contains(box, rows[i])) return false;
    }
    return true;
}
}

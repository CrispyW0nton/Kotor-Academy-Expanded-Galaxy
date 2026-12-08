#pragma once
#include "settings_GUI03_v001.h"
// Pure layout/state model shared by the retail adapter and CPU proof.
namespace kja_optmenu13p {
using kja_gui03::Rect;
using kja_gui03::valid;
using kja_gui03::contains;
using kja_gui03::overlaps;
constexpr int slots = 7, max_native = 112, made_count = 11;
enum Control { entry = 0, heading = 1, first_row = 2, previous = 9, next = 10 };
struct Layout {
    Rect entry{}, heading{}, rows[slots]{}, previous{}, next{}, body{}, description{};
};
// Native controls are immutable. Inactive page controls keep their rectangles and leave BOTH the render and hit-test
// set (retail flags +0x48, bit 1). No new control is ever displayed on top of a visible native control.
inline const char* layout(Rect panel, Rect viewport, const Rect* native, int count, Rect back, Rect defaults,
                          Rect footer_bar, Rect title, Rect box, Rect description, const Rect (&row)[slots], Rect mouse,
                          Rect keys, Layout& out) {
    if (count < 19 || count > max_native) return "native-count";
    if (!contains(viewport, panel)) return "panel-viewport";
    const Rect local{0, 0, panel.w, panel.h};
    for (Rect r : {back, defaults, footer_bar, title, box, description, mouse, keys})
        if (!contains(local, r)) return "native-extent";
    if (back.y != defaults.y || back.h != defaults.h) return "footer-baseline";
    // A native-sized button AFTER Default, at the same native baseline. Avoid the native BAR3 separator, which crosses
    // the top three pixels of the stock footer buttons. Keep the new button inside their footer band. The stock 800x600
    // GUI resolves this to 335,519,120,25.
    const int gap = std::max(4, defaults.x - (back.x + back.w));
    const int top = std::max(back.y, footer_bar.y + footer_bar.h);
    out.entry = {defaults.x + defaults.w + gap, top, back.w, back.y + back.h - top};
    if (out.entry.h * 4 < back.h * 3) return "footer-space";
    if (!contains(local, out.entry)) return "entry-panel";
    for (int i = 0; i < count; ++i) {
        if (!valid(native[i])) return "native-invalid";
        if (overlaps(native[i], out.entry)) return "entry-native-overlap";
    }
    out.heading = title;
    out.body = box;
    out.description = description;
    out.previous = mouse;
    out.next = keys;
    for (int i = 0; i < slots; ++i) {
        if (!contains(box, row[i]) || overlaps(row[i], description)) return "row-body";
        if (i && row[i].y < row[i - 1].y + row[i - 1].h) return "row-order";
        out.rows[i] = row[i];
    }
    for (Rect r : {title, mouse, keys, out.entry}) {
        if (overlaps(r, description)) return "page-description-overlap";
        for (Rect rr : row)
            if (overlaps(r, rr)) return "page-row-overlap";
    }
    if (overlaps(mouse, keys) || overlaps(mouse, out.entry) || overlaps(keys, out.entry) || overlaps(back, out.entry))
        return "page-footer-overlap";
    return nullptr;
}
inline int page_count(int count) {
    return count > 0 ? (count + slots - 1) / slots : 1;
}
inline int page_start(int current, int delta, int count) {
    const int pages = page_count(count);
    int page = current / slots + delta;
    if (page < 0) page = 0;
    if (page >= pages) page = pages - 1;
    return page * slots;
}
constexpr bool activation_event(int event) {
    return event == 0x27 || event == 0x2d;
}
enum class BlockingChange { unavailable, refused, saved };
struct BlockingControl {
    int (*read_mode)() = nullptr;
    bool (*write_mode)(int) = nullptr;
    const char* (*key_name)() = nullptr;
    bool (*qualified)() = nullptr;

    bool available() const { return qualified && qualified(); }

    int current() const {
        const int mode = read_mode ? read_mode() : -1;
        return mode == 0 || mode == 1 ? mode : -1;
    }

    BlockingChange cycle() const {
        const int before = current();
        if (before < 0 || !write_mode) return BlockingChange::unavailable;
        const int requested = 1 - before;
        if (requested == 1 && !available()) return BlockingChange::unavailable;
        return write_mode(requested) && current() == requested ? BlockingChange::saved : BlockingChange::refused;
    }
};
struct FocusOrder {
    int controls[made_count]{};
    int count = 0;
};
constexpr FocusOrder page_focus_order(int start, int count) {
    FocusOrder order;
    for (int i = 0; i < slots && start + i < count; ++i) order.controls[order.count++] = first_row + i;
    if (start > 0) order.controls[order.count++] = previous;
    if (start + slots < count) order.controls[order.count++] = next;
    order.controls[order.count++] = entry;
    return order;
}
inline int camera_next(int cm) {
    constexpr int values[] = {260, 320, 350, 400, 460};
    for (int v : values)
        if (v > cm) return v;
    return values[0];
}
}

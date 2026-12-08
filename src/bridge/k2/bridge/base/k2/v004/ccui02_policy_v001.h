#pragma once
#include <algorithm>
#include <string>
#include "species_descriptions_SWTORCC01_v004.h"
namespace kja_ccui02 {
inline std::string description(const std::string& key, const std::string& label, bool wholebody) {
    std::string text = label + "\n" + kja_species::description(key.c_str());
    if (wholebody) {
        text += "\nFixed look. No head, hair or outfit swaps.";
        // Several species descriptions already contain the complete equipment restrictions. Preserve that text and
        // avoid repeating it in the box.
        if (text.find("Whole-body equipment:") == std::string::npos)
            text += " Gear: belts, implants and energy shields.";
        text += " Weapons allowed.";
    }
    return text;
}
// Retain saved-row identity and assets, but never offer the low-detail combined Twi'lek bodies in the creator.
// Head-based twilek_m/twilek_f remain available.
inline bool creator_route(int row) {
    return row != 18587 && row != 18588;
}
struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
};
inline bool overlap(Rect a, Rect b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}
struct Layout {
    Rect name, klass, text, box, view;
    bool valid = false, right_column = false;
};
inline Layout layout(Rect box, Rect name, Rect klass, Rect stats, Rect view, int wrapped_height) {
    Layout o;
    o.box = box;
    o.name = name;
    o.klass = klass;
    o.view = view;
    const int right = std::min(box.x + box.w - 8, stats.x - 8), left = box.x + 10;
    o.name.w = std::min(name.w, right - name.x);
    o.klass.w = std::min(klass.w, right - klass.x);
    o.text = {left, std::max(name.y + name.h, klass.y + klass.h) + 4, right - left, wrapped_height};
    if (right - klass.x >= 500) {
        o.right_column = true;
        o.klass.w = 190;
        o.text = {klass.x + 200, std::max(box.y + 8, name.y + name.h + 4), right - (klass.x + 200), wrapped_height};
    }
    const int bottom = std::max(box.y + box.h, o.text.y + wrapped_height + 8);
    o.box.h = bottom - box.y;
    if (bottom + 8 > view.y) {
        o.view.y = bottom + 8;
        o.view.h = view.y + view.h - o.view.y;
    }
    o.valid = o.text.w >= 120 && wrapped_height > 0 && o.name.w > 0 && o.klass.w > 0 && o.view.h >= 48 &&
              !overlap(o.text, o.name) && !overlap(o.text, o.klass) && !overlap(o.text, stats) &&
              !overlap(o.text, o.view);
    return o;
}
// Same request as retail RefreshPortraitPreview 00918420: body FF, animation vtable slot +0x18, pause1, speed 1, flags
// 2, start time 0.
template <class Request> inline bool request_idle(bool combined, bool ready, Request request) {
    return !combined || (ready && request("pause1", 1.0f, 2u, 0.0f));
}
}

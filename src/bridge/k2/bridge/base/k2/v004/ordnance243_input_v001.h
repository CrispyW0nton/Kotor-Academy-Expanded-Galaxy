#pragma once

#include <algorithm>
#include <cstdint>

namespace quick_ordnance {
enum class Phase { blocked, ready, pressed, aiming, flame, selector };
enum class Event { none, open_selector, keep_selection, cancel, show_aim, quick_fire, aimed_fire, release_flame };

// Adapted from inputs/coordinator/gesture.h. Feed each buffered physical edge in order, then allow a presentation tick
// while G remains down.
struct Gesture {
    Phase phase = Phase::blocked;
    std::uint64_t pressed_at = 0;
    bool last_g = false;
    void beginFlame() {
        if (phase == Phase::pressed || phase == Phase::aiming) phase = Phase::flame;
    }
    void reset() {
        phase = Phase::blocked;
        pressed_at = 0;
        last_g = false;
    }

    Event sample(bool admitted, bool g, bool alt, bool escape, std::uint64_t now, std::uint32_t aim_delay_ms) {
        const bool pressed = g && !last_g;
        last_g = g;
        if (!admitted || escape) {
            const bool pending =
                phase == Phase::pressed || phase == Phase::aiming || phase == Phase::flame || phase == Phase::selector;
            phase = Phase::blocked;
            return pending ? Event::cancel : Event::none;
        }
        if (phase == Phase::blocked) {
            if (!g) phase = Phase::ready;
            return Event::none;
        }
        if (phase == Phase::selector) {
            if (g && alt) return Event::none;
            phase = g ? Phase::blocked : Phase::ready;
            return Event::keep_selection;
        }
        if (g && alt && (pressed || phase == Phase::pressed || phase == Phase::aiming || phase == Phase::flame)) {
            if (pressed) pressed_at = now;
            phase = Phase::selector;
            return Event::open_selector;
        }
        if (phase == Phase::ready) {
            if (pressed) {
                phase = Phase::pressed;
                pressed_at = now;
            }
            return Event::none;
        }
        if (phase == Phase::flame) {
            if (g) return Event::none;
            phase = Phase::ready;
            return Event::release_flame;
        }
        const bool aimed = now >= pressed_at && now - pressed_at >= aim_delay_ms;
        if (!g) {
            phase = Phase::ready;
            return aimed ? Event::aimed_fire : Event::quick_fire;
        }
        if (aimed && phase == Phase::pressed) {
            phase = Phase::aiming;
            return Event::show_aim;
        }
        return Event::none;
    }
};

constexpr unsigned leftAlt = 0x38, leftCtrl = 0x1d, rightCtrl = 0x9d, escape = 0x01;
constexpr std::uint32_t releaseWindowMs = 750;
constexpr std::uint16_t stun = 0xfffau, hook = 0xfffbu, flame = 0xfffcu, regular = 0xfffdu, tracking = 0xfffeu;
constexpr std::uint16_t bolt57 = 0xfff9u; // The wrist blaster row (Classic)
inline bool hostedRocket(unsigned id) {
    return id == regular || id == tracking;
}

inline std::uint64_t edgeTime(std::uint32_t timestamp, std::uint64_t now) {
    const auto age = std::uint32_t(now) - timestamp;
    return age <= now ? now - age : 0;
}

struct Edge {
    Event event = Event::none;
    bool eat = false;
    bool armed = false;
    std::uint64_t when = 0, held = 0;
};
struct Keyboard {
    Gesture gesture;
    bool g = false, alt = false, ctrlLeft = false, ctrlRight = false;
    bool owned = false, blockedAlt = false, ownedEscape = false;

    bool picker() const { return gesture.phase == Phase::selector; }
    bool aiming() const { return gesture.phase == Phase::aiming; }
    bool suppressAlt() const { return picker() || blockedAlt; }

    Edge sample(bool admitted, bool canceled, std::uint64_t when, unsigned delay) {
        Edge result{};
        result.when = when;
        result.event = gesture.sample(admitted, g, alt, canceled || ownedEscape, when, delay);
        result.held = when >= gesture.pressed_at ? when - gesture.pressed_at : 0;
        if (result.event == Event::open_selector) blockedAlt = true;
        return result;
    }

    Edge key(unsigned code, bool down, unsigned gCode, bool admitted, bool ctrlStealth, bool airborne,
             std::uint64_t when, unsigned delay) {
        Edge result{};
        if (code == leftCtrl) ctrlLeft = down;
        if (code == rightCtrl) ctrlRight = down;
        if (code == leftAlt) {
            if (alt == down) return result;
            alt = down;
            if (owned) result = sample(admitted, false, when, delay);
            if (!alt) blockedAlt = false;
            result.eat = down && picker();
            return result;
        }
        if (code == escape) {
            if (down && owned &&
                (picker() || aiming() || gesture.phase == Phase::pressed || gesture.phase == Phase::flame))
                ownedEscape = true;
            if (!ownedEscape) return result;
            result = sample(admitted, true, when, delay);
            result.eat = true;
            if (!down) ownedEscape = false;
            return result;
        }
        if (code != gCode) return result;
        if (g == down) {
            result.eat = owned;
            return result;
        }
        g = down;
        if (down) {
            owned = admitted && (alt || !ctrlStealth || airborne || !(ctrlLeft || ctrlRight));
            result = sample(admitted && owned, false, when, delay);
            result.armed = owned && (gesture.phase == Phase::pressed || picker());
            result.eat = owned;
        } else {
            result = sample(admitted && owned, false, when, delay);
            result.eat = owned;
            owned = false;
            if (admitted && gesture.phase == Phase::blocked) gesture.sample(true, false, alt, false, when, delay);
        }
        return result;
    }

    Edge tick(bool admitted, std::uint64_t now, unsigned delay) {
        if (g && !owned) return {};
        return sample(admitted, false, now, delay);
    }

    void interrupt() { gesture.reset(); }
};

// The window may receive system keys and translated text even when DirectInput is acquired. Track the exact window
// edges already handled by gameplay.
struct WindowEdges {
    struct Key {
        std::uint64_t time = 0;
        bool consumed = false;
    } g, alt, escapeKey;
    bool chord = false;
    bool gHeld = false;
    bool altHeld = false;

    Key* forCode(unsigned code, unsigned gCode) {
        if (code == gCode) return &g;
        if (code == leftAlt) return &alt;
        if (code == escape) return &escapeKey;
        return nullptr;
    }

    static bool alreadySampled(const Key* key, std::uint64_t when) { return key && key->time && when <= key->time; }
};
struct Pointer {
    bool down = false, captured = false;
    void open(bool held) {
        down = held;
        captured = held;
    }
    bool sample(bool held, bool picker) {
        const bool click = held && !down && picker && !captured;
        down = held;
        if (!held)
            captured = false;
        else if (picker)
            captured = true;
        return click;
    }
    bool blocked(bool picker) const { return picker || captured; }
};

struct PickerLayout {
    float left, top, right, bottom, line;
    int first, visible;
    static PickerLayout make(int width, int height, int count, int highlight) {
        const float w = float(width), h = float(height);
        const float line = std::clamp(h / 28.f, 22.f, 39.f);
        const int visible = std::min(8, count);
        const int first = std::clamp(highlight - visible / 2, 0, count - visible);
        const float half = std::min(w * .46f, std::max(w * .23f, line * 7.2f));
        const float top = h * .30f;
        return {w / 2.f - half, top, w / 2.f + half, top + line * (float(visible) + 3.2f), line, first, visible};
    }
    float rowY(int screenRow) const { return top + line * (1.5f + float(screenRow)); }
    int hit(float x, float y) const {
        if (x < left || x >= right || y < top + line) return -1;
        int row = int((y - top) / line) - 1;
        return row >= 0 && row < visible ? first + row : -1;
    }
};

template <class Row> int find(const Row* rows, int count, std::uint16_t id) {
    for (int i = 0; i < count; ++i)
        if (rows[i].spell == id) return i;
    return -1;
}
template <class Row> std::uint16_t validSelection(const Row* rows, int count, std::uint16_t id) {
    if (find(rows, count, id) >= 0) return id;
    return count ? rows[0].spell : 0;
}
}

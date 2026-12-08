#pragma once
#include "kja_equipment_v001.h"
#include <cmath>
#include <cstring>
#include <algorithm>
#include <vector>
#include <string>

// Separate K2-written channel. Frozen v1, EQ12, INPUT02 and pose v2 are untouched.
namespace kja_playdroid {
constexpr uint32_t magic = 0x3144504b, version = 1;
constexpr const char* mapping_name = "Local\\EGTEST01_v002.KotorJABridge.playdroid.v1";
enum Family : uint32_t { organic, utility, assassin, protocol, mining, droid };
enum Caps : uint32_t { valid_body = 1, no_jump = 2, no_acrobatics = 4, native_pose = 8 };
#pragma pack(push, 8)
struct Packet {
    volatile uint32_t seq = 0;
    uint32_t tag = magic, ver = version, bytes = sizeof(Packet);
    uint64_t qpc = 0;
    uint32_t player = KJA_ITEM_NONE, revision = 0, area = KJA_ITEM_NONE, epoch = 0;
    uint32_t family = organic, caps = 0;
    float radius = 0, height = 0, eye = 0, back = 0, side = 0;
    float walk = 0, run = 0, turn = 0; // metres/sec, radians/sec; native factor already applied
    char module[32]{};
};
#pragma pack(pop)
static_assert(sizeof(Packet) == 112, "PLAYDROID01 fixed x86/x64 layout");
inline bool bounded(float n, float lo, float hi) {
    return std::isfinite(n) && n >= lo && n <= hi;
}
inline bool valid(const Packet& p, uint64_t now, uint64_t freq, const kja_loadout& e, const char* module) {
    return p.tag == magic && p.ver == version && p.bytes == sizeof(p) && p.qpc && freq && p.qpc <= now &&
           now - p.qpc <= freq / 4 && kja_valid_loadout(&e) && p.player == e.player_id && p.revision == e.revision &&
           p.epoch && p.module[31] == 0 && module && module[31] == 0 && !strcmp(p.module, module) &&
           p.family <= droid && !(p.caps & ~15u) && (p.caps & valid_body) && bounded(p.radius, .05f, 4.f) &&
           bounded(p.height, .2f, 12.f) && bounded(p.eye, .1f, p.height) && bounded(p.back, 0, 10) &&
           bounded(p.side, -5, 5) && bounded(p.walk, 0, 30) && bounded(p.run, 0, 30) && bounded(p.turn, .01f, 30);
}
inline const char* family_name(uint32_t f) {
    const char* names[] = {"organic", "droid_utility", "droid_assassin", "droid_protocol", "droid_mining", "droid"};
    return f <= droid ? names[f] : "unknown";
}
inline char lower(char c) {
    return c >= 'A' && c <= 'Z' ? char(c + 32) : c;
}
inline bool glob(const char* pattern, const char* value) {
    if (!pattern || !value) return false;
    const char* star = nullptr;
    const char* retry = nullptr;
    while (*value) {
        if (*pattern == '?' || lower(*pattern) == lower(*value)) {
            ++pattern;
            ++value;
        } else if (*pattern == '*') {
            star = pattern++;
            retry = value;
        } else if (star) {
            pattern = star + 1;
            value = ++retry;
        } else
            return false;
    }
    while (*pattern == '*') ++pattern;
    return !*pattern;
}
inline bool any(const char* patterns, const char* value) {
    const std::string list = patterns ? patterns : "";
    size_t start = 0;
    do {
        const size_t end = list.find(',', start);
        const auto p = list.substr(start, end - start);
        if (!p.empty() && glob(p.c_str(), value)) return true;
        if (end == std::string::npos) break;
        start = end + 1;
    } while (start < list.size());
    return false;
}
struct Profile {
    uint32_t family = organic;
    char models[256]{}, labels[256]{};
    float height = 0, eye = 0, back = 0, side = 0, turn_deg = 0;
};
inline uint32_t classify(const Profile* profiles, size_t n, const char* model, const char* label) {
    // Specific named families precede generic droid. Rule contents are additive INI data.
    for (size_t i = 0; i < n; ++i)
        if (any(profiles[i].models, model) || any(profiles[i].labels, label)) return profiles[i].family;
    return organic;
}
inline uint32_t capabilities(uint32_t f, bool jump_granted = false) {
    return f == organic ? valid_body : valid_body | no_acrobatics | native_pose | (jump_granted ? 0u : no_jump);
}
inline float turn_toward(float from, float to, float rate, float seconds) {
    constexpr float pi = 3.14159265358979323846f;
    float delta = std::remainder(to - from, 2 * pi);
    const float step = rate * std::max(0.f, std::min(seconds, .25f));
    return from + std::max(-step, std::min(delta, step));
}
struct Item {
    uint32_t key = 0, item = KJA_ITEM_NONE, property = 0, spell = 0;
    uint16_t uses = 0, cost_kind = 0;
    bool self = false, usable = false, stealth = false, mode_on = false;
    char icon[16]{};
};
inline bool same_source(const Item& a, const Item& b) {
    return a.item == b.item && a.property == b.property && a.spell == b.spell;
}
inline bool available(const Item& i) {
    return i.usable && (i.uses || i.cost_kind == 7 || i.cost_kind == 13);
}
struct Items {
    uint32_t next = 0x80000000u;
    std::vector<Item> values;
    void update(std::vector<Item> incoming) {
        for (auto& i : incoming) {
            const auto old =
                std::find_if(values.begin(), values.end(), [&](const Item& j) { return same_source(i, j); });
            i.key = old != values.end() ? old->key : next++;
            if (next == 0xffffffffu) next = 0x80000000u;
        }
        values = std::move(incoming);
    }
    const Item* get(uint32_t key) const {
        for (const auto& i : values)
            if (i.key == key) return &i;
        return nullptr;
    }
};
// Selector memory complements PARTY01 draw memory; it never touches weapons/draw state.
struct SelectionMemory {
    struct Saved {
        uint32_t player = KJA_ITEM_NONE, key = ~0u;
        Item item{};
        bool from_item = false;
    };
    uint32_t area = KJA_ITEM_NONE;
    std::vector<Saved> saved;
    void context(uint32_t a) {
        if (area != a) {
            area = a;
            saved.clear();
        }
    }
    void put(uint32_t player, uint32_t key, const Items& items) {
        if (player == KJA_ITEM_NONE || player == 0) return;
        Saved s;
        s.player = player;
        s.key = key;
        if (const auto i = items.get(key)) {
            s.item = *i;
            s.from_item = true;
        }
        for (auto& old : saved)
            if (old.player == player) {
                old = s;
                return;
            }
        if (saved.size() < 32) saved.push_back(s);
    }
    uint32_t get(uint32_t player, const Items& items) const {
        for (const auto& s : saved)
            if (s.player == player) {
                if (!s.from_item) return s.key;
                for (const auto& i : items.values)
                    if (same_source(i, s.item)) return i.key;
            }
        return ~0u;
    }
};
}

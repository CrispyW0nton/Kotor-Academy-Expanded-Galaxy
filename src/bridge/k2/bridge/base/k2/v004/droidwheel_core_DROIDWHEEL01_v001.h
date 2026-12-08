#pragma once
// Pure policy: no native call, no Windows API, no allocation of K2 objects.
//  * enumerate: what a controlled droid can use from K2's own action menus, in K2's own order, from facts the native
//    adapter (playdroid_native_DROIDWHEEL01_v001.h) read: equipped CastSpell items (PLAYDROID01 rule, unchanged), the
//    stealth toggle (category-44 item OR feat 201, as CanActivateStealth 0x0077FE50), non-equippable repository items
//    (repair kits), and the feat-granted Droid Trick / Scramble Droid (AppendDroidConfusionAction 0x0077A030).
//  * entry icon: spells.2da iconresref, else the item's own icon (retail 0x00778F41 -> CSWSItem::GetIcon 0x00615CC0);
//    feat entries use the feat record icon (0x0077A030, feat +0x18).
//  * icon_stems: which disk-cache files the GL selector bar tries. Learned spells keep FORCETIER01's "<row>" exactly
//    (the Exile's wheel is unchanged); droid entries try "r_<icon resref>" (tools/build_droid_icons_v001.py) then
//    "<row>".
//  * route: which native action executes an entry (item spell 0x005648D0, feat spell AddCastSpellActions class 0 as
//    HandleInput 0x11 does for the native menu, stealth toggle 0x0057B940).
#include "../../protocol/kja_playdroid_PLAYDROID01_v001.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <vector>
namespace kja_droidwheel {
using kja_playdroid::Item;
// Synthetic Item encodings. kja_playdroid::Item, its key registry and the PLAYDROID01 wire are unchanged.
constexpr uint32_t stealth_marker = 0xfffffffeu; // PLAYDROID01 stealth toggle: property == spell == marker
constexpr uint32_t feat_property = 0xfffd0000u;  // feat-granted spell: property = feat_property | feat, spell = its row
constexpr uint16_t feat_cloak = 201, feat_droid_trick = 234, feat_scramble = 235; // feat.2da
constexpr uint32_t spell_droid_trick = 201, spell_scramble = 269;                 // 0xc9 / 0x10d
inline bool is_feat(const Item& i) {
    return !i.stealth && (i.property & 0xffff0000u) == feat_property;
}
inline uint16_t feat_of(const Item& i) {
    return uint16_t(i.property & 0xffffu);
}

// icons ----------------------------------------------------------------------------------------------------------
// Same validity rule as kja_hud03::valid_icon, bounded to the 16-byte inline CResRef (may be unterminated).
inline bool valid_icon(const char* r) {
    if (!r || !r[0]) return false;
    if (!std::strncmp(r, "****", 4)) return false;
    if ((r[0] == 'n' || r[0] == 'N') && (r[1] == 'u' || r[1] == 'U') && (r[2] == 'l' || r[2] == 'L') &&
        (r[3] == 'l' || r[3] == 'L') && !r[4])
        return false;
    for (int i = 0; i < 16 && r[i]; ++i) {
        const char c = r[i];
        if (c == '/' || c == '\\' || c == ':' || static_cast<unsigned char>(c) < 32) return false;
    }
    return true;
}
inline void set_icon(char (&dst)[16], const char* src) {
    std::memset(dst, 0, 16);
    if (src)
        for (int i = 0; i < 16 && src[i]; ++i) dst[i] = src[i];
}
// Retail 0x00778F41: `CResRef::operator==(spell+0x14, "")` - a non-blank spells.2da icon wins, a blank one takes the
// item's.
inline void entry_icon(const char* spell_icon, const char* item_icon, char (&out)[16]) {
    set_icon(out, spell_icon && spell_icon[0] ? spell_icon : item_icon);
}
struct Stem {
    wchar_t s[40]{};
};
inline bool stem_resref(const char* ref, Stem& out) {
    if (!valid_icon(ref)) return false;
    out = Stem{};
    out.s[0] = L'r';
    out.s[1] = L'_';
    size_t n = 2;
    for (int i = 0; i < 16 && ref[i]; ++i) {
        char c = ref[i];
        if (c >= 'A' && c <= 'Z') c = char(c + 32);
        out.s[n++] = wchar_t(static_cast<unsigned char>(c));
    }
    return true;
}
// GL bar disk-cache file stems, most specific first (<icon_dir><stem>.rgba).
inline int icon_stems(uint32_t key, const Item* item, Stem* out, int cap) {
    if (!out || cap <= 0) return 0;
    int n = 0;
    if (!item) {
        out[0] = Stem{};
        std::swprintf(out[0].s, 40, L"%u", key);
        return 1;
    } // learned power: FORCETIER01 <row>.rgba, unchanged
    if (stem_resref(item->icon, out[n])) ++n;
    if (n < cap && !item->stealth && item->spell < 0x10000u) {
        out[n] = Stem{};
        std::swprintf(out[n].s, 40, L"%u", item->spell);
        ++n;
    }
    return n;
}

// facts read by the native adapter --------------------------------------------------------------------------------
struct PropertyFact {
    uint16_t type = 0;      // item property type (10 = CastSpell)
    uint32_t spell = 0;     // property subtype = spells.2da row
    bool charged = false;   // prop+12 != 0
    uint8_t subtype = 255;  // prop+17 upgrade gate (255 = none)
    uint16_t cost_kind = 0; // prop+6 (7 / 13 = unlimited, as 0x00778BA0)
    uint16_t uses = 0;      // 0x00603B50 uses left
    bool row = false;       // spells.2da label readable and row loaded
    char label[64]{};       // spells.2da label
    int hostile = 0;        // row+0x154 hostilesetting (0 = self)
    char spell_icon[16]{};  // row+0x14 iconresref
};
struct ItemFact {
    uint32_t id = KJA_ITEM_NONE;
    uint8_t itemtype = 0;
    uint32_t base_slots = 0, upgrades = 0;
    bool can_use = false; // 0x005D2F80(c,it,0,0)
    char icon[16]{};      // CSWSItem::GetIcon 0x00615CC0 ("i%s_%03d")
    std::vector<PropertyFact> props;
};
struct FeatFact {
    bool has = false;
    char icon[16]{};
}; // stats HasFeat 0x006B83F0; feat record +0x18 (0x006A20F0)
struct Facts {
    std::vector<ItemFact> equipped;      // inventory slots 1<<0.. 1<<19 in order (0x006D0620); empty slots skipped
    std::vector<ItemFact> stealth_slots; // the 0x400 then 0x20000 slot item (may repeat an equipped one)
    std::vector<ItemFact> repository;    // 0x0058A2C0(c,1) order
    bool client = true;                  // client creature resolved (0x0058AE90)
    bool stealth_on = false;             // c+0x511 == 1
    bool can_stealth = false;            // CanActivateStealth 0x0077FE50
    bool stealth_blocked = false;        // c+0x520 != 0
    FeatFact cloak, droid_trick, scramble;
    bool confusion_active = false; // global 000_Droid_Conf_Active
};
struct Options {
    bool feats = true;
}; // [kja] droidwheel_feats (default 1)
// PLAYDROID01 label admission, unchanged: no unrelated plot/mod tools.
inline bool admitted(const char* label) {
    return kja_playdroid::glob("droid_item_*", label) || kja_playdroid::glob("item_ability_droid_*", label) ||
           kja_playdroid::glob("*stealth*", label);
}
// 0x0077A030: feat 235 (unless 000_Droid_Conf_Active) -> spell 269, else feat 234 -> spell 201; else nothing.
struct Confusion {
    uint32_t spell = 0;
    uint16_t feat = 0;
};
inline Confusion confusion(bool has_scramble, bool has_trick, bool active) {
    if (has_scramble && !active) return {spell_scramble, feat_scramble};
    if (has_trick) return {spell_droid_trick, feat_droid_trick};
    return {};
}
// 0x0077A4F0: the confusion action is offered only against a droid (target mask bit 2). Other entries are unaffected.
inline bool target_allowed(const Item& i, uint32_t target_mask) {
    return !is_feat(i) || (target_mask & 2u) != 0;
}
// PLAYDROID01 read_item, as a pure rule.
inline bool read_property(const ItemFact& it, unsigned index, const PropertyFact& p, Item& v) {
    if (p.type != 10 || !p.row || !admitted(p.label)) return false;
    v = Item{};
    v.item = it.id;
    v.property = index;
    v.spell = p.spell;
    v.usable = p.charged && (p.subtype == 255 || (it.upgrades & (1u << (p.subtype & 31)))) && it.can_use;
    v.uses = p.uses;
    v.cost_kind = p.cost_kind;
    v.self = p.hostile == 0;
    entry_icon(p.spell_icon, it.icon, v.icon);
    return true;
}
inline bool has_stealth(const std::vector<Item>& v) {
    for (const auto& i : v)
        if (i.stealth) return true;
    return false;
}
inline std::vector<Item> enumerate(const Facts& f, const Options& o = Options{}) {
    std::vector<Item> out;
    const auto add = [&](const Item& v) {
        if (out.size() >= 256) return;
        for (const auto& i : out)
            if (kja_playdroid::same_source(i, v)) return;
        out.push_back(v);
    };
    // Native order: 0x0077A4F0 appends the confusion action before the equipped item abilities.
    if (o.feats) {
        const auto c = confusion(f.scramble.has, f.droid_trick.has, f.confusion_active);
        if (c.spell) {
            Item v;
            v.item = KJA_ITEM_NONE;
            v.property = feat_property | c.feat;
            v.spell = c.spell;
            v.usable = true;
            v.cost_kind = 13;
            v.self = false;
            set_icon(v.icon, (c.feat == feat_scramble ? f.scramble : f.droid_trick).icon);
            add(v);
        }
    }
    for (const auto& it : f.equipped)
        for (unsigned p = 0; p < it.props.size() && p < 256; ++p) {
            Item v;
            if (read_property(it, p, it.props[p], v)) add(v);
        }
    if (f.client) {
        for (const auto& it : f.stealth_slots) {
            if (it.itemtype != 44 || has_stealth(out)) continue; // native CanActivateStealth category
            Item v;
            v.item = it.id;
            v.property = v.spell = stealth_marker;
            v.self = v.stealth = true;
            v.mode_on = f.stealth_on;
            v.usable = f.stealth_on || (f.can_stealth && !f.stealth_blocked);
            v.cost_kind = 7;
            set_icon(v.icon, it.icon);
            add(v);
        }
        if (o.feats && f.cloak.has && !has_stealth(out)) { // feat 201 alone also satisfies CanActivateStealth (G0-T0)
            Item v;
            v.item = KJA_ITEM_NONE;
            v.property = v.spell = stealth_marker;
            v.self = v.stealth = true;
            v.mode_on = f.stealth_on;
            v.usable = f.stealth_on || (f.can_stealth && !f.stealth_blocked);
            v.cost_kind = 7;
            set_icon(v.icon, f.cloak.icon);
            add(v);
        }
    }
    for (const auto& it : f.repository)
        if (it.base_slots == 0) // K2 only exposes non-equippable repository items
            for (unsigned p = 0; p < it.props.size() && p < 256; ++p) {
                Item v;
                if (read_property(it, p, it.props[p], v)) add(v);
            }
    return out;
}

// execution route + presentation ----------------------------------------------------------------------------------
enum class Route { none, stealth_toggle, item_spell, feat_spell };
inline Route route(const Item& i) {
    if (i.stealth) return Route::stealth_toggle;
    if (is_feat(i)) return Route::feat_spell;
    if (i.item != KJA_ITEM_NONE && i.property < 256) return Route::item_spell;
    return Route::none;
}
inline const char* route_name(Route r) {
    switch (r) {
        case Route::stealth_toggle: return "stealth_toggle";
        case Route::item_spell: return "item_spell";
        case Route::feat_spell: return "feat_spell";
        default: return "none";
    }
}
// Native watchdog action: item casts run AIActionItemCastSpell (0x2e); feat spells run the cast-spell action (0x0f).
inline uint32_t watch_action(const Item& i) {
    return route(i) == Route::feat_spell ? 0x0fu : 0x2eu;
}
inline bool unlimited(const Item& i) {
    return i.cost_kind == 7 || i.cost_kind == 13;
}
// Selector caption for an item/feat entry.
inline void caption(char* out, size_t cap, const char* name, const Item& i) {
    if (!out || !cap) return;
    if (i.stealth)
        std::snprintf(out, cap, "%.180s  toggle", name);
    else if (unlimited(i))
        std::snprintf(out, cap, "%.180s  unlimited", name);
    else
        std::snprintf(out, cap, "%.180s  %u uses", name, unsigned(i.uses));
}
// "No uses remaining" only for a charged item; a feat entry's cost refusal is an FP refusal like any power.
inline bool uses_refusal(const Item& i) {
    return !i.stealth && !is_feat(i);
}
}

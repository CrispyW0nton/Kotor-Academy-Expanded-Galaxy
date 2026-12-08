// TEST ONLY, default off ([kja] testkit_vk=0). Portable policy for the level-1 Peragus test kit: the kit table, the
// [kja] testkit_items override parser, the refusal gate (never in Classic, dialogue, cutscenes, menus, pause, droid
// control, or while the VM runs a script) and the idempotent top-up rule. No game ABI here;
// testkit_native_TESTKIT01_v001.h owns the native calls.
//
// Templates were resolved read-only from the effective install (Override > templates.bif), see
// research/module_runtime_c007/test-kit/kit_items_v001.json.
//   g_a_clothes01 "Clothing" BaseItem 85 Basic_Clothing, bodyvar B, BodyVariation 2
//   a_belt_03 "Stealth Field Generator" BaseItem 88 Stealth_Unit (belt slot)
//   a_shield_01 "Energy Shield" BaseItem 46 Forearm_Bands, Charges 5
//   g_i_medeqpmnt01 "Medpac" BaseItem 55
//   g_i_adrnaline001 "Adrenal Strength" BaseItem 53
//   g_i_cmbtshot001 "Battle Stimulant" BaseItem 54
// Tags are matched lower-case: the item template loader (0x00601740) lower-cases "Tag" (0x00734690) when it stores it,
// and GetItemPossessedBy (handler 0x00681050) lower-cases its query the same way before strcmp (0x0091D780).
#pragma once
#include <cstdint>
#include <cstring>
#include <string>

namespace kja_testkit {
constexpr unsigned max_rows = 16;
constexpr int max_count = 99; // baseitems.2da "stacking" for every default row; the native handler also clamps
struct Row {
    char resref[17]{};
    char tag[33]{};
    int target = 1;        // top up to this many (stack total of the first item carrying the tag)
    bool per_unit = false; // one CreateItemOnObject per missing unit (equipment); otherwise one call with the stack
    const char* why = "";
};
struct Kit {
    Row rows[max_rows]{};
    unsigned count = 0;
};

inline bool resref_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
}
inline char lower(char c) {
    return (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c;
}
inline bool valid_resref(const char* s) {
    if (!s || !s[0]) return false;
    size_t n = 0;
    for (; s[n]; ++n) {
        if (n >= 16 || !resref_char(s[n])) return false;
    }
    return true;
}
inline bool add(Kit& k, const char* resref, int target, bool per_unit, const char* why, const char* tag = nullptr) {
    if (k.count >= max_rows || !valid_resref(resref) || target < 1 || target > max_count) return false;
    Row& r = k.rows[k.count];
    r = Row{};
    strncpy_s(r.resref, resref, 16);
    const char* t = tag && tag[0] ? tag : resref;
    size_t i = 0;
    for (; t[i] && i < 32; ++i) r.tag[i] = lower(t[i]);
    if (t[i]) return false; // tag longer than 32
    r.target = target;
    r.per_unit = per_unit;
    r.why = why ? why : "";
    ++k.count;
    return true;
}
inline Kit default_kit() {
    Kit k{};
    add(k, "g_a_clothes01", 1, true, "Basic Clothing (bodyvar B)");
    add(k, "a_belt_03", 1, true, "stealth field generator");
    add(k, "a_shield_01", 2, true, "energy shield");
    add(k, "g_i_medeqpmnt01", 5, false, "medpac");
    add(k, "g_i_adrnaline001", 2, false, "stim (adrenal strength)");
    add(k, "g_i_cmbtshot001", 2, false, "stim (battle stimulant)");
    return k;
}
// [kja] testkit_items = resref[:count[:tag]][,...]. Lower-cased; count 1..99 (default 1); tag defaults to the resref.
// Rows with a count of 1 are per-unit; larger counts are one stacked call. Any malformed entry rejects the whole list.
inline bool parse(const char* text, Kit& out, std::string& error) {
    Kit k{};
    error.clear();
    if (!text) {
        error = "null";
        return false;
    }
    std::string s(text);
    size_t at = 0;
    while (at <= s.size()) {
        size_t end = s.find(',', at);
        if (end == std::string::npos) end = s.size();
        std::string item = s.substr(at, end - at);
        while (!item.empty() && (item.front() == ' ' || item.front() == '\t')) item.erase(item.begin());
        while (!item.empty() &&
               (item.back() == ' ' || item.back() == '\t' || item.back() == '\r' || item.back() == '\n'))
            item.pop_back();
        if (item.empty()) {
            error = "empty entry";
            return false;
        }
        std::string fields[3];
        unsigned n = 0;
        size_t p = 0;
        for (;;) {
            const size_t c = item.find(':', p);
            if (n >= 3) {
                error = "too many ':' in " + item;
                return false;
            }
            fields[n++] = item.substr(p, c == std::string::npos ? std::string::npos : c - p);
            if (c == std::string::npos) break;
            p = c + 1;
        }
        for (auto& ch : fields[0]) ch = lower(ch);
        int count = 1;
        if (n >= 2) {
            if (fields[1].empty() || fields[1].size() > 2) {
                error = "bad count in " + item;
                return false;
            }
            count = 0;
            for (char ch : fields[1]) {
                if (ch < '0' || ch > '9') {
                    error = "bad count in " + item;
                    return false;
                }
                count = count * 10 + (ch - '0');
            }
        }
        if (!add(k, fields[0].c_str(), count, count == 1, "testkit_items", n >= 3 ? fields[2].c_str() : nullptr)) {
            error = k.count >= max_rows ? "too many entries" : "bad entry " + item;
            return false;
        }
        if (end == s.size()) break;
        at = end + 1;
    }
    if (!k.count) {
        error = "no entries";
        return false;
    }
    out = k;
    return true;
}
inline int top_up(int target, int have) {
    if (target < 1) return 0;
    if (target > max_count) target = max_count;
    if (have < 0) have = 0;
    return have >= target ? 0 : target - have;
}

struct Context {
    bool enabled = false, native = false, game_thread = false, foreground = false, player_valid = false;
    bool menu = false, paused = false, dialogue = false, classic = false, droid = false, vm_ready = false,
         vm_busy = false;
};
enum class Refusal { ok, disabled, native, thread, focus, player, menu, paused, dialogue, classic, droid, vm_busy, vm };
// Order matters only for the logged reason; every condition refuses.
inline Refusal gate(const Context& c) {
    if (!c.enabled) return Refusal::disabled;
    if (!c.native) return Refusal::native;
    if (!c.game_thread) return Refusal::thread;
    if (!c.foreground) return Refusal::focus;
    if (!c.player_valid) return Refusal::player;
    if (c.dialogue) return Refusal::dialogue; // dialogue, cutscene, movie, stunt, approach, any DLG01 reason
    if (c.menu) return Refusal::menu;         // GUI, party screen, loading
    if (c.paused) return Refusal::paused;
    if (c.classic) return Refusal::classic; // CM01 Classic mode or a Classic round in flight
    if (c.droid) return Refusal::droid;     // (T3 prologue): not the Exile
    if (c.vm_busy) return Refusal::vm_busy; // a script is executing: never touch the VM stack
    if (!c.vm_ready) return Refusal::vm;    // VM missing or a handler is not the stock retail one
    return Refusal::ok;
}
// (L7): the bridge's dialogue term. MODRT01's injected module hold is native K2 control, not a scene, but it masks the
// later item-animation (CLASSIC) and interact-approach (APPROACH) injections; those stay refusals then.
inline bool dialogue_term(bool scene, bool modrt_injected, bool native_busy, uint32_t scripted_reason) {
    return scene || (modrt_injected ? native_busy : scripted_reason != 0);
}
// (L10): checked after INPUT01 resolved the Live toggle and pause keys (the keymap wins over [kja] toggle_vk /
// pause_vk), so the kit key can never be the resolved toggle/pause key. Esc and out-of-range keys are refused as well.
inline bool key_reserved(unsigned vk, unsigned toggle_vk, unsigned pause_vk) {
    return !vk || vk > 254 || vk == 0x1B || vk == toggle_vk || vk == pause_vk;
}
inline const char* name(Refusal r) {
    switch (r) {
        case Refusal::ok: return "ok";
        case Refusal::disabled: return "disabled";
        case Refusal::native: return "not_exact_exe";
        case Refusal::thread: return "not_game_thread";
        case Refusal::focus: return "background";
        case Refusal::player: return "no_player";
        case Refusal::menu: return "menu";
        case Refusal::paused: return "paused";
        case Refusal::dialogue: return "dialogue";
        case Refusal::classic: return "classic";
        case Refusal::droid: return "droid_player";
        case Refusal::vm_busy: return "vm_busy";
        case Refusal::vm: return "vm_unqualified";
    }
    return "?";
}
} // namespace kja_testkit

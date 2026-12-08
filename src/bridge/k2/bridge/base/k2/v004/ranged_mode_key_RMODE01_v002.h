#pragma once
// Supersedes ranged_mode_key_RMODE01_v001.h. Never include both in one translation unit: same namespace, same bind
// signature (C2084). The root includes this one at global scope. 13l refused the staged key at startup: "RMODE01
// disabled key=Z reason=occupied:replaced:ActionLeft". Z's only K2 meaning in the Action context is Move Left
// (swkotor2.ini Action281A=76), which kja_input::replaced masks there because JA's A strafe supplies it, so Z was a
// dead key that nothing read and fire modes were off all session.
//  1. bind admits exactly three dead Action-context meanings.
//  2. An unknown key name gives "unknown_key_name".
//  3. Distinct refusals for a JA/Bridge owner without an action name and for a native K2 dispatch.
//  4. ini_reserved: every key a bridge module reads outside the INPUT01 table, from kja_bridge.ini values only (those
//     modules configure after RMODE01 or lazily, so their cfg structs are not set yet). The DLL and the offline stage
//     gate share it.
#include "keymap_INPUT01_v001.h"
#include <windows.h>
#include <cwchar>
#include <string>
namespace kja_ranged_mode_key {
// Action-context K2 meanings that kja_input::replaced masks because JA supplies them in gameplay. A key left Blocked
// with one of these (no JA/Bridge binding claimed it) is dead in the Action context: the Filter drops it for K2 and JA
// never gets it. WALKMODIFY (B): JA Shift walk. ActionLeft "Move Left" (Z): JA strafe A. Freelook (CapsLock): JA mouse
// look. Nothing else: RightLookabout (RCTRL), every relocated:* key and every live K2 action stay refused.
inline bool dead_replaced(const std::string& a) {
    return a == "replaced:WALKMODIFY" || a == "replaced:ActionLeft" || a == "replaced:Freelook";
}
inline bool bind(kja_input::Table& t, int key, const int* reserved, unsigned count, std::string& why) {
    using namespace kja_input;
    why.clear();
    if (!t.valid) {
        why = "invalid_table";
        return false;
    }
    if (key == -2) {
        why = "unknown_key_name";
        return false;
    } // kja_input::key_code: -1 = "none", -2 = not a key name
    if (key < 0) {
        why = "disabled";
        return false;
    }
    // Keyboard-only route; never take mouse attack, pause, axes, console, or quick-slot digits.
    if (key < 12 || key >= 256 || key == 0x29 || key_name(key).rfind("DIK_", 0) == 0) {
        why = "unsupported_key";
        return false;
    }
    for (unsigned i = 0; i < count; ++i)
        if (key == reserved[i]) {
            why = "reserved_key";
            return false;
        }
    if (t.special("firemode") >= 0) {
        why = "already_bound";
        return false;
    }
    const auto owner = t.owners[Action][key];
    const auto& action = t.action[Action][key];
    const bool free = owner == K2 && action.empty(), dead = owner == Blocked && dead_replaced(action);
    if (!free && !dead) {
        why = "occupied:" + (action.empty() ? std::string(owner_name(owner)) : action);
        return false;
    }
    if (t.native_action[Action][key] >= 0) {
        why = "native_dispatch";
        return false;
    }
    t.owners[Action][key] = Bridge;
    t.action[Action][key] = "firemode";
    t.bindings.push_back({"firemode", "", Bridge, key, 2});
    // Post-resolve like INTERACT01: unchanged signature and generated JA commands (binds emits JA owners only), no new
    // peer requirement; GUI and Classic keep their resolved entries.
    return true;
}
// Keys read outside the INPUT01 table. Source names the INI key (log / gate report).
struct Reserved {
    int key[64]{};
    const char* source[64]{};
    unsigned count = 0;
    void add(int k, const char* s) {
        if (k > 0 && k < 256 && count < 64) {
            key[count] = k;
            source[count] = s;
            ++count;
        }
    }
    bool has(int k) const {
        for (unsigned i = 0; i < count; ++i)
            if (key[i] == k) return true;
        return false;
    }
    std::string describe() const {
        std::string o;
        for (unsigned i = 0; i < count; ++i) {
            if (i) o += ",";
            o += kja_input::key_name(key[i]);
            o += "(";
            o += source[i];
            o += ")";
        }
        return o.empty() ? "none" : o;
    }
};
inline UINT ini_uint(const wchar_t* ini, const wchar_t* s, const wchar_t* k, UINT d) {
    return GetPrivateProfileIntW(s, k, d, ini);
}
inline std::string ini_text(const wchar_t* ini, const wchar_t* s, const wchar_t* k, const wchar_t* d) {
    wchar_t w[48]{};
    GetPrivateProfileStringW(s, k, d, w, 48, ini);
    std::string a;
    for (int j = 0; j < 47 && w[j]; ++j) a += w[j] < 128 ? char(w[j]) : '?';
    return a;
}
// heat_keys_HEAT01_v001.h ini_int: empty or non-numeric keeps def; clamped.
inline int ini_int(const wchar_t* ini, const wchar_t* s, const wchar_t* k, int d, int lo, int hi) {
    wchar_t buf[32]{};
    GetPrivateProfileStringW(s, k, L"", buf, 32, ini);
    if (!buf[0]) return d;
    wchar_t* end = nullptr;
    const long v = wcstol(buf, &end, 10);
    if (end == buf) return d;
    const int c = v < -1000000 ? -1000000 : v > 1000000 ? 1000000 : int(v);
    return c < lo ? lo : c > hi ? hi : c;
}
inline void add_vk(Reserved& r, UINT vk, const char* s) {
    if (!vk || vk > 254) return;
    const UINT sc = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    if (sc && sc < 256) r.add(int(sc), s);
    const UINT ex = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC_EX);
    if ((ex & 0xff) && (ex & 0xff00) == 0xe000) r.add(int((ex & 0x7f) | 0x80), s);
}
inline void ini_reserved(const wchar_t* ini, Reserved& r) {
    // heat_keys_HEAT01_v001.h configure; first_person_hud_bridge_FPHUD02_v001.inl:64-70). Mirrors the DLL's globals
    // exactly.
    UINT toggle = ini_uint(ini, L"kja", L"toggle_vk", VK_F10);
    if (toggle < 1 || toggle > 254 || toggle == VK_ESCAPE || toggle == VK_OEM_3) toggle = VK_F10;
    add_vk(r, toggle, "toggle_vk");
    UINT pause = ini_uint(ini, L"kja", L"pause_vk", VK_MBUTTON);
    if (pause > 254) pause = VK_MBUTTON;
    add_vk(r, pause, "pause_vk");
    UINT kit = ini_uint(ini, L"kja", L"testkit_vk", 0);
    if (kit > 254 || kit == VK_ESCAPE) kit = 0;
    add_vk(r, kit, "testkit_vk");
    const wchar_t* debug[3] = {L"debug_script_vk", L"debug_script2_vk", L"debug_form_vk"};
    const char* debug_s[3] = {"debug_script_vk", "debug_script2_vk", "debug_form_vk"};
    for (int i = 0; i < 3; ++i) {
        UINT v = ini_uint(ini, L"kja", debug[i], 0);
        if (v > 254) v = 0;
        add_vk(r, v, debug_s[i]);
    }
    if (ini_uint(ini, L"kja", L"heat01", 0) != 0 && ini_uint(ini, L"kja", L"heat01_vent", 0) != 0)
        add_vk(r, UINT(ini_int(ini, L"kja", L"heat01_vent_vk", 78, 1, 254)), "heat01_vent_vk");
    if (ini_uint(ini, L"kja", L"party_select_keys", 1) != 0) {
        const int a = kja_input::key_code(ini_text(ini, L"kja", L"party_select_key2", L"F2")),
                  b = kja_input::key_code(ini_text(ini, L"kja", L"party_select_key3", L"F3"));
        r.add(a, "party_select_key2");
        r.add(b, "party_select_key3");
    }
    // SABERFORMS01 / SPAWNPICK refuse their own key).
    if (ini_uint(ini, L"devcon", L"enabled", 1) != 0) { // devcon_runtime_DEVCON01_v001.inl:94-96
        wchar_t key[32]{};
        GetPrivateProfileStringW(L"devcon", L"key", L"F6", key, 32, ini);
        int n = 0;
        if (swscanf_s(key, L"F%d", &n) == 1 && n >= 1 && n <= 12) add_vk(r, UINT(VK_F1 + n - 1), "devcon.key");
    }
    if (ini_uint(ini, L"kja", L"saberforms_keys", 1) !=
        0) { // saberforms_runtime_SABERFORMS01_v001.inl:102-105 (DIK values)
        r.add(int(ini_uint(ini, L"kja", L"saberforms_next_dik", 0x1b)), "saberforms_next_dik");
        r.add(int(ini_uint(ini, L"kja", L"saberforms_prev_dik", 0x1a)), "saberforms_prev_dik");
    }
    if (ini_uint(ini, L"kja", L"spawnpick", 1) != 0) { // spawnpick_runtime_SPAWNPICK01_v001.inl:5,25-27 (virtual keys)
        const wchar_t* names[5] = {L"spawnpick_place_vk", L"spawnpick_prev_vk", L"spawnpick_next_vk",
                                   L"spawnpick_less_vk", L"spawnpick_more_vk"};
        const char* names_s[5] = {"spawnpick_place_vk", "spawnpick_prev_vk", "spawnpick_next_vk", "spawnpick_less_vk",
                                  "spawnpick_more_vk"};
        const UINT defaults[5] = {VK_OEM_1, 0, 0, VK_OEM_MINUS, VK_OEM_PLUS};
        for (int i = 0; i < 5; ++i) add_vk(r, ini_uint(ini, L"kja", names[i], defaults[i]), names_s[i]);
    }
    if (ini_uint(ini, L"kja", L"grenade_keys", 1) != 0) // grenade_bridge_GRENADE01_v001.inl:84-86 (key name)
        r.add(kja_input::key_code(ini_text(ini, L"kja", L"grenade_key", L"G")), "grenade_key");
}
}

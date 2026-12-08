#pragma once
#include "ranged_mode_key_RMODE01_v002.h"
#include "jettravel243_binding_v001.h"

namespace bhgear_binding {
using kja_input::Table;
using kja_ranged_mode_key::Reserved;
using kja_ranged_mode_key::ini_text;
using kja_ranged_mode_key::ini_uint;

struct Result {
    const char* action;
    int requested, accepted;
    bool overlay_conflict;
};

inline bool configured(const wchar_t* ini) {
    if (!ini_uint(ini, L"kja", L"bhgear02", 0)) return false;
    const auto profile = ini_text(ini, L"bhauthority", L"profile", L"");
    if (profile != "K2" && profile != "K1Campaign") return false;
    unsigned bases[5]{}, feats[5]{};
    for (unsigned i = 0; i < 5; ++i) {
        wchar_t base[24]{}, feat[24]{};
        swprintf_s(base, L"base%u", i + 1);
        swprintf_s(feat, L"feat%u", i + 1);
        bases[i] = ini_uint(ini, L"bhauthority", base, 65535);
        feats[i] = ini_uint(ini, L"bhauthority", feat, 65535);
        if (bases[i] >= 256 || feats[i] >= 65535) return false;
        for (unsigned j = 0; j < i; ++j)
            if (bases[i] == bases[j] || feats[i] == feats[j]) return false;
    }
    return true;
}

inline bool try_claim(Table& table, int key, const char* id, const Reserved& reserved) {
    using namespace kja_input;
    const bool function_key = (key >= 0x3b && key <= 0x44) || key == 0x57 || key == 0x58;
    if (function_key || key == 0xc5) return false;
    return claim_mdcombat(table, key, id, reserved.has(key)) != 0;
}

inline std::array<Result, 5> claim(Table& table, const wchar_t* ini, const wchar_t* retail_ini) {
    auto overlay_path = std::filesystem::path(retail_ini).parent_path() / L"ReShade.ini";
    overlay_path.make_preferred();
    wchar_t shortcut[64]{};
    GetPrivateProfileStringW(L"INPUT", L"KeyOverlay", L"", shortcut, 64, overlay_path.c_str());
    wchar_t* end = nullptr;
    const unsigned overlay = static_cast<unsigned>(wcstoul(shortcut, &end, 10));
    Reserved renderer_keys;
    if (end != shortcut) {
        // Some Windows keyboard layouts omit E0 even for non-numpad virtual keys.
        constexpr std::pair<unsigned, int> extended[]{
            {VK_PRIOR, 0xc9}, {VK_NEXT, 0xd1},  {VK_END, 0xcf},  {VK_HOME, 0xc7},   {VK_LEFT, 0xcb},
            {VK_UP, 0xc8},    {VK_RIGHT, 0xcd}, {VK_DOWN, 0xd0}, {VK_INSERT, 0xd2}, {VK_DELETE, 0xd3},
        };
        const auto mapping = std::find_if(std::begin(extended), std::end(extended),
                                          [overlay](const auto& key) { return key.first == overlay; });
        if (mapping != std::end(extended))
            renderer_keys.add(mapping->second, "ReShade overlay");
        else
            kja_ranged_mode_key::add_vk(renderer_keys, overlay, "ReShade overlay");
    }
    Reserved reserved = renderer_keys;
    kja_ranged_mode_key::ini_reserved(ini, reserved);
    // The host's fire-mode and MD guard claims happen before this helper. Respect explicit settings during the offline
    // launch projection as well.
    if (ini_uint(ini, L"kja", L"ranged_modes", 1))
        reserved.add(kja_input::key_code(ini_text(ini, L"kja", L"ranged_mode_key", L"Z")), "ranged_mode_key");
    if (ini_uint(ini, L"kja", L"mask_keys", 1)) {
        reserved.add(kja_input::key_code(ini_text(ini, L"kja", L"mdcombat_guard_key", L"CAPSLOCK")),
                     "mdcombat_guard_key");
        reserved.add(kja_input::key_code(ini_text(ini, L"kja", L"mdcombat_fall_key", L".")), "mdcombat_fall_key");
    }
    struct Action {
        const char* id;
        const wchar_t* key;
        const wchar_t* normal;
        const wchar_t* alternate;
        const wchar_t* fallback;
    };
    constexpr Action bindings[]{
        {"gearuse", L"bhgear02_use_key", L"SEMICOLON", L"\\", L"\\"},
        {"gearnext", L"bhgear02_next_key", L"[", L"PGDN", L"PGDN"},
        {"gearreel", L"bhgear02_reel_key", L"]", L"PGUP", L"PGUP"},
        {"gearmenu", L"bhgear02_menu_key", L"'", L"'", L"'"},
        {"gearflight", L"playerjet148_flight_key", L"N", L"N", L"N"},
    };
    constexpr int flightFallbacks[]{0x31, 0x35, 0xd2}; // N, Slash, Insert
    const bool alternate = ini_uint(ini, L"kja", L"bhgear02_layout", 1) == 2;
    const auto campaign = ini_text(ini, L"bhauthority", L"profile", L"");
    std::array<Result, 5> result{};
    for (unsigned i = 0; i < result.size(); ++i) {
        const auto& b = bindings[i];
        const auto saved = ini_text(ini, L"kja", b.key, L"");
        const int savedKey = kja_input::key_code(saved);
        const bool flight = i == 4;
        const int wanted = flight && (saved.empty() || jettravel243::factoryFlightKey(campaign, savedKey)) ? 0x31
                           : saved.empty()
                               ? kja_input::key_code(ini_text(ini, L"kja", b.key, alternate ? b.alternate : b.normal))
                               : savedKey;
        const bool conflict = renderer_keys.has(wanted);
        int accepted = try_claim(table, wanted, b.id, reserved) ? wanted : 0;
        if (!accepted && flight && savedKey != -1) { // NONE explicitly disables flight input.
            for (const int fallback : flightFallbacks) {
                if (fallback != wanted && try_claim(table, fallback, b.id, reserved)) {
                    accepted = fallback;
                    break;
                }
            }
        }
        if (!accepted && !flight && saved.empty()) {
            const int fallback = kja_input::key_code(ini_text(ini, L"kja", b.key, b.fallback));
            if (try_claim(table, fallback, b.id, reserved)) accepted = fallback;
        }
        result[i] = {b.id, wanted, accepted, conflict};
    }
    return result;
}
} // namespace bhgear_binding

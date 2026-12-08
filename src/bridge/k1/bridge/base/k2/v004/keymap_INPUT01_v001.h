#pragma once
// One resolver shared by the DLL and offline/launcher compiler. No native game calls.
#include "schema_INPUT01_v002.h"
#include <array>
#include <charconv>
#include <iterator>
#include <vector>
#include <string>
#include <map>
#include <set>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>

namespace kja_input {
constexpr int key_count = 263, mouse1 = 256, look = 261, wheel = 262;
enum Context { GUI, Action, Classic };
enum Owner { K2, JA, Bridge, Blocked };
inline std::string lower(std::string s) {
    for (auto& c : s) c = char(std::tolower((unsigned char)c));
    return s;
}
inline std::string trim(std::string s) {
    auto a = s.find_first_not_of(" \t\r\n");
    return a == s.npos ? "" : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
inline const char* context_name(int c) {
    return c == Action ? "Action" : c == Classic ? "Classic" : "GUI";
}
inline const char* owner_name(Owner o) {
    return o == JA ? "JA" : o == Bridge ? "Bridge" : o == Blocked ? "Blocked" : "K2";
}
struct Ini {
    std::map<std::string, std::map<std::string, std::string>> data;
    std::string error;
    bool read(const std::filesystem::path& p) {
        std::ifstream in(p);
        if (!in) {
            error = "cannot read " + p.u8string();
            return false;
        }
        std::string s, section;
        while (std::getline(in, s)) {
            s = trim(s);
            if (s.empty() || s[0] == ';' || s[0] == '#') continue;
            if (s[0] == '[' && s.back() == ']') {
                section = lower(trim(s.substr(1, s.size() - 2)));
                continue;
            }
            auto at = s.find('=');
            if (at == s.npos) continue;
            data[section][lower(trim(s.substr(0, at)))] = trim(s.substr(at + 1));
        }
        return true;
    }
    std::string get(const std::string& s, const std::string& k, const std::string& fallback = "") const {
        auto a = data.find(lower(s));
        if (a == data.end()) return fallback;
        auto b = a->second.find(lower(k));
        return b == a->second.end() ? fallback : b->second;
    }
};
inline int number(const std::string& s, int fallback = -1) {
    if (s.empty()) return fallback;
    char* e = nullptr;
    long n = strtol(s.c_str(), &e, 0);
    return e && !*e && n >= 0 && n <= 65535 ? int(n) : fallback;
}
// Native Keyboard writes decimal key codes, with 0 meaning unbound.
struct MenuKey {
    int dik;
    bool saved;
};
inline MenuKey menu_key(const Ini& game, const char* action) {
    const auto section = game.data.find("keymapping");
    if (section == game.data.end()) return {-1, false};
    const auto item = section->second.find(action);
    if (item == section->second.end()) return {-1, false};
    const auto& value = item->second;
    unsigned code = 0;
    const auto result = std::from_chars(value.data(), value.data() + value.size(), code);
    if (result.ec != std::errc{} || result.ptr != value.data() + value.size() || code >= std::size(native_dik))
        return {-2, true};
    if (code == 0) return {-1, true};
    return {native_dik[code] ? int(native_dik[code]) : -2, true};
}
inline bool function_key(int key) {
    return (key >= 0x3b && key <= 0x44) || key == 0x57 || key == 0x58;
}
inline std::string key_name(int k) {
    if (k >= 2 && k <= 10) return std::string(1, char('1' + k - 2));
    if (k == 11) return "0";
    if (k >= 0x10 && k <= 0x19) return std::string(1, "QWERTYUIOP"[k - 0x10]);
    if (k >= 0x1e && k <= 0x26) return std::string(1, "ASDFGHJKL"[k - 0x1e]);
    if (k >= 0x2c && k <= 0x32) return std::string(1, "ZXCVBNM"[k - 0x2c]);
    if (k >= 0x3b && k <= 0x44) return "F" + std::to_string(k - 0x3a);
    if (k == 0x57 || k == 0x58) return "F" + std::to_string(k - 0x57 + 11);
    if (k >= 256 && k <= 260) return "MOUSE" + std::to_string(k - 255);
    switch (k) {
        case -1: return "NONE";
        case 1: return "ESCAPE";
        case 0x0c: return "-";
        case 0x0d: return "=";
        case 0x0e: return "BACKSPACE";
        case 0x0f: return "TAB";
        case 0x1a: return "[";
        case 0x1b: return "]";
        case 0x1c: return "ENTER";
        case 0x1d: return "LCTRL";
        case 0x27: return "SEMICOLON";
        case 0x28: return "'";
        case 0x29: return "GRAVE";
        case 0x2a: return "LSHIFT";
        case 0x2b: return "\\";
        case 0x33: return ",";
        case 0x34: return ".";
        case 0x35: return "/";
        case 0x36: return "RSHIFT";
        case 0x37: return "KP_STAR";
        case 0x38: return "LALT";
        case 0x39: return "SPACE";
        case 0x3a: return "CAPSLOCK";
        case 0x45: return "NUMLOCK";
        case 0x46: return "SCROLLLOCK";
        case 0x47: return "KP_7";
        case 0x48: return "KP_8";
        case 0x49: return "KP_9";
        case 0x4a: return "KP_MINUS";
        case 0x4b: return "KP_4";
        case 0x4c: return "KP_5";
        case 0x4d: return "KP_6";
        case 0x4e: return "KP_PLUS";
        case 0x4f: return "KP_1";
        case 0x50: return "KP_2";
        case 0x51: return "KP_3";
        case 0x52: return "KP_0";
        case 0x53: return "KP_PERIOD";
        case 0x9c: return "KP_ENTER";
        case 0x9d: return "RCTRL";
        case 0xb5: return "KP_SLASH";
        case 0xb8: return "RALT";
        case 0xc5: return "PAUSE";
        case 0xc7: return "HOME";
        case 0xc8: return "UPARROW";
        case 0xc9: return "PGUP";
        case 0xcb: return "LEFTARROW";
        case 0xcd: return "RIGHTARROW";
        case 0xcf: return "END";
        case 0xd0: return "DOWNARROW";
        case 0xd1: return "PGDN";
        case 0xd2: return "INS";
        case 0xd3: return "DEL";
        case look: return "LOOK";
        case wheel: return "WHEEL";
        default: {
            char b[16];
            snprintf(b, sizeof(b), "DIK_%02X", k);
            return b;
        }
    }
}
inline int key_code(const std::string& s) {
    auto n = lower(trim(s));
    if (n == "none") return -1;
    for (int k = 1; k < key_count; ++k)
        if (lower(key_name(k)) == n) return k;
    if (n == "shift") return 0x2a;
    if (n == "ctrl") return 0x1d;
    if (n == "alt") return 0x38;
    return -2;
}
inline std::string ja_name(int k) {
    if (k == 0x2a || k == 0x36) return "SHIFT";
    if (k == 0x1d || k == 0x9d) return "CTRL";
    if (k == 0x38 || k == 0xb8) return "ALT";
    if (k == 0xb5) return "/";
    switch (k) {
        case 0x37: return "*";
        case 0x45: return "KP_NUMLOCK";
        case 0x47: return "KP_HOME";
        case 0x48: return "KP_UPARROW";
        case 0x49: return "KP_PGUP";
        case 0x4b: return "KP_LEFTARROW";
        case 0x4d: return "KP_RIGHTARROW";
        case 0x4f: return "KP_END";
        case 0x50: return "KP_DOWNARROW";
        case 0x51: return "KP_PGDN";
        case 0x52: return "KP_INS";
        case 0x53: return "KP_DEL";
    }
    return key_name(k);
}
struct Binding {
    std::string id, command;
    Owner owner;
    int key, contexts;
    int native = -1;
};
inline std::vector<Binding> defaults() {
    return {
        {"forward", "+forward", JA, 0x11, 6},
        {"back", "+back", JA, 0x1f, 6},
        {"left", "+moveleft", JA, 0x1e, 6},
        {"right", "+moveright", JA, 0x20, 6},
        {"jump", "+moveup", JA, 0x39, 6},
        {"crouch", "+movedown", JA, 0x2e, 6},
        {"walk", "+speed", JA, 0x2a, 6},
        {"attack", "+attack", JA, 256, 2},
        {"altattack", "+altattack", JA, 257, 2},
        {"look", "", JA, look, 2},
        {"freelook", "", JA, -1,
         2}, // FREELOOK02 admitted modifier; no attack binding; No default key (LALT is the special key)
        // Table::signature still hashes the LALT default unless the player binds free look (see load).
        {"forcewheel", "", Bridge, wheel, 2},
        {"forcenext", "forcenext", JA, -1, 2},
        {"forceprev", "forceprev", JA, -1, 2},
        {"forceuse", "+useforce", JA, -1, 2},
        {"style", "saberAttackCycle", JA, 0x42, 2},
        {"camera", "toggle cg_thirdPerson", JA, 0x41, 2},
        {"push", "force_throw", JA, -1, 2},
        {"pull", "force_pull", JA, -1, 2},
        {"speed", "force_speed", JA, -1, 2},
        {"sight", "force_sight", JA, -1, 2},
        {"heal", "force_heal", JA, -1, 2},
        {"grip", "+force_grip", JA, -1, 2},
        {"lightning", "+force_lightning", JA, -1, 2},
        {"drain", "+force_drain", JA, -1, 2},
        {"protect", "force_protect", JA, -1, 2},
        {"absorb", "force_absorb", JA, -1, 2},
        {"rage", "force_rage", JA, -1, 2},
        {"mindtrick", "force_distract", JA, -1, 2},
        // Saber key is consumed by the existing game-side saber gate; no weapon-select bind.
        {"saber", "", JA, 2, 2},
        {"interact", "", Bridge, -1, 6},
        {"targetprev", "", Bridge, 0x10, 2},
        {"targetnext", "", Bridge, 0x12, 2},
        {"cast", "", Bridge, 0x21, 2},
        {"pause", "", Bridge, 258, 7},
        {"toggle", "", Bridge, 0x44, 7},
        {"flourish", "", Bridge, 0x2d, 6},
        {"mdsprint", "", JA, 0x30, 2},
        {"mddash", "", JA, 0x1d, 2} // MDFEATURES: B / LCTRL, action-only bitmap controls
    };
}
inline bool replaced(const NativeAction& a, int c) {
    const auto id = std::string(a.id);
    if (c == GUI) return false;
    // These meanings are supplied by JA/bridge in gameplay. Their old keys cannot also drive K2.
    if (id == "action241" || id == "action242" || id == "action268" || id == "action280a" || id == "action280b" ||
        id == "action281a" || id == "action281b" || id == "action284a" || id == "action284b" || id == "action221")
        return true;
    return c == Action && (id == "action204" || id == "action205" || id == "action240" || id == "action208" ||
                           id == "action219" || id == "action220" || id == "action226");
}
struct Table {
    std::array<std::array<Owner, key_count>, 3> owners{};
    std::array<std::array<int, key_count>, 3> native_key{};
    std::array<std::array<int, key_count>, 3>
        native_action{}; // logical K2 dispatch when DIK would also fire a replaced action
    std::array<std::array<std::string, key_count>, 3> action{};
    std::vector<Binding> bindings;
    std::vector<std::string> diagnostics;
    bool valid = true;
    unsigned signature = 2166136261u;
    int special(const char* id) const {
        for (const auto& b : bindings)
            if (b.id == id) return b.key;
        return -1;
    }
    unsigned repeat_ms(int event, bool first) const {
        for (const auto& a : native_actions)
            if (number(std::string(a.id).substr(6)) == event) return first ? a.wait : a.rate;
        return 0;
    }
    void error(const std::string& s) {
        valid = false;
        diagnostics.push_back("ERROR " + s);
    }
    std::string report() const {
        std::ostringstream o;
        o << "INPUT01 " << (valid ? "READY" : "INVALID (K2 retains control)") << " signature=" << signature << "\n";
        for (const auto& d : diagnostics) o << d << '\n';
        for (int c = 0; c < 3; ++c)
            for (int k = 1; k < key_count; ++k)
                if (!action[c][k].empty())
                    o << context_name(c) << '\t' << key_name(k) << '\t' << owner_name(owners[c][k]) << '\t'
                      << action[c][k] << '\n';
        return o.str();
    }
    std::string binds() const {
        std::ostringstream o;
        o << "// INPUT01 generated; source signature " << signature << "\nunbindall\nset kja_input_signature \""
          << signature << "\"\nset kja_saber_dik \"" << special("saber") << "\"\n";
        o << "set kja_md_sprint_dik \"" << special("mdsprint") << "\"\nset kja_md_dash_dik \"" << special("mddash")
          << "\"\n";
        const int fk = special("freelook");
        const bool admitted = fk > 0 && fk < 256 && owners[Action][fk] == JA && action[Action][fk] == "freelook";
        o << "set kja_freelook02_dik \"" << (admitted ? fk : -1) << "\"\n";
        for (const char* id : {"gearuse", "gearnext", "gearreel", "gearmenu", "gearflight"})
            o << "set kja_" << id << "_key " << special(id) << "\n";
        o << "set kja_gearboost_key " << special("jump") << "\n";
        std::set<std::string> emitted;
        for (const auto& b : bindings)
            if (b.owner == JA && b.key >= 0) {
                bool routed = false;
                for (int c = 1; c <= 2; ++c) routed |= owners[c][b.key] == JA && action[c][b.key] == b.id;
                if (!routed) continue;
                if (b.key == wheel) {
                    o << "bind MWHEELUP \"forcenext\"\nbind MWHEELDOWN \"forceprev\"\n";
                    continue;
                }
                if (b.command.empty()) continue;
                const auto name = ja_name(b.key);
                if (emitted.insert(name).second) o << "bind " << name << " \"" << b.command << "\"\n";
            }
        return o.str();
    }
};
// Candidate-only post-resolve bitmap controls. An accepted key publishes no engine bind command.
inline int claim_mdcombat(Table& table, int key, const char* action, bool reserved, bool dead_freelook = false) {
    if (!table.valid || reserved || key < 12 || key >= 256 || key == 0x29 || key == 0xc5 ||
        key_name(key).rfind("DIK_", 0) == 0 || key == table.special("toggle"))
        return 0;
    const auto owner = table.owners[Action][key];
    const auto& prior = table.action[Action][key];
    const bool free = owner == K2 && prior.empty();
    const bool replaces_freelook = dead_freelook && owner == Blocked && prior == "replaced:Freelook";
    if ((!free && !replaces_freelook) || table.native_action[Action][key] >= 0) return 0;
    table.owners[Action][key] = JA;
    table.action[Action][key] = action;
    table.bindings.push_back({action, "", JA, key, 1 << Action});
    return key;
}

// 1 = free look default key for ONE resolve (the reported signature only); -2 = defaults.
inline int keysig57_freelook = -2;
inline unsigned keysig57_routed = 0;
inline bool keysig57_legacy = false;
inline std::string keysig57_freelook_dropped; // [bind.freelook] value ignored by the last main resolve (empty = none)
inline Table resolve(const Ini& config, const Ini& game) {
    Table t;
    t.bindings = defaults();
    if (keysig57_freelook >= -1)
        for (auto& b : t.bindings)
            if (b.id == "freelook") b.key = keysig57_freelook;
    if (keysig57_freelook < -1) keysig57_freelook_dropped.clear(); // Main resolve only
    for (int c = 0; c < 3; ++c)
        for (int k = 0; k < key_count; ++k) {
            t.native_key[c][k] = k;
            t.native_action[c][k] = -1;
        }
    if (config.get("keymap", "version") != "1")
        t.error("[keymap] version=1 required; legacy physical INI must be migrated explicitly");
    // Native actions retain their physical keys. Relocation uses buffered DIK translation, never writes swkotor2.ini.
    std::array<std::array<std::vector<std::string>, key_count>, 3> claims;
    std::array<std::array<bool, key_count>, 3> occupied{};
    for (const auto& a : native_actions) {
        if (a.disabled) continue;
        int n = number(game.get("Keymapping", a.id), a.code);
        if (n < 0 || n >= 110) {
            t.error(std::string(a.id) + " unknown K2 key code");
            continue;
        }
        int k = int(native_dik[n]);
        if (!k) continue;
        auto replacement = config.get(std::string("bind.") + a.id, "key", "inherit");
        int physical = k;
        if (lower(replacement) != "inherit") {
            if (config.get(std::string("bind.") + a.id, "confirmed") != "1")
                t.error(std::string(a.id) + " relocation requires confirmed=1");
            else {
                physical = key_code(replacement);
                if (physical < 1 || physical >= 256)
                    t.error(std::string(a.id) + " K2 relocation must be a keyboard key");
            }
        }
        for (int c = 0; c < 3; ++c) {
            bool active = c == GUI ? (a.gui || a.dialog) : a.pc;
            if (!active) continue;
            if (replaced(a, c)) {
                if (t.action[c][k].empty()) {
                    t.owners[c][k] = Blocked;
                    t.action[c][k] = "replaced:" + std::string(a.name);
                }
                continue;
            }
            if (physical < 1 || physical >= 256) continue;
            const int destination = c == GUI ? k : physical;
            if (destination != k && !occupied[c][k]) {
                t.owners[c][k] = Blocked;
                t.action[c][k] = "relocated:" + std::string(a.name);
            }
            claims[c][destination].push_back(std::string(a.id) + ":" + a.name);
            if (claims[c][destination].size() > 1 && c != GUI)
                t.error(std::string(context_name(c)) + " multiple K2 actions at " + key_name(destination));
            occupied[c][destination] = true;
            t.owners[c][destination] = K2;
            t.native_key[c][destination] = k;
            t.action[c][destination] = std::string(a.id) + ":" + a.name;
            if (c != GUI) {
                bool shares_replaced = false;
                for (const auto& other : native_actions)
                    if (!other.disabled && other.pc && replaced(other, c)) {
                        int code = number(game.get("Keymapping", other.id), other.code);
                        if (code >= 0 && code < 110 && int(native_dik[code]) == k) shares_replaced = true;
                    }
                if (destination != k || shares_replaced) {
                    int event = number(std::string(a.id).substr(6));
                    if (event < 0)
                        t.error(std::string(a.id) + " cannot dispatch a scaled action directly");
                    else
                        t.native_action[c][destination] = event;
                }
            }
        }
    }
    for (auto& b : t.bindings) {
        const auto sec = "bind." + b.id;
        auto value = config.get(sec, "key", key_name(b.key));
        int key = key_code(value);
        if (b.id == "freelook" &&
            key != -1) { // LALT (no confirm) / RALT (confirmed=1) only, as the launcher's kja_keys table
            if (key == 0x38 || (key == 0xb8 && config.get(sec, "confirmed") == "1"))
                b.key = key; // admitted: no relocation confirm below
            else {
                keysig57_freelook_dropped = value.empty() ? std::string("(empty)") : value;
                b.key = -1;
                continue;
            } // unbound, JR01 logs once
        }
        if (key == -2) {
            t.error(b.id + " invalid physical key " + value);
            continue;
        }
        if (key != b.key && config.get(sec, "confirmed") != "1") {
            t.error(b.id + " relocation requires confirmed=1");
            continue;
        }
        auto own = config.get(sec, "owner", owner_name(b.owner));
        if (lower(own) != lower(owner_name(b.owner))) t.error(b.id + " owner cannot change");
        auto ctx = config.get(sec, "contexts");
        const std::string expected = b.contexts == 7   ? "Action,Classic,GUI"
                                     : b.contexts == 6 ? "Action,Classic"
                                                       : "Action";
        if (!ctx.empty() && lower(ctx) != lower(expected)) t.error(b.id + " contexts must be " + expected);
        b.key = key;
        if (key < 0) {
            if (b.owner == Bridge && b.id != "interact") t.error(b.id + " is required");
            continue;
        }
        if ((b.id == "look" && key != look) || (b.id == "forcewheel" && key != wheel) ||
            (key == look && b.id != "look") || (key == wheel && b.id != "forcewheel")) {
            t.error(b.id + " Look/Wheel are device axes, not bindable buttons");
            continue;
        }
        if (b.id == "freelook" && key >= 256) {
            t.error("freelook requires a keyboard key");
            continue;
        } // (was LALT / RALT only)
        if (key == 1 || key == 0x29) {
            t.error(b.id + " Esc and console stay K2");
            continue;
        }
        if (key_name(key).rfind("DIK_", 0) == 0) {
            t.error(b.id + " unsupported physical key");
            continue;
        }
        if (b.owner == JA && (key_name(key).rfind("DIK_", 0) == 0 || key == 0xc5)) {
            t.error(b.id + " key is not supported by the JA DIK adapter");
            continue;
        }
        if ((b.id == "toggle" || b.id == "interact" || b.id == "flourish" || b.id == "saber" || b.id == "mdsprint" ||
             b.id == "mddash") &&
            key >= 256)
            t.error(b.id + " requires a keyboard key");
        if (b.id == "flourish" && key != 0x2d)
            t.error("live FLOURISH adapter requires X; relocation is not supported yet");
        for (int c = 0; c < 3; ++c)
            if (b.contexts & (1 << c)) {
                // GUI's mouse3 is consumed only for a native player-pause; menu/dialogue sees native input.
                if (occupied[c][key]) {
                    std::string suggestion = "NONE";
                    for (int f = 0x3b; f <= 0x58; ++f) {
                        bool planned = false;
                        for (const auto& later : t.bindings)
                            if (later.contexts & (1 << c))
                                planned |= key_code(config.get("bind." + later.id, "key", key_name(later.key))) == f;
                        if (!planned && !occupied[c][f] && t.action[c][f].empty() && key_name(f).rfind("F", 0) == 0) {
                            suggestion = key_name(f);
                            break;
                        }
                    }
                    t.diagnostics.push_back("CONFLICT " + std::string(context_name(c)) + " " + key_name(key) + " " +
                                            t.action[c][key] + " / " + b.id + "; K2/first owner wins; suggested " +
                                            b.id + "=" + suggestion + " with confirmed=1");
                    if (b.owner == Bridge) t.error("required bridge action " + b.id + " has a conflict");
                    continue;
                }
                if (t.owners[c][key] == Blocked)
                    t.diagnostics.push_back("RESOLVED " + std::string(context_name(c)) + " " + key_name(key) + " " +
                                            t.action[c][key] + " -> " + b.id + "; native physical event masked");
                t.owners[c][key] = b.owner;
                t.action[c][key] = b.id;
                occupied[c][key] = true;
            }
    }
    // Unknown sections are errors, so a typo cannot silently discard an intended fix.
    for (const auto& s : config.data) {
        if (s.first == "keymap") continue;
        bool known = false;
        for (const auto& b : t.bindings) known |= s.first == "bind." + b.id;
        for (const auto& a : native_actions) known |= s.first == std::string("bind.") + a.id;
        if (!known) t.error("unknown section " + s.first);
        for (const auto& entry : s.second)
            if (entry.first != "key" && entry.first != "owner" && entry.first != "contexts" &&
                entry.first != "confirmed")
                t.error("unknown field " + s.first + "." + entry.first);
    }
    // A logical K2 dispatch is also masked from the physical native stream; the game-thread adapter invokes it once. JA
    // merges modifier keys into one key name: reject different commands on aliases.
    std::map<std::string, std::string> commands;
    for (const auto& b : t.bindings)
        if (b.key >= 0 && b.owner == JA && !b.command.empty()) {
            auto n = ja_name(b.key);
            if (commands.count(n) && commands[n] != b.command) t.error("JA alias collision on " + n);
            commands[n] = b.command;
        }
    // GUI is native regardless of gameplay meaning; only global bridge toggle/pause are special.
    for (int k = 1; k < key_count; ++k)
        if (t.owners[GUI][k] != Bridge) t.owners[GUI][k] = K2;
    t.owners[GUI][1] = t.owners[GUI][0x29] = K2;
    if (t.special("pause") >= 0)
        t.owners[GUI][t.special("pause")] = K2; // only native player-pause has an explicit runtime unpause override
    for (int c = 0; c < 3; ++c)
        for (int k = 0; k < key_count; ++k) {
            const auto s = std::to_string(c) + "," + std::to_string(k) + "," + std::to_string(t.owners[c][k]) + "," +
                           std::to_string(t.native_key[c][k]) + "," + std::to_string(t.native_action[c][k]) + "," +
                           t.action[c][k];
            for (unsigned char ch : s) {
                t.signature ^= ch;
                t.signature *= 16777619u;
            }
        }
    return t;
}
inline Table load(const std::filesystem::path& config, const std::filesystem::path& game,
                  Ini* game_snapshot = nullptr) {
    Ini a, b;
    bool ok = a.read(config), ok2 = b.read(game);
    auto t = resolve(a, b);
    // JA runs the kja_binds.cfg the launcher deploys from its own kja_keys_INPUT01 compiler (pre-KEYALT57 table: free
    // look default LALT). Routing keeps the KEYALT57 table; only the REPORTED signature is the deployed table's, and
    // only while the player has not bound free look.
    keysig57_routed = t.signature;
    keysig57_legacy = false;
    if (t.valid && a.get("bind.freelook", "key").empty()) {
        keysig57_freelook = 0x38;
        const auto legacy = resolve(a, b);
        keysig57_freelook = -2;
        if (legacy.valid) {
            t.signature = legacy.signature;
            keysig57_legacy = true;
        }
    }
    if (game_snapshot) *game_snapshot = b;
    if (!ok) t.error(a.error);
    if (!ok2) t.error(b.error);
    return t;
}

// Releases precede context changes and physical holds never turn into presses in a new owner/context.
struct Latch {
    bool prior[key_count]{}, blocked[key_count]{};
    int context = -1;
    void sample(int c, const bool* physical, bool* effective) {
        const bool change = c != context;
        for (int k = 0; k < key_count; ++k) {
            if (!physical[k])
                blocked[k] = false;
            else if (change && prior[k])
                blocked[k] = true;
            effective[k] = physical[k] && !blocked[k];
            prior[k] = physical[k];
        }
        context = c;
    }
};
// Pure fallback cone scorer, used by native Interact and offline geometric tests.
inline float cone_score(const float* eye, const float* forward, const float* player, const float* target) {
    float norm = 0, dist = 0, along = 0, len = 0;
    for (int i = 0; i < 3; ++i) {
        if (!std::isfinite(eye[i]) || !std::isfinite(forward[i]) || !std::isfinite(player[i]) ||
            !std::isfinite(target[i]))
            return -1;
        norm += forward[i] * forward[i];
        float d = target[i] - player[i];
        dist += d * d;
        float v = target[i] - eye[i];
        along += v * forward[i];
        len += v * v;
    }
    if (norm < .25f || norm > 4.f || dist > 100.f) return -1;
    along /= std::sqrt(norm);
    if (along <= 0) return -1;
    float perp = std::sqrt(std::max(0.f, len - along * along));
    if (perp > along * .364f && perp > .65f) return -1;
    return std::sqrt(dist); // nearest usable object inside a 20-degree camera cone
}
}

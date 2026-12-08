#pragma once
// CPU-only item table, filtering, completion and hit testing. No game or GL dependencies.
#include "devcon_core_DEVCON01_v001.h"
namespace kja_console02 {
struct Item {
    std::string resref, name, category, icon, stat;
    int base = 0, stack = 0, page = 0, cell = 0;
};
inline std::vector<std::string> fields(const std::string& line) {
    std::vector<std::string> out;
    size_t a = 0;
    for (;;) {
        const auto b = line.find('\t', a);
        out.push_back(line.substr(a, b - a));
        if (b == line.npos) break;
        a = b + 1;
    }
    return out;
}
inline bool item_line(const std::string& line, Item& i) {
    auto f = fields(line);
    if (f.size() != 11 || !kja_devcon::resref(f[0]) || f[1].empty() || f[1].size() > 1024 || f[3].size() > 64 ||
        f[8].size() > 1024)
        return false;
    if (!kja_devcon::integer(f[2], 0, 65535, i.base) || !kja_devcon::integer(f[4], 0, 65535, i.stack) ||
        !kja_devcon::integer(f[6], 0, 31, i.page) || !kja_devcon::integer(f[7], 0, 1023, i.cell))
        return false;
    i.resref = kja_devcon::lower(f[0]);
    i.name = f[1];
    i.category = f[3];
    i.icon = f[5];
    i.stat = f[8];
    return true;
}
inline bool match(const Item& i, const std::string& category, const std::string& filter) {
    if (!category.empty() && i.category != category) return false;
    const auto q = kja_devcon::lower(filter);
    return q.empty() || kja_devcon::lower(i.name + " " + i.resref + " " + i.stat).find(q) != std::string::npos;
}
inline const char* categories[] = {
    "All items",     "Lightsabers",        "Saber crystals and parts",       "Blasters", "Melee",
    "Armour",        "Robes and clothing", "Belts gloves implants headgear", "Upgrades", "Medical stims grenades mines",
    "Quest and misc"};
inline const char* force_names[] = {"heal",    "jump",      "speed",      "push",         "pull",         "mindtrick",
                                    "grip",    "lightning", "saberthrow", "saberdefense", "saberoffense", "rage",
                                    "protect", "absorb",    "drain",      "see",          "all",          "reset"};
struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    bool hit(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};
inline std::vector<std::string> complete(const std::string& line, size_t cursor, const std::vector<Item>& items) {
    const auto prefix = line.substr(0, std::min(cursor, line.size()));
    const auto p = kja_devcon::parse(prefix);
    if (!p.error.empty()) return {};
    const bool trailing = !prefix.empty() && prefix.back() == ' ';
    const auto arg = trailing ? p.words.size() : p.words.empty() ? 0 : p.words.size() - 1;
    const auto word = trailing || p.words.empty() ? std::string() : kja_devcon::lower(p.words.back());
    std::vector<std::string> pool;
    if (arg == 0) {
        for (const auto& r : kja_console01::rows) pool.push_back(r.name);
        for (const char* s : {"items", "killall",  "clear", "heal",   "fp",    "credits", "xp",      "tame",
                              "tp",    "hud",      "speed", "unlock", "align", "party",   "modules", "npc",
                              "jka",   "renderer", "log",   "global", "bind",  "unbind"})
            pool.push_back(s);
    } else if (!p.words.empty()) {
        const auto cmd = kja_devcon::lower(p.words[0]);
        if (cmd == "give" && arg == 1) {
            for (const auto& i : items)
                if (word.empty() || kja_devcon::lower(i.name).find(word) != std::string::npos ||
                    i.resref.compare(0, word.size(), word) == 0)
                    pool.push_back(i.resref);
        } else if (cmd == "spawn" && arg == 1) {
            for (const auto& r : kja_console01::spawns) {
                pool.push_back(r.name);
                pool.push_back(r.utc);
            }
        } else if (cmd == "setforce" && arg == 1) {
            for (auto s : force_names) pool.push_back(s);
        } else if (cmd == "setforce" && arg == 2)
            pool = {"0", "1", "2", "3"};
        else if (cmd == "spawn" && arg == 2)
            pool = {"1", "2", "3", "4", "5", "6", "7"};
        else if (cmd == "give" && arg == 2)
            pool = {"1", "5", "10", "99"};
        else if ((cmd == "bind" || cmd == "unbind") && arg == 1) {
            for (int n = 1; n <= 12; ++n) pool.push_back("F" + std::to_string(n));
        } else if (cmd == "bind" && arg >= 2) {
            std::string child;
            for (size_t n = 2; n < p.words.size(); ++n) {
                if (n > 2) child += ' ';
                child += p.words[n];
            }
            if (trailing) child += ' ';
            return complete(child, child.size(), items);
        } else if (cmd == "hud" && arg == 1)
            pool = {"0", "1"};
        else if (cmd == "party" && arg == 1)
            pool = {"add", "remove"};
        else if (cmd == "help" && arg == 1)
            return complete(word, word.size(), items);
    }
    std::vector<std::string> out;
    for (const auto& s : pool)
        if ((!p.words.empty() && kja_devcon::lower(p.words[0]) == "give" && arg == 1) ||
            kja_devcon::lower(s).compare(0, word.size(), word) == 0)
            out.push_back(s);
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}
inline const char* unavailable(const std::string& cmd) {
    if (cmd == "tame")
        return "NOT DONE: needs generation-checked crosshair target routed to the existing Beast Confusion native tame cast";
    // "tp <x y z|tag|back>" is DEVCON01's implemented command; the crosshair variant stays unbuilt
    if (cmd == "hud") return "NOT DONE: needs a qualified native HUD visibility setter and prior-state restoration";
    if (cmd == "speed") return "NOT DONE: needs coordinated K2/JA movement multiplier and scope restoration";
    if (cmd == "unlock") return "NOT DONE: needs qualified door/container first-solid targeting and native lock setter";
    if (cmd == "align") return "NOT DONE: needs qualified K2 alignment setter and readback";
    if (cmd == "party") return "NOT DONE: needs qualified K2 party add/remove path with native lifecycle handling";
    return nullptr;
}
inline std::string help(const std::string& line) {
    const auto p = kja_devcon::parse(line);
    if (p.words.empty()) return "F6 console - type help, items, spawn";
    const auto cmd = kja_devcon::lower(p.words[0]);
    if (cmd == "fp") return "fp max | fp <0..5000> | fp reset | fp inf 0|1";
    if (cmd == "givepower") return "givepower <name|id|all> | Tab: inspected player Force powers";
    if (cmd == "takepower") return "takepower <name|id> | NOT DONE: no native removal qualified";
    if (cmd == "heal") return "heal | heal auto 0|1 | current player and active party HP/FP";
    if (cmd == "xp") return "xp <0..50000000> | add native XP, manual level-up";
    if (cmd == "level") return "level <1..50> | loaded EXPTABLE threshold, manual level-up";
    if (cmd == "credits") return "credits <0..10000000> | add native credits with readback";
    if (cmd == "bind") return "bind <unused F1..F12> <console command> | stored in the bounded history file";
    if (cmd == "unbind") return "unbind <F1..F12> | removes a persistent binding";
    if (cmd == "items") return "items | filter by name/resref, click gives 1, Shift gives 5, Ctrl prints resref";
    if (cmd == "spawn") return "spawn [name [1..7]] | no argument opens the spawn browser";
    if (cmd == "give") return "give <resref or quoted display name> [1..99] | Tab suggests installed items";
    if (cmd == "killall") return "killall | K2 EffectDeath on all live hostile creatures in the current area";
    if (cmd == "clear") return "clear | remove only tracked console spawns from this area and incarnation";
    if (auto s = unavailable(cmd)) return s;
    if (const auto* r = kja_console01::find(cmd)) return r->usage;
    if (const auto* r = kja_devcon::find(cmd)) return r->usage;
    return "help | unknown commands remain subject to CONSOLE01 restrictions";
}
} // namespace kja_console02

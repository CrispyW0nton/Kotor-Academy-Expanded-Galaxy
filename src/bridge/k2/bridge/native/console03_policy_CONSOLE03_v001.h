#pragma once
// Value-only policy and menu descriptions; safe for completion/UI callers.
namespace kja_console03 {
inline bool owns(const std::string& s) {
    return s == "fp" || s == "givepower" || s == "takepower" || s == "heal" || s == "xp" || s == "level" ||
           s == "credits";
}
inline std::string token(const std::string& s) {
    std::string out;
    for (unsigned char c : s) {
        if (c >= 'A' && c <= 'Z') c += 32;
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
            out += char(c);
        else if (!out.empty() && out.back() != '_')
            out += '_';
    }
    if (!out.empty() && out.back() == '_') out.pop_back();
    return out;
}
inline const Power* power(const std::string& query, bool& ambiguous) {
    int id = -1;
    const bool number = kja_devcon::integer(query, 0, 65535, id);
    const auto q = token(query);
    const Power* found = nullptr;
    ambiguous = false;
    for (const auto& p : powers) {
        const std::string label = p.label;
        const auto shortlabel = label.compare(0, 12, "force_power_") == 0 ? label.substr(12) : label;
        if ((number && id == p.id) || (!number && (q == label || q == shortlabel || q == p.token))) {
            if (found && found != &p) ambiguous = true;
            found = &p;
        }
    }
    return ambiguous ? nullptr : found;
}
inline const char* help(const std::string& cmd) {
    if (cmd == "fp") return "fp max | fp <0..5000> (bonus above original) | fp reset | fp inf 0|1 (1 Hz refill lease)";
    if (cmd == "givepower")
        return "givepower <name|id|all> | Tab: installed player powers; native K2 learning, not JA levels";
    if (cmd == "takepower")
        return "takepower <name|id> | NOT DONE: no removal handler qualified; learned powers are permanent in memory";
    if (cmd == "heal")
        return "heal | heal auto 0|1 | full HP/FP for living current player and active party in this area";
    if (cmd == "xp")
        return "xp <0..50000000> | add XP to current player, bounded final total; open the level-up screen yourself";
    if (cmd == "level") return "level <1..50> | raise XP to loaded exptable threshold; never auto-level or reduce XP";
    if (cmd == "credits") return "credits <0..10000000> | add credits; final native balance capped at 1000000000";
    return nullptr;
}
struct Button {
    const char* title;
    const char* command;
};
inline const Button buttons[] = {{"God (K2 toggle)", "god"},
                                 {"Noclip (JA toggle)", "noclip"},
                                 {"Kill crosshair target", "kill"},
                                 {"Kill all hostiles (K2)", "killall"},
                                 {"Clear console spawns (K2)", "clear"},
                                 {"FP: restore maximum", "fp max"},
                                 {"FP: +500 bonus maximum", "fp 500"},
                                 {"FP: restore original bonus", "fp reset"},
                                 {"FP refill: ON (1 Hz)", "fp inf 1"},
                                 {"FP refill: OFF", "fp inf 0"},
                                 {"Practice saber forms", "giveforms saber"},
                                 {"Practice Force forms", "giveforms force"},
                                 {"Practice all forms", "giveforms all"},
                                 {"Remove saber forms", "takeforms saber"},
                                 {"Remove Force forms", "takeforms force"},
                                 {"Next saber form (])", "formnext saber"},
                                 {"Previous saber form ([)", "formprev saber"},
                                 {"Teach all player Force powers", "givepower all"},
                                 {"Max Force (K2 + JA)", "@maxforce"},
                                 {"Heal player + party (HP/FP)", "heal"},
                                 {"Auto heal: ON (1 Hz)", "heal auto 1"},
                                 {"Auto heal: OFF", "heal auto 0"},
                                 {"XP: add 1000", "xp 1000"},
                                 {"Level 50 XP (manual level-up)", "level 50"},
                                 {"Credits: add 1000", "credits 1000"},
                                 {"Take power [NOT DONE]", "takepower heal"},
                                 {"Tame [NOT DONE]", "tame"},
                                 {"TP [NOT DONE]", "tp"},
                                 {"HUD off [NOT DONE]", "hud 0"},
                                 {"HUD on [NOT DONE]", "hud 1"},
                                 {"Speed 1.5 [NOT DONE]", "speed 1.5"},
                                 {"Unlock [NOT DONE]", "unlock"},
                                 {"Align 100 [NOT DONE]", "align 100"},
                                 {"Party add [NOT DONE]", "party add tag"},
                                 {"Party remove [NOT DONE]", "party remove tag"}};
inline std::vector<std::string> completion(const std::string& line, size_t cursor) {
    const auto prefix = line.substr(0, std::min(cursor, line.size()));
    const auto p = kja_devcon::parse(prefix);
    if (p.words.empty() || !p.error.empty()) return {};
    const bool trailing = !prefix.empty() && prefix.back() == ' ';
    const auto cmd = kja_devcon::lower(p.words[0]);
    const size_t arg = trailing ? p.words.size() : p.words.size() - 1;
    const auto word = trailing ? std::string() : token(p.words.back());
    std::vector<std::string> pool, out;
    if (arg == 0)
        pool = {"fp",       "givepower", "takepower", "giveforms", "takeforms", "formnext",
                "formprev", "heal",      "xp",        "level",     "credits"};
    else if ((cmd == "giveforms" || cmd == "takeforms" || cmd == "formnext" || cmd == "formprev") && arg == 1)
        pool = {"saber", "force", "all"};
    else if ((cmd == "givepower" || cmd == "takepower") && arg == 1) {
        if (cmd == "givepower") pool.push_back("all");
        for (const auto& r : powers) {
            pool.push_back(r.label);
            pool.push_back(r.token);
            pool.push_back(std::to_string(r.id));
        }
    } else if (cmd == "fp" && arg == 1)
        pool = {"max", "reset", "inf", "0", "500", "1000", "5000"};
    else if (cmd == "heal" && arg == 1)
        pool = {"auto"};
    else if (arg == 2 && ((cmd == "fp" && kja_devcon::lower(p.words[1]) == "inf") ||
                          (cmd == "heal" && kja_devcon::lower(p.words[1]) == "auto")))
        pool = {"0", "1"};
    else if (cmd == "level" && arg == 1)
        pool = {"1", "10", "20", "30", "40", "50"};
    for (const auto& s : pool)
        if (s.compare(0, word.size(), word) == 0) out.push_back(s);
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}
}

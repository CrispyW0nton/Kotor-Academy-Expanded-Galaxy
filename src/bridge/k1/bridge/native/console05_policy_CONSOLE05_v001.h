#pragma once
// Pure policy for K2's own console commands in the F6 console. No native calls, no game memory. Name grammar follows
// K2's interpreter ExecuteConsoleLine (004752A0): leading blanks skipped, a leading quote becomes a blank, the command
// name ends at a blank or '=', then every run of blanks and '=' is skipped and the rest is the argument text.
#include "devcon_core_DEVCON01_v001.h"
#include <cstdint>
#include "console05_table_CONSOLE05_v001.h"
#include <climits>
#include <cstring>
namespace kja_console05 {
inline const Native* find(const std::string& name) {
    const auto key = kja_devcon::lower(name);
    for (const auto& n : natives)
        if (key == n.name) return &n;
    return nullptr;
}
// ConsoleFindCommand (00475020) compares with strcmp: the registry check uses the exact spelling.
inline const Native* exact(const char* name) {
    for (const auto& n : natives)
        if (!strcmp(name, n.name)) return &n;
    return nullptr;
}
struct Split {
    bool k2 = false;
    std::string name, args;
};
inline Split split(const std::string& line) {
    Split s;
    size_t i = 0;
    const size_t n = line.size();
    auto blanks = [&]() {
        while (i < n && (line[i] == ' ' || line[i] == '\t')) ++i;
    };
    auto word = [&]() {
        const size_t a = i;
        while (i < n && line[i] != ' ' && line[i] != '=') ++i;
        return line.substr(a, i - a);
    };
    blanks();
    if (i < n && line[i] == '"') {
        ++i;
        blanks();
    }
    std::string first = word();
    if (kja_devcon::lower(first) == "k2" && (i >= n || line[i] == ' ')) {
        s.k2 = true;
        blanks();
        first = word();
    }
    s.name = first;
    while (i < n && (line[i] == ' ' || line[i] == '=')) ++i;
    s.args = line.substr(i);
    while (!s.args.empty() &&
           (s.args.back() == ' ' || s.args.back() == '\t' || s.args.back() == '\r' || s.args.back() == '\n'))
        s.args.pop_back();
    return s;
}
// The text handed to K2: the registered (lower-case) name plus the argument text exactly as typed.
inline std::string canonical(const Native& n, const std::string& args) {
    return args.empty() ? std::string(n.name) : std::string(n.name) + " " + args;
}
// Bracket groups make K2's interpreter run a nested line; the bridge also owns a registered "kja" entry, so nested text
// is refused.
inline bool nested(const std::string& line) {
    return line.find('[') != std::string::npos || line.find(']') != std::string::npos;
}
inline std::string usage(const Native& n) {
    return std::string(n.name) + (n.args[0] ? std::string(" ") + n.args : std::string());
}
inline std::string help_line(const Native& n) {
    return "K2 native " + usage(n) + ": " + n.effect +
           " (needs EnableCheats=1 in swkotor2.ini; marks the save CHEATUSED like the stock console)";
}
inline const char* k2_usage() {
    return "k2 <K2 command> [arguments] | k2 list | runs K2's own console command through K2's own handler, exactly as the stock console; custom commands with the same name keep the bare name (heal, warp)";
}
inline std::vector<std::string> complete(const std::string& line, size_t cursor) {
    std::vector<std::string> out;
    const auto prefix = line.substr(0, std::min(cursor, line.size()));
    if (prefix.find_first_of("[]\"=") != std::string::npos) return out;
    size_t start = prefix.find_first_not_of(' ');
    if (start == std::string::npos) start = prefix.size();
    const auto rest = prefix.substr(start);
    const auto space = rest.find(' ');
    if (space == std::string::npos) {
        const auto w = kja_devcon::lower(rest);
        for (const auto& n : natives)
            if (std::string(n.name).compare(0, w.size(), w) == 0) out.emplace_back(n.name);
        if (std::string("k2").compare(0, w.size(), w) == 0) out.emplace_back("k2");
        return out;
    }
    if (kja_devcon::lower(rest.substr(0, space)) != "k2") return out;
    const auto tail = rest.substr(space);
    const auto at = tail.find_first_not_of(' ');
    const auto w = kja_devcon::lower(at == std::string::npos ? std::string() : tail.substr(at));
    if (w.find(' ') != std::string::npos) return out;
    for (const auto& n : natives)
        if (std::string(n.name).compare(0, w.size(), w) == 0) out.emplace_back(n.name);
    if (std::string("list").compare(0, w.size(), w) == 0) out.emplace_back("list");
    return out;
}
} // namespace kja_console05

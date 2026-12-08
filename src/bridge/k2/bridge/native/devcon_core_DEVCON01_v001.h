#pragma once
// CPU-testable DEVCON01 policy. No platform or game memory dependencies.
#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <string>
#include <vector>
namespace kja_devcon {
constexpr size_t max_line = 499, max_scrollback = 512;
inline std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c += 32;
    return s;
}
inline bool resref(const std::string& s) {
    if (s.empty() || s.size() > 16) return false;
    for (char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}
inline bool real(const std::string& s, float& v) {
    if (s.empty()) return false;
    char* e = nullptr;
    errno = 0;
    v = strtof(s.c_str(), &e);
    return e == s.c_str() + s.size() && !errno && std::isfinite(v) && std::abs(v) <= 1000000;
}
inline bool integer(const std::string& s, int lo, int hi, int& v) {
    if (s.empty()) return false;
    char* e = nullptr;
    errno = 0;
    long x = strtol(s.c_str(), &e, 10);
    if (errno || e != s.c_str() + s.size() || x < lo || x > hi) return false;
    v = int(x);
    return true;
}
struct Parsed {
    std::vector<std::string> words;
    std::string error;
};
inline Parsed parse(const std::string& line) {
    Parsed p;
    if (line.size() > max_line) {
        p.error = "line exceeds 499 bytes";
        return p;
    }
    std::string w;
    bool quote = false, token = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if ((unsigned char)c < 32 || c == 127) {
            p.error = "control character";
            return p;
        }
        if (c == '"') {
            quote = !quote;
            token = true;
            continue;
        }
        if (c == '\\' && i + 1 < line.size() && (line[i + 1] == '"' || line[i + 1] == '\\')) {
            w += line[++i];
            token = true;
            continue;
        }
        if (c == ' ' && !quote) {
            if (token) {
                p.words.push_back(w);
                w.clear();
                token = false;
            }
        } else {
            w += c;
            token = true;
        }
    }
    if (quote) {
        p.error = "unterminated quote";
        return p;
    }
    if (token) p.words.push_back(w);
    return p;
}
enum class Id {
    help,
    where,
    tp,
    warp,
    modules,
    npc,
    spawn,
    give,
    jka,
    renderer,
    shot,
    log,
    global,
    exec,
    native,
    noclip,
    god,
    kill,
    setforce
};
struct Command {
    Id id;
    const char* name;
    unsigned min, max;
    const char* usage;
    bool mutates;
};
inline constexpr Command commands[] = {
    {Id::help, "help", 0, 1, "help [command]", false},
    {Id::where, "where", 0, 0, "where", false},
    {Id::noclip, "noclip", 0, 0, "noclip", true},
    {Id::god, "god", 0, 0, "god", true},
    {Id::kill, "kill", 0, 0, "kill (crosshair target)", true},
    {Id::setforce, "setforce", 1, 2, "setforce <power|all> <0..3> | setforce reset", true},
    {Id::tp, "tp", 1, 3, "tp <x y z|tag|back>", true},
    {Id::warp, "warp", 1, 2, "warp <module> [waypoint]", true},
    {Id::modules, "modules", 0, 1, "modules [filter]", false},
    {Id::npc, "npc", 0, 1, "npc [radius 0.1..100]", false},
    {Id::spawn, "spawn", 1, 2, "spawn <template> [1..32]", true},
    {Id::give, "give", 1, 2, "give <item> [1..99]", true},
    {Id::jka, "jka", 0, 1, "jka [status|on|off]", true},
    {Id::renderer, "renderer", 0, 1, "renderer [status|remaster|original]", true},
    {Id::shot, "shot", 0, 64, "shot [note]", false},
    {Id::log, "log", 1, 2, "log <bridge|renderer|ja> [1..100]", false},
    {Id::global, "global", 2, 3, "global <get|set> <name> [value]", true},
    {Id::exec, "exec", 1, 2, "exec <script> [target tag]", true}};
inline const Command* find(const std::string& name) {
    for (const auto& c : commands)
        if (name == c.name) return &c;
    return nullptr;
}
inline const Command* identify(const std::string& s) {
    const auto i = s.find_first_not_of(" \t");
    if (i == s.npos) return nullptr;
    const auto e = s.find_first_of(" \t", i);
    return find(lower(s.substr(i, e - i)));
}
inline std::string validate(const Parsed& p) {
    if (!p.error.empty()) return p.error;
    if (p.words.empty()) return "";
    const auto c = find(lower(p.words[0]));
    if (!c) return "";
    const auto n = p.words.size() - 1;
    if (n < c->min || n > c->max) return c->usage;
    auto a = [&](size_t i) { return lower(p.words[i]); };
    int k = 0;
    float f = 0;
    switch (c->id) {
        case Id::tp:
            if (n == 3) {
                for (size_t i = 1; i <= 3; ++i)
                    if (!real(p.words[i], f)) return c->usage;
            } else if (n != 1 || (!resref(p.words[1]) && a(1) != "back"))
                return c->usage;
            break;
        case Id::npc:
            if (n && (!real(p.words[1], f) || f < .1f || f > 100)) return c->usage;
            break;
        case Id::spawn:
        case Id::give:
            if (!resref(p.words[1]) || (n == 2 && !integer(p.words[2], 1, c->id == Id::spawn ? 32 : 99, k)))
                return c->usage;
            break;
        case Id::warp:
            if (!resref(p.words[1]) || (n == 2 && !resref(p.words[2]))) return c->usage;
            break;
        case Id::jka:
            if (n && a(1) != "status" && a(1) != "on" && a(1) != "off") return c->usage;
            break;
        case Id::renderer:
            if (n && a(1) != "status" && a(1) != "remaster" && a(1) != "original") return c->usage;
            break;
        case Id::log:
            if (a(1) != "bridge" && a(1) != "renderer" && a(1) != "ja") return c->usage;
            if (n == 2 && !integer(p.words[2], 1, 100, k)) return c->usage;
            break;
        case Id::global:
            if ((a(1) != "get" && a(1) != "set") || (a(1) == "get" && n != 2) || (a(1) == "set" && n != 3) ||
                p.words[2].empty() || p.words[2].size() > 32)
                return c->usage;
            break;
        case Id::exec:
            if (!resref(p.words[1]) || (n == 2 && !resref(p.words[2]))) return c->usage;
            break;
        default: break;
    }
    return "";
}
inline unsigned distance(const std::string& a, const std::string& b) {
    std::vector<unsigned> v(b.size() + 1);
    for (unsigned j = 0; j < v.size(); ++j) v[j] = j;
    for (unsigned i = 0; i < a.size(); ++i) {
        unsigned prev = v[0];
        v[0] = i + 1;
        for (unsigned j = 0; j < b.size(); ++j) {
            unsigned old = v[j + 1];
            v[j + 1] = std::min({v[j + 1] + 1, v[j] + 1, prev + unsigned(a[i] != b[j])});
            prev = old;
        }
    }
    return v.back();
}
struct Match {
    std::string value;
    std::vector<std::string> choices;
};
inline Match module_match(const std::string& text, const std::vector<std::string>& modules) {
    Match m;
    const auto q = lower(text);
    for (const auto& s : modules)
        if (q == lower(s)) {
            m.value = s;
            return m;
        }
    for (const auto& s : modules)
        if (lower(s).find(q) != std::string::npos) m.choices.push_back(s);
    if (m.choices.size() == 1) {
        m.value = m.choices[0];
        return m;
    }
    if (!m.choices.empty()) return m;
    unsigned best = 3;
    for (const auto& s : modules) {
        unsigned d = distance(q, lower(s));
        if (d < best) {
            best = d;
            m.choices = {s};
        } else if (d == best && d < 3)
            m.choices.push_back(s);
    }
    if (m.choices.size() == 1) m.value = m.choices[0];
    return m;
}
inline std::vector<std::string> candidates(const std::string& line, size_t cursor,
                                           const std::vector<std::string>& modules,
                                           const std::vector<std::string>& resources = {}) {
    const auto prefix = line.substr(0, std::min(cursor, line.size()));
    auto p = parse(prefix);
    if (!p.error.empty()) return {};
    bool trailing = !prefix.empty() && prefix.back() == ' ';
    std::string word = trailing || p.words.empty() ? "" : p.words.back();
    size_t arg = trailing ? p.words.size() : (p.words.empty() ? 0 : p.words.size() - 1);
    std::vector<std::string> pool;
    if (arg == 0) {
        for (const auto& c : commands) pool.emplace_back(c.name);
        for (const char* n :
             {"giveitem", "whereami", "heal", "addexp", "givecredits", "revealmap", "turbo", "invulnerability"})
            pool.emplace_back(n);
    } else {
        const std::string cmd = lower(p.words[0]);
        if ((cmd == "warp" || cmd == "modules") && arg == 1)
            pool = modules;
        else if ((cmd == "jka" || cmd == "renderer") && arg == 1)
            pool = cmd == "jka" ? std::vector<std::string>{"status", "on", "off"}
                                : std::vector<std::string>{"status", "remaster", "original"};
        else if (cmd == "log" && arg == 1)
            pool = {"bridge", "renderer", "ja"};
        else if (cmd == "global" && arg == 1)
            pool = {"get", "set"};
        else if (cmd == "help" && arg == 1) {
            for (const auto& c : commands) pool.emplace_back(c.name);
        } else if (cmd == "tp" && arg == 1) {
            pool = resources;
            pool.emplace_back("back");
        } else
            pool = resources;
    }
    std::vector<std::string> out;
    for (const auto& s : pool)
        if (lower(s).compare(0, word.size(), lower(word)) == 0) out.push_back(s);
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}
struct Editor {
    std::string line, draft;
    size_t cursor = 0, history_pos = 0, history_limit = 128, scroll = 0, scrollback_limit = max_scrollback;
    std::vector<std::string> history;
    std::deque<std::string> output;
    void print(const std::string& s) {
        size_t a = 0;
        do {
            auto e = s.find('\n', a);
            output.push_back(s.substr(a, e - a));
            while (output.size() > scrollback_limit) output.pop_front();
            if (e == s.npos) break;
            a = e + 1;
        } while (a < s.size());
        scroll = 0;
    }
    void insert(char c) {
        if (c >= 32 && c < 127 && line.size() < max_line) {
            line.insert(cursor, 1, c);
            ++cursor;
        }
    }
    void backspace() {
        if (cursor) {
            line.erase(cursor - 1, 1);
            --cursor;
        }
    }
    void erase() {
        if (cursor < line.size()) line.erase(cursor, 1);
    }
    void older() {
        if (history.empty()) return;
        if (history_pos == history.size()) draft = line;
        if (history_pos) {
            line = history[--history_pos];
            cursor = line.size();
        }
    }
    void newer() {
        if (history_pos < history.size()) {
            ++history_pos;
            line = history_pos == history.size() ? draft : history[history_pos];
            cursor = line.size();
        }
    }
    void remember(const std::string& s) {
        if (s.empty() || s.size() > max_line || s.find_first_of("\r\n") != s.npos) return;
        if (history.empty() || history.back() != s) history.push_back(s);
        while (history.size() > history_limit) history.erase(history.begin());
        history_pos = history.size();
    }
    std::string submit() {
        auto s = line;
        remember(s);
        line.clear();
        draft.clear();
        cursor = 0;
        return s;
    }
    void complete(const std::vector<std::string>& choices) {
        if (choices.empty()) return;
        size_t start = cursor;
        while (start && line[start - 1] != ' ') --start;
        std::string common = choices[0];
        for (const auto& s : choices) {
            size_t n = 0;
            while (n < common.size() && n < s.size() && common[n] == s[n]) ++n;
            common.resize(n);
        }
        if (line.size() - (cursor - start) + common.size() > max_line) return;
        line.replace(start, cursor - start, common);
        cursor = start + common.size();
        if (choices.size() == 1 && line.size() < max_line) {
            line.insert(cursor, " ");
            ++cursor;
        }
    }
};
inline std::string json_string(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') {
            o += '\\';
            o += char(c);
        } else if (c < 32) {
            const char* h = "0123456789abcdef";
            o += "\\u00";
            o += h[c >> 4];
            o += h[c & 15];
        } else
            o += char(c);
    }
    return o + '"';
}
inline std::string json_number(float x) {
    if (!std::isfinite(x)) return "null";
    char b[48];
    snprintf(b, sizeof(b), "%.9g", double(x));
    return b;
}
} // namespace kja_devcon

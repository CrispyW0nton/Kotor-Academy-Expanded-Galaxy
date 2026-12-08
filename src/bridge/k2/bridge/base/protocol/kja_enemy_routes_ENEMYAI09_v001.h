#pragma once
// Transport marker and exact census identities. No ABI/layout change.
#include <string>
#include <vector>
#include <sstream>
#include <cstdlib>
#include <cstring>
namespace kja_e09 {
constexpr uint32_t NativeWord = 0xe9090001u;
inline bool native_round(const kja_npc_grant& g) {
    return kja_eai05::tagged(g) && kja_eai05::brain(g) == kja_eai05::B_STANDOFF && g.reserved[1] == NativeWord;
}
struct Row {
    unsigned index = 0, appearance = 0;
    std::string model, tag, modules, templ;
};
struct Config {
    bool enabled = false, native = true, flyers = true;
    std::vector<Row> rows, flyer_rows;
};
inline std::string trim(std::string s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    return a == s.npos ? "" : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
inline bool module_match(const std::string& list, const char* module) {
    if (!module) return false;
    if (list == "*") return true;
    std::istringstream in(list);
    std::string s;
    while (std::getline(in, s, ','))
        if (s == module) return true;
    return false;
}
inline bool parse(const char* text, Config& c) {
    c.rows.clear();
    c.flyer_rows.clear();
    std::istringstream in(text ? text : "");
    std::string l;
    bool section = false, version = false;
    while (std::getline(in, l)) {
        l = trim(l.substr(0, l.find_first_of(";#")));
        if (l.empty()) continue;
        if (l == "[enemyai09]") {
            section = true;
            continue;
        }
        if (!section) return false;
        const auto eq = l.find('=');
        if (eq == l.npos) return false;
        const auto key = trim(l.substr(0, eq));
        const auto val = trim(l.substr(eq + 1));
        if (key == "version") {
            if (version || val != "1") return false;
            version = true;
            continue;
        }
        if (key != "row" && key != "flyer") return false;
        auto& rows = key == "row" ? c.rows : c.flyer_rows;
        if (rows.size() >= 32) return false;
        std::istringstream fields(val);
        std::string f[6], extra;
        for (auto& v : f)
            if (!std::getline(fields, v, '|') || v.empty()) return false;
        if (std::getline(fields, extra, '|')) return false;
        char* end = nullptr;
        Row r;
        r.index = unsigned(std::strtoul(f[0].c_str(), &end, 10));
        if (*end || r.index >= 1875) return false;
        r.appearance = unsigned(std::strtoul(f[1].c_str(), &end, 10));
        if (*end || r.appearance > 65535) return false;
        r.model = f[2];
        r.tag = f[3];
        r.modules = f[4];
        r.templ = f[5];
        for (const auto& old : rows)
            if (old.index == r.index) return false;
        rows.push_back(r);
    }
    return version && !c.rows.empty();
}
inline const Row* match(const Config& c, const char* module, unsigned appearance, const char* model, const char* tag) {
    if (!c.enabled || !c.native || !module || !model || !tag) return nullptr;
    for (const auto& r : c.rows)
        if (r.appearance == appearance && r.model == model && r.tag == tag && module_match(r.modules, module))
            return &r;
    return nullptr;
}
constexpr unsigned FlyerProfile = 254u;
inline bool flyer(const kja_npc_grant& g) {
    return kja_eai05::tagged(g) && kja_eai05::ext_tagged(g.profile_id) &&
           kja_eai05::ext_unpack(g.profile_id).profile == FlyerProfile;
}
inline bool leash_allows(float x, float y, float hx, float hy, float radius) {
    const float dx = x - hx, dy = y - hy;
    return std::isfinite(dx) && std::isfinite(dy) && radius > 0.f && dx * dx + dy * dy <= radius * radius;
}
inline const Row* flyer_match(const Config& c, const char* module, unsigned appearance, const char* model,
                              const char* tag) {
    if (!c.enabled || !c.flyers || !module || !model || !tag) return nullptr;
    for (const auto& r : c.flyer_rows)
        if (r.appearance == appearance && r.model == model && r.tag == tag && module_match(r.modules, module))
            return &r;
    return nullptr;
}
} // namespace kja_e09

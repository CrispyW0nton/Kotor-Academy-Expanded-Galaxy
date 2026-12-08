//  MOD01b pure policy, shared by x86 host, x64 JA and offline tests. GPL-2.0-only.
#pragma once
#include <stdint.h>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <string>
#include <sstream>
#include <vector>
#include <algorithm>
namespace kja_modb {
inline uint32_t hash(const char* s, size_t limit = 256) {
    if (!s || !*s) return 0;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < limit && s[i]; ++i) {
        unsigned char c = s[i];
        if (c >= 'A' && c <= 'Z') c += 32;
        h = (h ^ c) * 16777619u;
    }
    return h;
}
inline bool name_valid(const char* s) {
    for (unsigned i = 0; i < 32; ++i) {
        unsigned c = (unsigned char)s[i];
        if (!c) return i > 0 && i <= 16;
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    }
    return false;
}
// The Foundry uses the approved byte-identical Foundry package's existing JA map. Keep the request's module identity;
// only map and existing arena policy lookups are paired.
struct MapPair {
    const char* module;
    const char* map;
    const char* policy_module;
};
inline const MapPair* pairing(const char* module) {
    static const MapPair rows[] = {{"kja_foundry", "kja_kja_foundry", "plcaa"}};
    if (!module) return nullptr;
    for (const auto& r : rows)
        if (!std::strcmp(module, r.module)) return &r;
    return nullptr;
}
inline const char* policy_module(const char* module) {
    const auto* p = pairing(module);
    return p ? p->policy_module : module;
}
// Immutable per-process campaign selection. No wire reserved fields. The mount owner must verify the profile before
// startup. This key cannot qualify a native adapter or promote a collision manifest.
enum class Campaign { k2, k1, invalid };
struct CampaignSession {
    Campaign campaign = Campaign::k2;
    bool bound = false;
    bool bind(const char* id, bool k1_enabled) {
        Campaign next = id && !std::strcmp(id, "k2")                 ? Campaign::k2
                        : id && !std::strcmp(id, "k1") && k1_enabled ? Campaign::k1
                                                                     : Campaign::invalid;
        if (bound && next != campaign) {
            campaign = Campaign::invalid;
            return false;
        }
        campaign = next;
        bound = true;
        return campaign != Campaign::invalid;
    }
};
// (C++14 engine): one shared object without a C++17 inline variable; same name and use.
template <class T = void> struct CampaignSessionStore {
    static CampaignSession value;
};
template <class T> CampaignSession CampaignSessionStore<T>::value;
static CampaignSession& campaign_session = CampaignSessionStore<>::value;
inline bool k1_module(const char* module) {
    if (!module) return false;
    static const char* const hosts[] = {
        "001ebo",     "danm13",     "danm14aa",   "danm14ab",   "danm14ac",   "danm14ad",   "danm14ae",   "danm15",
        "danm16",     "ebo_m12aa",  "ebo_m40aa",  "ebo_m40ad",  "ebo_m41aa",  "ebo_m46ab",  "end_m01ab",  "kas_m22aa",
        "kas_m22ab",  "kas_m23aa",  "kas_m23ab",  "kas_m23ac",  "kas_m23ad",  "kas_m24aa",  "kas_m25aa",  "korr_m33aa",
        "korr_m33ab", "korr_m34aa", "korr_m35aa", "korr_m36aa", "korr_m37aa", "korr_m38aa", "korr_m38ab", "korr_m39aa",
        "lev_m40aa",  "lev_m40ab",  "lev_m40ac",  "lev_m40ad",  "liv_m99aa",  "m12ab",      "manm26aa",   "manm26ab",
        "manm26ac",   "manm26ad",   "manm26ae",   "manm26mg",   "manm27aa",   "manm28aa",   "manm28ab",   "manm28ac",
        "manm28ad",   "sta_m45aa",  "sta_m45ab",  "sta_m45ac",  "sta_m45ad",  "stunt_00",   "stunt_03a",  "stunt_06",
        "stunt_07",   "stunt_12",   "stunt_14",   "stunt_16",   "stunt_18",   "stunt_19",   "stunt_31b",  "stunt_34",
        "stunt_35",   "stunt_42",   "stunt_44",   "stunt_50a",  "stunt_51a",  "stunt_54a",  "stunt_55a",  "stunt_56a",
        "stunt_57",   "tar_m02aa",  "tar_m02ab",  "tar_m02ac",  "tar_m02ad",  "tar_m02ae",  "tar_m02af",  "tar_m03aa",
        "tar_m03ab",  "tar_m03ad",  "tar_m03ae",  "tar_m03af",  "tar_m03mg",  "tar_m04aa",  "tar_m05aa",  "tar_m05ab",
        "tar_m08aa",  "tar_m09aa",  "tar_m09ab",  "tar_m10aa",  "tar_m10ab",  "tar_m10ac",  "tar_m11aa",  "tar_m11ab",
        "tat_m17aa",  "tat_m17ab",  "tat_m17ac",  "tat_m17ad",  "tat_m17ae",  "tat_m17af",  "tat_m17ag",  "tat_m17mg",
        "tat_m18aa",  "tat_m18ab",  "tat_m18ac",  "tat_m20aa",  "unk_m41aa",  "unk_m41ab",  "unk_m41ac",  "unk_m41ad",
        "unk_m42aa",  "unk_m43aa",  "unk_m44aa",  "unk_m44ab",  "unk_m44ac"};
    for (const auto* host : hosts)
        if (!std::strcmp(module, host)) return true;
    return false;
}
// The official campaign allowlist and private runtime route are distinct.
inline bool k1_developer_foundry(const char* module) {
    return module && !std::strcmp(module, "kja_foundry");
}
inline bool k1_runtime_module(const char* module) {
    return k1_module(module) || k1_developer_foundry(module);
}
inline const char* k1_off_reason(const char* module) {
    if (!module) return "unknown_module";
    if (!std::strncmp(module, "stunt_", 6)) return "scripted_cinematic";
    static const char* const minigames[] = {"tar_m03mg", "tat_m17mg", "manm26mg", "m12ab"};
    for (const auto* m : minigames)
        if (!std::strcmp(module, m)) return "native_minigame";
    if (!std::strcmp(module, "manm28ab") || !std::strcmp(module, "manm28ad")) return "underwater_native_suit";
    return nullptr;
}
inline std::string campaign_map_name(Campaign campaign, const char* module) {
    if (!module || !name_valid(module) || campaign == Campaign::invalid) return {};
    if (campaign == Campaign::k1) {
        if (k1_developer_foundry(module)) return pairing(module)->map;
        const char* host = !std::strcmp(module, "end_m01aa") ? "001ebo" : module;
        return k1_module(host) ? std::string("kja_k1_") + host : std::string();
    }
    const auto* p = pairing(module);
    return p ? p->map : std::string("kja_") + module;
}
inline std::string map_name(const char* module) {
    return campaign_map_name(campaign_session.campaign, module);
}
inline bool arena_module(const char* module) {
    if (!module) return false;
    std::string m(module);
    for (auto& c : m)
        if (c >= 'A' && c <= 'Z') c = char(c + 32);
    return m == "plcaa" || m == "kja_foundry";
}

enum Reason : uint32_t {
    ok = 0,
    waiting,
    missing,
    stale,
    no_collision,
    version,
    timeout,
    disabled,
    bad_request,
    spawn_solid,
    unqualified,
    peer_lost
};
inline const char* reason_name(Reason r) {
    static const char* n[] = {"ready",   "waiting",  "missing",     "stale",       "no_collision", "version",
                              "timeout", "disabled", "bad_request", "spawn_solid", "unqualified",  "peer_lost"};
    return unsigned(r) < 12 ? n[r] : "bad_request";
}
struct Settings {
    bool enabled = true;
    uint32_t hold_timeout_ms = 8000;
    float spawn_search_m = .5f, door_open_at = 1.f;
    std::string force_fallback;
    std::vector<uint32_t> ignored;
    bool ignores(uint32_t tag) const { return tag && std::find(ignored.begin(), ignored.end(), tag) != ignored.end(); }
};
inline std::string trim(std::string s) {
    auto a = s.find_first_not_of(" \t\r\n");
    if (a == s.npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
inline bool setting(Settings& s, const std::string& key, const std::string& value) {
    char* end = nullptr;
    if (key == "enabled") {
        if (value != "0" && value != "1") return false;
        s.enabled = value == "1";
    } else if (key == "hold_timeout_ms") {
        long n = strtol(value.c_str(), &end, 10);
        if (!end || end == value.c_str() || *end || n < 100 || n > 120000) return false;
        s.hold_timeout_ms = uint32_t(n);
    } else if (key == "spawn_search_m" || key == "door_open_at") {
        float n = strtof(value.c_str(), &end);
        if (!end || end == value.c_str() || *end || !std::isfinite(n) || n < 0 ||
            n > (key == "spawn_search_m" ? 5.f : 1.f))
            return false;
        if (key == "spawn_search_m")
            s.spawn_search_m = n;
        else
            s.door_open_at = n;
    } else if (key == "force_fallback") {
        if (value != "" && value != "K2" && value != "no_collision") return false;
        s.force_fallback = value;
    } else if (key == "ignore_tags") {
        s.ignored.clear();
        std::stringstream parts(value);
        std::string tag;
        while (std::getline(parts, tag, ',')) {
            tag = trim(tag);
            if (tag.size() > 255 || s.ignored.size() >= 64) return false;
            if (!tag.empty()) s.ignored.push_back(hash(tag.c_str()));
        }
    } else
        return false;
    return true;
}
inline bool parse_ini(const std::string& text, const char* module, Settings& out) {
    Settings result;
    std::vector<std::pair<std::string, std::string>> defaults, paired, overrides;
    std::stringstream stream(text);
    std::string line, section;
    while (std::getline(stream, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        if (line[0] == '[') {
            if (line.back() != ']') return false;
            section = line.substr(1, line.size() - 2);
            continue;
        }
        auto eq = line.find('=');
        if (eq == line.npos) return false;
        auto item = std::make_pair(trim(line.substr(0, eq)), trim(line.substr(eq + 1)));
        if (section == "defaults")
            defaults.push_back(item);
        else if (section == std::string("module.") + module)
            overrides.push_back(item);
        else if (section == std::string("module.") + policy_module(module))
            paired.push_back(item);
    }
    for (const auto& item : defaults)
        if (!setting(result, item.first, item.second)) return false;
    for (const auto& item : paired)
        if (!setting(result, item.first, item.second)) return false;
    for (const auto& item : overrides)
        if (!setting(result, item.first, item.second)) return false;
    out = result;
    return true;
}
// Animation callback commits current state. Closing intent is immediate. door_open_at can delay opening until full
// native commit; it never predicts an unobserved animation fraction. All supported thresholds conservatively use
// commit.
inline bool door_open(uint32_t current, uint32_t target, float door_open_at = 1.f) {
    (void)door_open_at;
    if (current == 3 || target == 3) return true;
    if (target == 0) return false;
    return (current == 1 || current == 2) && (target == 1 || target == 2);
}
struct Gate {
    uint32_t epoch = 0, ready_epoch = 0;
    uint64_t began = 0;
    Reason reason = waiting;
    bool terminal = false;
    void begin(uint64_t now) {
        if (++epoch == 0) ++epoch;
        began = now;
        ready_epoch = 0;
        terminal = false;
        reason = waiting;
    }
    void fail(Reason r) {
        ready_epoch = 0;
        reason = r;
        terminal = true;
    }
    bool update(uint64_t now, uint32_t timeout_ms, Reason eligibility, bool matching_ready, bool fresh) {
        if (terminal) return false;
        if (eligibility != ok && eligibility != waiting) {
            fail(eligibility);
            return false;
        }
        if (eligibility == ok && matching_ready && fresh) {
            ready_epoch = epoch;
            reason = ok;
            return true;
        }
        if (ready_epoch) {
            fail(peer_lost);
            return false;
        }
        if (now - began >= timeout_ms) {
            fail(timeout);
            return false;
        }
        reason = waiting;
        return false;
    }
};
}

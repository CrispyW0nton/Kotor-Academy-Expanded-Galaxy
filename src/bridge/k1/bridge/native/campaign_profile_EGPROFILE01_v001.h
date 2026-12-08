#pragma once
// Original campaign policy. No game offsets, detours, VM opcodes or asset bytes.
#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace kja_egprofile {
inline bool hex64(const std::string& s) {
    return s.size() == 64 && s.find_first_not_of("0123456789abcdef") == s.npos;
}
inline bool is_ref(const std::string& s) {
    return !s.empty() && s.size() <= 16 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == s.npos;
}
inline std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return s;
}
inline bool relative(const std::string& s) {
    if (s.empty() || s.size() > 220 || s.front() == '/' || s.find_first_of("\\:*?\"<>|\t\r\n") != s.npos) return false;
    std::istringstream in(s);
    std::string bit;
    while (std::getline(in, bit, '/')) {
        if (bit.empty() || bit == "." || bit == ".." || bit.back() == ' ' || bit.back() == '.') return false;
        for (unsigned char c : bit)
            if (c < 32 || c > 126) return false;
        const auto stem = lower(bit.substr(0, bit.find('.')));
        if (stem == "con" || stem == "prn" || stem == "aux" || stem == "nul" ||
            (stem.size() == 4 && (stem.substr(0, 3) == "com" || stem.substr(0, 3) == "lpt") && stem[3] >= '1' &&
             stem[3] <= '9'))
            return false;
    }
    return s.back() != '/';
}
inline std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> out;
    size_t pos = 0;
    for (;;) {
        const size_t end = s.find('\t', pos);
        out.push_back(s.substr(pos, end == s.npos ? s.npos : end - pos));
        if (end == s.npos) return out;
        pos = end + 1;
    }
}
inline bool number(const std::string& s, uint64_t& n) {
    n = 0;
    if (s.empty() || s.size() > 19) return false;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        const uint64_t next = n * 10 + uint64_t(c - '0');
        if (next < n) return false;
        n = next;
    }
    return true;
}
struct Entry {
    std::string module, resref, type, layer, path, sha256;
    uint64_t rank = 0, bytes = 0;
};
struct SaveIdentity {
    std::string campaign, profile, recipe, module, original_module;
    uint32_t bridge_abi = 0, migration = 1;
};
enum class Resolution { provider, allowlisted_k2, refused };
struct Result {
    Resolution result = Resolution::refused;
    Entry entry{};
    std::string campaign, profile, module, reason;
};
// Verify must reopen the exact contained non-reparse/non-hardlinked file and compare bytes/hash. It must not follow a
// path after independently checking it. Native qualified adapters must retain the verified handle for the consumer.
using Verify = bool (*)(const Entry&, void*);
class Profile {
    std::string campaign_, profile_, recipe_, start_, area_, original_;
    std::vector<Entry> entries_;
    std::set<std::pair<std::string, std::string>> fallback_;
    bool bound_ = false;

public:
    const std::string& campaign() const { return campaign_; }
    const std::string& profile_hash() const { return profile_; }
    const std::string& start_module() const { return start_; }
    const std::string& start_area() const { return area_; }
    bool bound() const { return bound_; }
    // Parse into a candidate. A bad late row cannot partially select a profile.
    bool bind(const std::string& tsv, const std::string& expected_profile, Verify verify, void* context,
              std::string& error) {
        if (bound_) {
            error = "campaign immutable until process restart";
            return false;
        }
        if (!verify || tsv.size() > 8 * 1024 * 1024 || !hex64(expected_profile)) {
            error = "manifest bounds/verifier";
            return false;
        }
        Profile candidate;
        std::istringstream in(tsv);
        std::string line;
        if (!std::getline(in, line)) {
            error = "missing header";
            return false;
        }
        auto f = split(line);
        if (f.size() != 7 || f[0] != "KJA_PROFILE_1" || (f[1] != "k1" && f[1] != "k2") || f[2] != expected_profile ||
            !hex64(f[2]) || !hex64(f[3]) || !is_ref(f[4]) || !is_ref(f[5]) || !is_ref(f[6])) {
            error = "profile header";
            return false;
        }
        candidate.campaign_ = f[1];
        candidate.profile_ = f[2];
        candidate.recipe_ = f[3];
        candidate.start_ = f[4];
        candidate.area_ = f[5];
        candidate.original_ = f[6];
        if (f[1] == "k1" && (f[4] != "001ebo" || f[5] != "m01aa" || f[6] != "end_m01aa")) {
            error = "Endar identity";
            return false;
        }
        std::set<std::string> ranks;
        while (std::getline(in, line)) {
            if (line.empty()) {
                error = "empty row";
                return false;
            }
            f = split(line);
            if (f.size() == 3 && f[0] == "F" && is_ref(f[1]) && is_ref(f[2])) {
                if (!candidate.fallback_.insert({f[1], f[2]}).second) {
                    error = "duplicate fallback";
                    return false;
                }
                continue;
            }
            Entry e;
            if (f.size() != 9 || f[0] != "R" || (f[1] != "*" && !is_ref(f[1])) || !is_ref(f[2]) || !is_ref(f[3]) ||
                !number(f[4], e.rank) || !relative(f[6]) || !hex64(f[7]) || !number(f[8], e.bytes)) {
                error = "resource row";
                return false;
            }
            const std::set<std::string> layers = {"fix", "saved", "override", "module", "campaign", "shared"};
            if (!layers.count(f[5])) {
                error = "provider layer";
                return false;
            }
            e.module = f[1];
            e.resref = f[2];
            e.type = f[3];
            e.layer = f[5];
            e.path = f[6];
            e.sha256 = f[7];
            const auto key = e.module + "/" + e.resref + "/" + e.type + "/" + f[4];
            if (!ranks.insert(key).second || !verify(e, context)) {
                error = "duplicate rank/resource verification";
                return false;
            }
            candidate.entries_.push_back(e);
        }
        candidate.bound_ = true;
        *this = candidate;
        return true;
    }
    Result resolve(std::string module, std::string resref, std::string type) const {
        module = lower(module);
        resref = lower(resref);
        type = lower(type);
        Result r;
        r.campaign = campaign_;
        r.profile = profile_;
        r.module = module;
        if (!bound_ || !is_ref(module) || !is_ref(resref) || !is_ref(type)) {
            r.reason = "unbound/invalid request";
            return r;
        }
        const Entry* selected = nullptr;
        bool tie = false;
        for (const auto& e : entries_)
            if ((e.module == "*" || e.module == module) && e.resref == resref && e.type == type) {
                if (!selected || e.rank < selected->rank) {
                    selected = &e;
                    tie = false;
                } else if (e.rank == selected->rank)
                    tie = true;
            }
        if (tie) {
            r.reason = "ambiguous module/wildcard precedence";
            return r;
        }
        if (selected) {
            r.result = Resolution::provider;
            r.entry = *selected;
            return r;
        }
        if (fallback_.count({resref, type})) {
            r.result = Resolution::allowlisted_k2;
            return r;
        }
        r.reason = "missing selected campaign resource";
        return r;
    }
    bool admit_save(const SaveIdentity& s, uint32_t abi) const {
        return bound_ && s.campaign == campaign_ && s.profile == profile_ && s.recipe == recipe_ &&
               s.bridge_abi == abi && s.migration == 1 && is_ref(s.module) && is_ref(s.original_module);
    }
    std::string save_namespace() const { return bound_ ? "Saves/" + campaign_ : ""; }
};
} // namespace kja_egprofile

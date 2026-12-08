#pragma once
// New B-min exports.
#include "race_package_RACE01_v005.h"
#include <map>
#include <stdexcept>
#include <windows.h>
#include <bcrypt.h>
namespace kja_race_bmin {
namespace exported {
struct Json {
    enum Kind { object, array, string, integer, boolean } kind = object;
    std::map<std::string, Json> fields;
    std::vector<Json> items;
    std::string text;
    int number = 0;
    bool flag = false;
};
class Parser {
    const std::string& text_;
    size_t pos_ = 0, nodes_ = 0;
    [[noreturn]] void fail() { throw std::runtime_error("invalid bounded PKG JSON"); }
    void ws() {
        while (pos_ < text_.size() &&
               (text_[pos_] == ' ' || text_[pos_] == '\n' || text_[pos_] == '\r' || text_[pos_] == '\t'))
            ++pos_;
    }
    bool take(char c) {
        ws();
        if (pos_ < text_.size() && text_[pos_] == c) {
            ++pos_;
            return true;
        }
        return false;
    }
    std::string str() {
        if (!take('"')) fail();
        std::string out;
        while (pos_ < text_.size()) {
            const unsigned char c = static_cast<unsigned char>(text_[pos_++]);
            if (c == '"') return out;
            // Export keys/labels are printable ASCII, unescaped. This deliberately rejects broader JSON strings rather
            // than misinterpreting them.
            if (c < 32 || c > 126 || c == '\\' || out.size() >= 128) fail();
            out.push_back(char(c));
        }
        fail();
    }
    Json value(unsigned depth) {
        if (depth > 12 || ++nodes_ > 24000) fail();
        ws();
        Json j;
        if (take('{')) {
            j.kind = Json::object;
            if (take('}')) return j;
            do {
                const auto k = str();
                if (!take(':')) fail();
                auto v = value(depth + 1);
                if (!j.fields.emplace(k, std::move(v)).second) fail();
            } while (take(','));
            if (!take('}')) fail();
            return j;
        }
        if (take('[')) {
            j.kind = Json::array;
            if (take(']')) return j;
            do {
                j.items.push_back(value(depth + 1));
            } while (take(','));
            if (!take(']')) fail();
            return j;
        }
        if (pos_ < text_.size() && text_[pos_] == '"') {
            j.kind = Json::string;
            j.text = str();
            return j;
        }
        for (const char* word : {"true", "false"}) {
            const std::string w = word;
            if (text_.compare(pos_, w.size(), w) == 0) {
                pos_ += w.size();
                j.kind = Json::boolean;
                j.flag = w == "true";
                return j;
            }
        }
        j.kind = Json::integer;
        const bool neg = take('-');
        const size_t start = pos_;
        int64_t n = 0;
        while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') {
            n = n * 10 + (text_[pos_++] - '0');
            if (n > 2147483648LL) fail();
        }
        if (start == pos_ || (text_[start] == '0' && (pos_ - start > 1 || neg))) fail();
        if (neg) n = -n;
        if (n < (std::numeric_limits<int>::min)() || n > (std::numeric_limits<int>::max)()) fail();
        j.number = int(n);
        return j;
    }

public:
    explicit Parser(const std::string& s) : text_(s) {}
    Json parse() {
        if (text_.empty() || text_.size() > 256 * 1024) fail();
        Json j = value(0);
        ws();
        if (pos_ != text_.size()) fail();
        return j;
    }
};
inline const Json& field(const Json& j, const char* key, Json::Kind kind) {
    if (j.kind != Json::object) throw std::runtime_error("object required");
    const auto it = j.fields.find(key);
    if (it == j.fields.end() || it->second.kind != kind) throw std::runtime_error("missing/type");
    return it->second;
}
inline void keys(const Json& j, std::initializer_list<const char*> expected) {
    if (j.kind != Json::object || j.fields.size() != expected.size()) throw std::runtime_error("shape");
    for (const auto* k : expected)
        if (!j.fields.count(k)) throw std::runtime_error("key");
}
inline bool hex(const std::string& s) {
    if (s.size() != 64) return false;
    for (char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}
inline bool key(const std::string& s) {
    if (s.empty() || s.size() > 64) return false;
    for (char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}
struct Trust {
    std::string runtime_sha, binding_sha, hookreg_id;
    std::map<std::string, std::string> appearance_receipts;
    std::map<std::string, int> audited_marker_ids;
    int marker_first = -1, marker_last = -1;
    BindingPolicy policy;
    bool reserved_audit_complete = false, armed = false;
};
inline std::set<std::string> strings(const Json& j) {
    if (j.kind != Json::array) throw std::runtime_error("array");
    std::set<std::string> result;
    for (const auto& v : j.items)
        if (v.kind != Json::string || v.text.empty() || !result.insert(v.text).second)
            throw std::runtime_error("strings");
    return result;
}
inline Trust parse_trust(const std::string& bytes) {
    const auto j = Parser(bytes).parse();
    keys(j, {"schema", "allowed_revisions", "shipping_sexes", "sources", "refused_models", "runtime_sha256",
             "binding_sha256", "receipt_sha256_by_label", "audited_marker_range", "audited_marker_ids",
             "reserved_audit_complete", "hookreg_id", "armed"});
    if (field(j, "schema", Json::string).text != "kja.race_package.trust/v1") throw std::runtime_error("trust_schema");
    Trust t;
    t.runtime_sha = field(j, "runtime_sha256", Json::string).text;
    t.binding_sha = field(j, "binding_sha256", Json::string).text;
    t.hookreg_id = field(j, "hookreg_id", Json::string).text;
    t.armed = field(j, "armed", Json::boolean).flag;
    t.reserved_audit_complete = field(j, "reserved_audit_complete", Json::boolean).flag;
    for (const auto& x : field(j, "allowed_revisions", Json::object).fields) {
        if (!key(x.first)) throw std::runtime_error("species");
        t.policy.allowed_revisions[x.first] = strings(x.second);
    }
    for (const auto& x : field(j, "shipping_sexes", Json::object).fields) {
        if (!key(x.first)) throw std::runtime_error("species");
        auto sexes = strings(x.second);
        for (const auto& sex : sexes)
            if (sex != "M" && sex != "F") throw std::runtime_error("sex");
        t.policy.shipping_sexes[x.first] = std::move(sexes);
    }
    t.policy.sources = strings(field(j, "sources", Json::array));
    const std::set<std::string> known = {"ROWS02", "HEADTEX01", "CHG05", "HEADMODEL01", "BODY01-F"};
    for (const auto& source : t.policy.sources)
        if (!known.count(source)) throw std::runtime_error("source");
    t.policy.refused_models = strings(field(j, "refused_models", Json::array));
    for (const auto& x : field(j, "receipt_sha256_by_label", Json::object).fields) {
        if (!key(x.first) || x.second.kind != Json::string || !hex(x.second.text)) throw std::runtime_error("receipt");
        t.appearance_receipts[x.first] = x.second.text;
    }
    const auto& range = field(j, "audited_marker_range", Json::array).items;
    if (!range.empty()) {
        if (range.size() != 2 || range[0].kind != Json::integer || range[1].kind != Json::integer)
            throw std::runtime_error("range");
        t.marker_first = range[0].number;
        t.marker_last = range[1].number;
        if (t.marker_first < 0 || t.marker_last > 32767 || t.marker_last - t.marker_first != 68)
            throw std::runtime_error("range");
    }
    std::set<int> ids;
    for (const auto& x : field(j, "audited_marker_ids", Json::object).fields) {
        if (!key(x.first) || x.second.kind != Json::integer || x.second.number < t.marker_first ||
            x.second.number > t.marker_last || !ids.insert(x.second.number).second)
            throw std::runtime_error("marker_ids");
        t.audited_marker_ids[x.first] = x.second.number;
    }
    return t;
}
inline bool species_tokens(const std::string& text, std::set<std::string>& out) {
    out.clear();
    if (text.empty() || text.size() > 511) return false;
    size_t start = 0;
    while (start < text.size()) {
        const auto end = text.find(',', start);
        const auto token = text.substr(start, end == std::string::npos ? end : end - start);
        if (!key(token) || token == "human" || !out.insert(token).second) return false;
        if (end == std::string::npos) return true;
        start = end + 1;
    }
    return false;
}
inline std::string sha256(const char* bytes, size_t count) {
    if (count > 256 * 1024) return "";
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    struct Close {
        BCRYPT_ALG_HANDLE& a;
        BCRYPT_HASH_HANDLE& h;
        ~Close() {
            if (h) BCryptDestroyHash(h);
            if (a) BCryptCloseAlgorithmProvider(a, 0);
        }
    } close{alg, hash};
    DWORD object_size = 0, got = 0;
    unsigned char sum[32]{};
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0 ||
        BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&object_size), sizeof(object_size), &got,
                          0) < 0)
        return "";
    std::vector<unsigned char> storage(object_size);
    if (BCryptCreateHash(alg, &hash, storage.data(), object_size, nullptr, 0, 0) < 0 ||
        BCryptHashData(hash, reinterpret_cast<PUCHAR>(const_cast<char*>(bytes)), ULONG(count), 0) < 0 ||
        BCryptFinishHash(hash, sum, sizeof(sum), 0) < 0)
        return "";
    std::string result;
    const char* digits = "0123456789abcdef";
    for (auto n : sum) {
        result += digits[n >> 4];
        result += digits[n & 15];
    }
    return result;
}
inline bool read_bounded(const std::wstring& path, std::string& bytes, std::string& reason) {
    bytes.clear();
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                           nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        reason = "file_missing_or_unreadable";
        return false;
    }
    struct Close {
        HANDLE h;
        ~Close() { CloseHandle(h); }
    } close{h};
    LARGE_INTEGER size{};
    if (GetFileType(h) != FILE_TYPE_DISK || !GetFileSizeEx(h, &size) || size.QuadPart <= 0 ||
        size.QuadPart > 256 * 1024) {
        reason = "file_size";
        return false;
    }
    std::string draft(static_cast<size_t>(size.QuadPart), '\0');
    DWORD got = 0;
    if (!ReadFile(h, &draft[0], DWORD(draft.size()), &got, nullptr) || got != draft.size()) {
        reason = "file_read";
        return false;
    }
    bytes = std::move(draft);
    return true;
}
template <size_t N>
inline bool deltas(const Json& j, const std::array<const char*, N>& names, std::array<int, N>& out) {
    if (j.kind != Json::object) return false;
    for (const auto& pair : j.fields) {
        bool matched = false;
        for (size_t i = 0; i < N; ++i)
            if (pair.first == names[i]) {
                if (pair.second.kind != Json::integer || pair.second.number < -255 || pair.second.number > 255)
                    return false;
                out[i] = pair.second.number;
                matched = true;
            }
        if (!matched) return false;
    }
    return true;
}
// resolve(table,label,id) must use the effective native table, not frozen row IDs. All-or-nothing staging. The
// resulting data never changes Config::native_ready.
template <class Digest, class Resolve>
bool load(const std::string& rt, const std::string& bind, const Trust& trust, const std::set<std::string>& armed,
          Data& output, Digest digest, Resolve resolve, std::string& error) {
    error.clear();
    try {
        if (!hex(trust.runtime_sha) || !hex(trust.binding_sha) || rt.size() > 256 * 1024 || bind.size() > 256 * 1024 ||
            digest(rt.data(), rt.size()) != trust.runtime_sha ||
            digest(bind.data(), bind.size()) != trust.binding_sha) {
            error = "digest";
            return false;
        }
        const Json r = Parser(rt).parse(), b = Parser(bind).parse();
        keys(r, {"schema", "private", "packages"});
        keys(b, {"schema", "rows"});
        if (field(r, "schema", Json::string).text != "kja.race_package.runtime/v2" ||
            field(r, "private", Json::boolean).flag ||
            field(b, "schema", Json::string).text != "kja.race_package.binding/v2") {
            error = "schema";
            return false;
        }
        const auto& packages = field(r, "packages", Json::array).items;
        const auto& bindings = field(b, "rows", Json::array).items;
        if (packages.size() != 69 || bindings.size() > 4096) {
            error = "count";
            return false;
        }
        if (!trust.reserved_audit_complete || trust.audited_marker_ids.size() != 69 || trust.marker_first < 0 ||
            trust.marker_last - trust.marker_first != 68) {
            error = "reserved_audit";
            return false;
        }
        Data draft;
        draft.armed_species = armed;
        draft.policy = trust.policy;
        const std::array<const char*, 6> an = {"STR", "DEX", "CON", "INT", "WIS", "CHA"};
        const std::array<const char*, 8> sn = {"ComputerUse", "Demolitions", "Stealth",  "Awareness",
                                               "Persuade",    "Repair",      "Security", "TreatInjury"};
        std::map<std::string, bool> enable;
        for (const auto& x : packages) {
            keys(x, {"species", "variant", "enabled", "attributes", "skills", "feats"});
            Package p;
            p.species = field(x, "species", Json::string).text;
            p.variant = field(x, "variant", Json::string).text;
            p.enabled = field(x, "enabled", Json::boolean).flag;
            if (!key(p.species) || !key(p.variant)) {
                error = "key";
                return false;
            }
            const auto existing = enable.find(p.species);
            if (existing != enable.end() && existing->second != p.enabled) {
                error = "enabled";
                return false;
            }
            enable[p.species] = p.enabled;
            p.marker_label = "kja_race_" + p.species + "_" + p.variant;
            const auto audited = trust.audited_marker_ids.find(p.marker_label);
            if (!resolve("feat", p.marker_label, p.marker) || audited == trust.audited_marker_ids.end() ||
                p.marker != audited->second || p.marker < trust.marker_first || p.marker > trust.marker_last) {
                error = "marker_audit_mismatch";
                return false;
            }
            if (!deltas(field(x, "attributes", Json::object), an, p.attributes) ||
                !deltas(field(x, "skills", Json::object), sn, p.skills)) {
                error = "deltas";
                return false;
            }
            const auto& feats = field(x, "feats", Json::array).items;
            if (feats.size() > 128) {
                error = "feats";
                return false;
            }
            for (const auto& f : feats) {
                int id = -1;
                if (f.kind != Json::string || !resolve("feat", f.text, id)) {
                    error = "feat";
                    return false;
                }
                p.feats.push_back(id);
            }
            draft.packages.push_back(std::move(p));
        }
        std::set<int> resolved_rows;
        for (const auto& x : bindings) {
            keys(x,
                 {"label", "species", "sex", "model", "source", "revision", "receipt_sha256", "approved", "retired"});
            Binding v;
            v.label = field(x, "label", Json::string).text;
            v.species = field(x, "species", Json::string).text;
            v.sex = field(x, "sex", Json::string).text;
            v.model = field(x, "model", Json::string).text;
            v.source = field(x, "source", Json::string).text;
            v.revision = field(x, "revision", Json::string).text;
            v.approved = field(x, "approved", Json::boolean).flag;
            v.retired = field(x, "retired", Json::boolean).flag;
            const auto& receipt = field(x, "receipt_sha256", Json::string).text;
            const auto trusted = trust.appearance_receipts.find(v.label);
            int row = -1;
            if (!hex(receipt) || trusted == trust.appearance_receipts.end() || trusted->second != receipt ||
                !resolve("appearance", v.label, row) || row < 0 || row > 65535 || !resolved_rows.insert(row).second) {
                error = "appearance_receipt";
                return false;
            }
            draft.bindings.push_back(std::move(v));
        }
        draft.digests_verified = true;
        draft.allocations_qualified = true;
        if (!valid_data(draft)) {
            error = "policy";
            return false;
        }
        output = std::move(draft);
        return true;
    } catch (...) {
        error = "parse_or_resolver";
        return false;
    }
}
// A single transaction on a qualified game-thread frame. No native-ready publication on failure.
struct BootstrapResult {
    bool ok = false;
    std::string reason = "not_attempted", species, trust_sha256;
};
template <class Resolve, class Read>
BootstrapResult bootstrap_with_reader(const std::wstring& runtime_path, const std::wstring& binding_path,
                                      const std::wstring& trust_path, const std::string& requested, Config& config,
                                      Data& output, Resolve resolve, Read read) {
    BootstrapResult result;
    config.native_ready = false;
    try {
        if (!config.enabled) {
            result.reason = "disabled";
            return result;
        }
        std::string rt, bind, trust_bytes;
        if (!read(runtime_path, rt, result.reason) || !read(binding_path, bind, result.reason) ||
            !read(trust_path, trust_bytes, result.reason))
            return result;
        result.trust_sha256 = sha256(trust_bytes.data(), trust_bytes.size());
        if (result.trust_sha256.empty()) {
            result.reason = "trust_digest";
            return result;
        }
        const auto trust = parse_trust(trust_bytes);
        if (!trust.armed) {
            result.reason = "trust_unarmed";
            return result;
        }
        if (!trust.reserved_audit_complete) {
            result.reason = "reserved_audit";
            return result;
        }
        if (trust.hookreg_id.empty() || trust.hookreg_id.find_first_not_of(" \t\r\n") == std::string::npos) {
            result.reason = "hookreg";
            return result;
        }
        std::set<std::string> armed;
        if (!species_tokens(requested, armed)) {
            result.reason = "species_token";
            return result;
        }
        Data draft;
        if (!load(rt, bind, trust, armed, draft, sha256, resolve, result.reason)) return result;
        for (const auto& species : armed) {
            if (!result.species.empty()) result.species += ",";
            result.species += species;
        }
        output = std::move(draft);
        config.native_ready = true;
        result.ok = true;
        result.reason = "qualified";
        return result;
    } catch (...) {
        result.reason = "parse_or_exception";
        return result;
    }
}
template <class Resolve>
BootstrapResult bootstrap(const std::wstring& runtime_path, const std::wstring& binding_path,
                          const std::wstring& trust_path, const std::string& requested, Config& config, Data& output,
                          Resolve resolve) {
    return bootstrap_with_reader(runtime_path, binding_path, trust_path, requested, config, output, resolve,
                                 read_bounded);
}
} // namespace exported
} // namespace kja_race_bmin

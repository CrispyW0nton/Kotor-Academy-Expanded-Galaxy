#pragma once
// APPEAR01 format-1: bounded, transactional readers. No game calls or asset data.
#include "pose_core_v004.h"
#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <cstdlib>
#pragma comment(lib, "bcrypt.lib")
namespace kja_appear {
using namespace kja_pose;
inline void require(bool v, const char* why) {
    if (!v) throw std::runtime_error(why);
}
inline std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c += 32;
    return s;
}
inline std::string trim(std::string s) {
    auto a = s.find_first_not_of(" \t\r\n");
    return a == s.npos ? "" : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
inline std::string sha256(const void* bytes, size_t n) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    unsigned char digest[32]{};
    require(n <= 0xffffffffu, "hash size");
    require(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0, "sha provider");
    NTSTATUS s = BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0);
    if (s >= 0) s = BCryptHashData(hash, (PUCHAR)bytes, ULONG(n), 0);
    if (s >= 0) s = BCryptFinishHash(hash, digest, 32, 0);
    if (hash) BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg, 0);
    require(s >= 0, "sha failure");
    const char* hex = "0123456789abcdef";
    std::string out;
    for (auto c : digest) {
        out += hex[c >> 4];
        out += hex[c & 15];
    }
    return out;
}
inline thread_local std::wstring unread_path348;
inline std::vector<unsigned char> read_file(const wchar_t* path, size_t cap) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) {
        unread_path348 = path;
        throw std::runtime_error("file absent");
    }
    auto size = f.tellg();
    require(size >= 0 && uint64_t(size) <= cap, "file size");
    std::vector<unsigned char> b(static_cast<size_t>(size));
    f.seekg(0);
    if (!b.empty() && !f.read((char*)b.data(), b.size())) {
        unread_path348 = path;
        throw std::runtime_error("file read");
    }
    return b;
}
inline uint32_t u32(const unsigned char* p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
struct Json {
    enum Kind { nullv, boolean, number, string, array, object } kind = nullv;
    bool b = false, integer = false;
    double n = 0;
    std::string s;
    std::vector<Json> a;
    std::map<std::string, Json> o;
    const Json& at(const char* k) const {
        require(kind == object, "object required");
        auto it = o.find(k);
        require(it != o.end(), "missing key");
        return it->second;
    }
    std::string str() const {
        require(kind == string, "string required");
        return s;
    }
    int index(int lo, int hi) const {
        require(kind == number && integer && n >= lo && n <= hi, "integer bounds/type");
        return int(n);
    }
    double scalar() const {
        require(kind == number && std::isfinite(n), "finite number required");
        return n;
    }
    bool flag() const {
        require(kind == boolean, "boolean required");
        return b;
    }
    const std::vector<Json>& list(size_t count) const {
        require(kind == array && a.size() == count, "array size");
        return a;
    }
};
class JsonReader {
    const char* p;
    const char* end;
    size_t nodes = 0;
    void ws() {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p;
    }
    bool take(char c) {
        ws();
        if (p < end && *p == c) {
            ++p;
            return true;
        }
        return false;
    }
    unsigned hex4() {
        require(end - p >= 4, "unicode escape");
        unsigned v = 0;
        for (int i = 0; i < 4; ++i) {
            char c = *p++;
            int d = c >= '0' && c <= '9'   ? c - '0'
                    : c >= 'a' && c <= 'f' ? c - 'a' + 10
                    : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                           : -1;
            require(d >= 0, "hex escape");
            v = v * 16 + d;
        }
        return v;
    }
    std::string str() {
        require(take('"'), "string delimiter");
        std::string s;
        while (p < end) {
            unsigned char c = *p++;
            if (c == '"') return s;
            require(c >= 32, "string control");
            if (c != '\\') {
                s += char(c);
                continue;
            }
            require(p < end, "escape end");
            c = *p++;
            switch (c) {
                case '"':
                case '\\':
                case '/': s += char(c); break;
                case 'b': s += '\b'; break;
                case 'f': s += '\f'; break;
                case 'n': s += '\n'; break;
                case 'r': s += '\r'; break;
                case 't': s += '\t'; break;
                case 'u': {
                    unsigned v = hex4();
                    if (v >= 0xd800 && v <= 0xdbff) {
                        require(end - p >= 2 && p[0] == '\\' && p[1] == 'u', "surrogate");
                        p += 2;
                        unsigned w = hex4();
                        require(w >= 0xdc00 && w <= 0xdfff, "surrogate");
                        v = 0x10000 + ((v - 0xd800) << 10) + (w - 0xdc00);
                    } else
                        require(v < 0xdc00 || v > 0xdfff, "surrogate");
                    if (v < 128)
                        s += char(v);
                    else if (v < 2048) {
                        s += char(0xc0 | (v >> 6));
                        s += char(0x80 | (v & 63));
                    } else if (v < 65536) {
                        s += char(0xe0 | (v >> 12));
                        s += char(0x80 | ((v >> 6) & 63));
                        s += char(0x80 | (v & 63));
                    } else {
                        s += char(0xf0 | (v >> 18));
                        s += char(0x80 | ((v >> 12) & 63));
                        s += char(0x80 | ((v >> 6) & 63));
                        s += char(0x80 | (v & 63));
                    }
                    break;
                }
                default: require(false, "invalid escape");
            }
        }
        throw std::runtime_error("unterminated string");
    }
    Json value(unsigned depth) {
        require(depth <= 32 && ++nodes <= 200000, "JSON complexity");
        ws();
        require(p < end, "JSON end");
        Json j;
        if (*p == '{') {
            ++p;
            j.kind = Json::object;
            if (take('}')) return j;
            do {
                auto key = str();
                require(take(':'), "colon");
                auto v = value(depth + 1);
                require(j.o.emplace(key, std::move(v)).second, "duplicate JSON key");
            } while (take(','));
            require(take('}'), "object end");
            return j;
        }
        if (*p == '[') {
            ++p;
            j.kind = Json::array;
            if (take(']')) return j;
            do {
                j.a.push_back(value(depth + 1));
            } while (take(','));
            require(take(']'), "array end");
            return j;
        }
        if (*p == '"') {
            j.kind = Json::string;
            j.s = str();
            return j;
        }
        for (const char* lit : {"true", "false", "null"}) {
            size_t n = strlen(lit);
            if (size_t(end - p) >= n && !memcmp(p, lit, n)) {
                p += n;
                j.kind = lit[0] == 'n' ? Json::nullv : Json::boolean;
                j.b = lit[0] == 't';
                return j;
            }
        }
        const char* start = p;
        if (*p == '-') ++p;
        require(p < end && *p >= '0' && *p <= '9', "number");
        if (*p == '0')
            ++p;
        else
            while (p < end && *p >= '0' && *p <= '9') ++p;
        j.integer = true;
        if (p < end && *p == '.') {
            j.integer = false;
            ++p;
            const char* a = p;
            while (p < end && *p >= '0' && *p <= '9') ++p;
            require(p > a, "fraction");
        }
        if (p < end && (*p == 'e' || *p == 'E')) {
            j.integer = false;
            ++p;
            if (p < end && (*p == '+' || *p == '-')) ++p;
            const char* a = p;
            while (p < end && *p >= '0' && *p <= '9') ++p;
            require(p > a, "exponent");
        }
        std::string s(start, p);
        char* tail = nullptr;
        j.n = strtod(s.c_str(), &tail);
        require(tail == s.c_str() + s.size() && std::isfinite(j.n), "number range");
        j.kind = Json::number;
        return j;
    }

public:
    Json parse(const char* data, size_t n) {
        require(n && n <= 2 * 1024 * 1024, "JSON bytes");
        require(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, data, int(n), nullptr, 0) > 0, "UTF-8");
        p = data;
        end = data + n;
        nodes = 0;
        auto j = value(0);
        ws();
        require(p == end, "JSON trailing bytes");
        return j;
    }
};
inline bool token(const std::string& s, size_t cap) {
    if (s.empty() || s.size() > cap) return false;
    for (char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}
inline bool digest(const std::string& s) {
    if (s.size() != 64) return false;
    for (char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}
inline double det(const T& t) {
    const auto r = t.r;
    return r[0] * (r[4] * r[8] - r[5] * r[7]) - r[1] * (r[3] * r[8] - r[5] * r[6]) + r[2] * (r[3] * r[7] - r[4] * r[6]);
}
inline bool same_transform(const T& a, const T& b, double tol = 1e-6) {
    for (int i = 0; i < 9; ++i)
        if (std::abs(a.r[i] - b.r[i]) > tol) return false;
    return length(a.p - b.p) <= tol;
}
inline bool hierarchy_close(const T& a, const T& b) { // Python np.allclose(atol=1e-7, rtol=1e-5).
    for (int i = 0; i < 9; ++i)
        if (std::abs(a.r[i] - b.r[i]) > 1e-7 + 1e-5 * std::abs(b.r[i])) return false;
    const double x[] = {a.p.x, a.p.y, a.p.z}, y[] = {b.p.x, b.p.y, b.p.z};
    for (int i = 0; i < 3; ++i)
        if (std::abs(x[i] - y[i]) > 1e-7 + 1e-5 * std::abs(y[i])) return false;
    return true;
}
inline T matrix(const Json& j) {
    T t;
    auto& a = j.list(12);
    for (int i = 0; i < 9; ++i) t.r[i] = a[i].scalar();
    t.p = {a[9].scalar(), a[10].scalar(), a[11].scalar()};
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 3; ++k) {
            double v = 0;
            for (int z = 0; z < 3; ++z) v += t.r[z * 3 + i] * t.r[z * 3 + k];
            require(std::abs(v - (i == k ? 1. : 0.)) <= (i == k ? 2e-5 : 1e-5), "rotation orthogonality");
        }
    require(det(t) >= .99, "rotation determinant");
    return t;
}
struct Record {
    std::string model, family, signature;
    std::vector<std::string> names;
    std::vector<Entry> entries;
    Map map{};
    FootContact contacts[2]{};
    int duplicates = 0; // Repeated (case-insensitive) node names in this record
    void link() {
        map.name = model.c_str();
        map.count = int(entries.size());
        map.entries = entries.data();
        for (size_t i = 0; i < entries.size(); ++i) entries[i].name = names[i].c_str();
    }
};
// The installed third-party Override PFBCM/PFBCL/PFBCS (a second lhand_g finger chain + lhand hook nested under
// lhand_g), PFBIM (root-level Lhand/Rhand meshes) and a few NPC bodies (C_Jawa, N_Gran, N_RepCptMB, DP_MineMedOff)
// repeat node names. K2 loads them; this reader refused the whole record ("duplicate node"), so those bodies had no
// pose map, resolved tier=transform and played no JKA animation (live.log:29892 PFBCM map=none). Duplicates are now
// legal: a node's identity is its native preorder index + parent index (matches already compares that way, snapshot
// always kept duplicates and pose_runtime_v004.h Cache::bind_tree binds Parts by index under APPEAR01). The node
// signature still hashes every name in order, so a record only ever matches the exact tree it was measured from.
inline std::unique_ptr<Record> record(const Json& j) {
    auto m = std::make_unique<Record>();
    m->model = j.at("model").str();
    m->family = j.at("family").str();
    m->signature = j.at("node_signature").str();
    require(token(m->model, 32) && token(m->family, 128) && digest(m->signature) && digest(j.at("source_sha256").str()),
            "record identity");
    auto tier = j.at("tier").str();
    require(tier == "exact" || tier == "family", "map tier");
    int n = j.at("node_count").index(1, max_nodes);
    const auto& es = j.at("entries").list(n);
    m->entries.resize(n);
    std::set<std::string> names;
    std::string signature;
    for (int i = 0; i < n; ++i) {
        auto name = es[i].at("name").str();
        require(!name.empty() && name.size() <= 63, "node name size");
        for (unsigned char c : name) require(c > 0 && c < 128, "node ASCII");
        if (!names.insert(lower(name)).second) ++m->duplicates;
        m->names.push_back(name);
        signature += lower(name);
        signature += '\0';
        auto& e = m->entries[i];
        e.parent = es[i].at("parent").index(-1, i - 1);
        require((i == 0) == (e.parent == -1), "root index");
        e.source = es[i].at("source").index(-1, 52);
        e.rest = matrix(es[i].at("rest"));
        e.bind = matrix(es[i].at("bind"));
        const T expected = e.parent < 0 ? e.rest : mul(m->entries[e.parent].bind, e.rest);
        require(hierarchy_close(expected, e.bind), "bind hierarchy");
    }
    require(sha256(signature.data(), signature.size()) == m->signature, "node signature");
    const auto& ls = j.at("limbs").list(4);
    for (int i = 0; i < 4; ++i) {
        const auto& l = ls[i];
        auto& x = m->map.limbs[i];
        x = {l.at("a").index(-1, n - 1),      l.at("b").index(-1, n - 1), l.at("e").index(-1, n - 1),
             l.at("helper").index(-1, n - 1), l.at("sa").index(-1, 52),   l.at("sb").index(-1, 52),
             l.at("se").index(-1, 52),        l.at("leg").flag()};
        require(x.leg == (i % 2 == 0), "limb order");
        if (x.a < 0 || x.b < 0 || x.e < 0 || x.sa < 0 || x.sb < 0 || x.se < 0)
            require(x.a == -1 && x.b == -1 && x.e == -1 && x.helper == -1 && x.sa == -1 && x.sb == -1 && x.se == -1,
                    "partial limb");
    }
    const auto& cs = j.at("contacts").list(2);
    for (int i = 0; i < 2; ++i) {
        auto& c = m->contacts[i];
        const auto& v = cs[i];
        int node = v.at("node").index(-1, n - 1);
        c.valid = v.at("valid").flag();
        auto method = v.at("method").str();
        require(method == "none" || method == "skin" || method == "foot_mesh_bounds", "contact method");
        require(c.valid == (method != "none") && (!c.valid || node >= 0), "contact validity");
        const auto& corners = v.at("corners").list(8);
        for (int k = 0; k < 8; ++k) {
            const auto& xyz = corners[k].list(3);
            c.corners[k] = {xyz[0].scalar(), xyz[1].scalar(), xyz[2].scalar()};
        }
        c.knee_radius = v.at("knee_radius").scalar();
        require(c.knee_radius >= 0, "knee radius");
        if (c.valid) require(node == m->map.limbs[i * 2].e, "contact limb mismatch");
    }
    m->link();
    return m;
}
struct Pack {
    std::vector<std::unique_ptr<Record>> maps;
    bool ready = false;
    std::string error;
    // The bound GLA's 53 converted base transforms (bind_source), kept for the runtime fallback map of an unmeasured
    // biped body (appearance_map_APPEAR01_v001.h synthesize); same offset formula as the pack records.
    T gla_source[53]{};
    bool gla_bound = false;
    uint64_t generation = 0;
    bool load(const std::vector<unsigned char>& bytes) {
        ++generation;
        // No partial publication and no stale maps after a failed reload.
        maps.clear();
        ready = false;
        error.clear();
        try {
            require(bytes.size() >= 64 && bytes.size() <= 64 + 64 * 1024 * 1024, "pack size");
            const auto* h = bytes.data();
            require(!memcmp(h, "AP01MAP\0", 8) && u32(h + 8) == 1 && u32(h + 12) == 1, "pack version");
            require(u32(h + 16) == 0xb7272e82, "pack source CRC");
            uint32_t count = u32(h + 20);
            uint64_t size = uint64_t(u32(h + 24)) | (uint64_t(u32(h + 28)) << 32);
            require(count <= 4096 && size == bytes.size() - 64, "payload size");
            const char* hex = "0123456789abcdef";
            std::string sum;
            for (int i = 32; i < 64; ++i) {
                sum += hex[h[i] >> 4];
                sum += hex[h[i] & 15];
            }
            require(sha256(h + 64, size_t(size)) == sum, "payload checksum");
            std::vector<std::unique_ptr<Record>> pending;
            std::set<std::string> names;
            size_t pos = 64;
            for (uint32_t i = 0; i < count; ++i) {
                require(bytes.size() - pos >= 4, "record length");
                uint32_t n = u32(h + pos);
                pos += 4;
                require(n && n <= 2 * 1024 * 1024 && n <= bytes.size() - pos, "record size");
                auto m = record(JsonReader{}.parse((char*)h + pos, n));
                pos += n;
                require(names.insert(m->model).second, "duplicate map");
                pending.push_back(std::move(m));
            }
            require(pos == bytes.size(), "pack trailing bytes");
            maps = std::move(pending);
            return true;
        } catch (const std::exception& e) {
            error = e.what();
            return false;
        }
    }
    const Record* find(const std::string& name) const {
        for (const auto& m : maps)
            if (m->model == lower(name)) return m.get();
        return nullptr;
    }
    const FootContact* contacts(const Map& m) const {
        for (const auto& r : maps)
            if (&r->map == &m) return r->contacts;
        return nullptr;
    }
};
inline uint32_t crc32(const std::vector<unsigned char>& b) {
    uint32_t c = ~0u;
    for (auto v : b) {
        c ^= v;
        for (int i = 0; i < 8; ++i) c = (c >> 1) ^ (0xedb88320u & uint32_t(-int(c & 1)));
    }
    return ~c;
}
inline T orthogonal(T t) { // Polar factor, matching the offline SVD for nonsingular positive determinant bases.
    for (int k = 0; k < 8; ++k) {
        double d = det(t);
        require(std::isfinite(d) && d > .1, "GLA basis");
        auto r = t.r;
        double c[9] = {r[4] * r[8] - r[5] * r[7], r[5] * r[6] - r[3] * r[8], r[3] * r[7] - r[4] * r[6],
                       r[2] * r[7] - r[1] * r[8], r[0] * r[8] - r[2] * r[6], r[1] * r[6] - r[0] * r[7],
                       r[1] * r[5] - r[2] * r[4], r[2] * r[3] - r[0] * r[5], r[0] * r[4] - r[1] * r[3]};
        for (int i = 0; i < 9; ++i) t.r[i] = (t.r[i] + c[i] / d) * .5;
    }
    return t;
}
inline bool bind_source(Pack& p, const std::vector<unsigned char>& gla) {
    p.ready = false;
    p.gla_bound = false;
    try {
        require(gla.size() >= 312 && crc32(gla) == 0xb7272e82, "player GLA CRC");
        const auto* b = gla.data();
        require(!memcmp(b, "2LGA", 4) && u32(b + 4) == 6 && u32(b + 84) == 53 && u32(b + 96) == gla.size(),
                "GLA header");
        T source[53];
        for (int i = 0; i < 53; ++i) {
            size_t off = 100ull + u32(b + 100 + 4 * i);
            require(off <= gla.size() && gla.size() - off >= 172, "GLA skeleton bounds");
            T t;
            float a[12];
            memcpy(a, b + off + 72, sizeof(a));
            for (float v : a) require(std::isfinite(v), "GLA finite");
            for (int r = 0; r < 3; ++r)
                for (int c = 0; c < 3; ++c) t.r[r * 3 + c] = a[r * 4 + c] * (r < 2 ? -1 : 1);
            t.p = {-a[3] / 36., -a[7] / 36., a[11] / 36.};
            source[i] = orthogonal(t);
        }
        for (auto& m : p.maps)
            for (auto& e : m->entries) e.offset = e.source < 0 ? T{} : mul(inverse(source[e.source]), e.bind);
        for (int i = 0; i < 53; ++i) p.gla_source[i] = source[i];
        p.gla_bound = true;
        p.ready = true;
        return true;
    } catch (const std::exception& e) {
        p.error = e.what();
        return false;
    }
}
inline bool glob(const std::string& pattern, const std::string& text) {
    size_t p = 0, t = 0, star = std::string::npos, retry = 0;
    while (t < text.size()) {
        if (p < pattern.size() && (pattern[p] == '?' || pattern[p] == text[t])) {
            ++p;
            ++t;
        } else if (p < pattern.size() && pattern[p] == '*') {
            star = p++;
            retry = t;
        } else if (star != std::string::npos) {
            p = star + 1;
            t = ++retry;
        } else
            return false;
    }
    while (p < pattern.size() && pattern[p] == '*') ++p;
    return p == pattern.size();
}
struct Facts {
    std::string label, model, supermodel, race, modeltype;
};
struct Rule {
    std::string id, enemy = "@trooper", ally = "@trooper", floor = "transform";
    std::array<std::string, 5> match{};
    bool allow = true, fallback = false, canonical = true;
};
inline bool canonical_template(const std::string& name) {
    auto n = lower(name);
    // Same humanoid whitelist accepted by the existing NPC grant planner; no unrecognized/nonhumanoid template may
    // consume pose-v2 humanoid bones.
    for (const char* prefix : {"reborn", "jedi", "tavion", "desann", "alora", "rosh"})
        if (n.compare(0, strlen(prefix), prefix) == 0) return true;
    return n == "@trooper" || n == "@fencer" || n == "@forceuser" || n == "stormtrooper" || n == "imperial" ||
           n == "rodian" || n == "weequay";
}
inline void rule_value(Rule& r, const std::string& k, const std::string& v) {
    const char* keys[] = {"label", "model", "supermodel", "race", "modeltype"};
    for (int i = 0; i < 5; ++i)
        if (k == keys[i]) {
            require(v.find_first_of("[]") == v.npos, "unsupported glob syntax");
            r.match[i] = lower(v);
            return;
        }
    if (k == "tier_floor") {
        require(v == "exact" || v == "family" || v == "transform", "tier floor");
        r.floor = v;
    } else if (k == "allow_transform" || k == "fallback_only") {
        require(v == "0" || v == "1", "rule flag");
        (k == "allow_transform" ? r.allow : r.fallback) = v == "1";
    } else if (k == "ja_enemy")
        r.enemy = v;
    else if (k == "ja_ally")
        r.ally = v;
    else
        require(k == "contact" || k == "feet", "unknown family key");
    r.canonical = canonical_template(r.enemy) && canonical_template(r.ally);
}
struct Rules {
    std::vector<Rule> all;
    std::string error;
    bool load(const std::string& text) {
        all.clear();
        error.clear();
        try {
            require(text.size() <= 2 * 1024 * 1024, "INI size");
            std::istringstream in(text);
            std::string line, sec;
            std::set<std::string> sections, keys;
            Rule* r = nullptr;
            bool version = false;
            while (std::getline(in, line)) {
                auto comment = line.find(';');
                if (comment != line.npos) line.resize(comment);
                line = trim(line);
                if (line.empty()) continue;
                if (line.front() == '[') {
                    require(line.back() == ']', "section");
                    sec = lower(trim(line.substr(1, line.size() - 2)));
                    require(sections.insert(sec).second, "duplicate section");
                    keys.clear();
                    r = nullptr;
                    if (sec.compare(0, 7, "family.") == 0) {
                        Rule a;
                        a.id = sec.substr(7);
                        require(token(a.id, 128) && all.size() < 4096, "family ID/count");
                        all.push_back(a);
                        r = &all.back();
                    } else
                        require(sec == "format", "unknown section");
                    continue;
                }
                auto eq = line.find('=');
                require(eq != line.npos, "INI assignment");
                auto k = lower(trim(line.substr(0, eq))), v = trim(line.substr(eq + 1));
                require(keys.insert(k).second, "duplicate INI key");
                if (r)
                    rule_value(*r, k, v);
                else {
                    require(sec == "format", "INI preamble");
                    if (k == "version") {
                        require(v == "1", "INI version");
                        version = true;
                    } else if (k == "default_family")
                        require(v == "unknown", "default family");
                    else if (k == "units_per_metre")
                        require(v == "36", "unit scale");
                    else
                        require(k == "skin_weight_threshold" || k == "knee_slice_m" || k == "knee_margin_m",
                                "format key");
                }
            }
            require(version && !all.empty(), "missing rules");
            bool def = false;
            for (auto& a : all)
                if (a.id == "unknown" && a.match[1] == "*") def = true;
            require(def, "missing default");
            return true;
        } catch (const std::exception& e) {
            error = e.what();
            all.clear();
            return false;
        }
    }
    const Rule* choose(const Facts& f) const {
        const std::string values[] = {lower(f.label), lower(f.model), lower(f.supermodel), lower(f.race),
                                      lower(f.modeltype)};
        const Rule* best = nullptr;
        std::array<int, 18> score_best{};
        bool explicit_best = false;
        for (const auto& r : all) {
            bool ok = true;
            std::array<int, 18> score{};
            for (int i = 0; i < 5; ++i) {
                if (r.match[i].empty()) continue;
                std::istringstream split(r.match[i]);
                std::string pat;
                std::array<int, 3> v{-1, 0, 0};
                while (std::getline(split, pat, ',')) {
                    pat = trim(pat);
                    if (!glob(pat, values[i])) continue;
                    int literal = 0;
                    for (char c : pat)
                        if (c != '*' && c != '?') ++literal;
                    std::array<int, 3> a{pat != "*", pat.find_first_of("*?") == pat.npos, literal};
                    v = std::max(v, a);
                }
                if (v[0] < 0) {
                    ok = false;
                    break;
                }
                for (int k = 0; k < 3; ++k) {
                    score[k] += v[k];
                    score[3 + i * 3 + k] = v[k];
                }
            }
            if (!ok) continue;
            bool ex = r.id != "unknown" && !r.fallback;
            if (!best || (ex && !explicit_best) ||
                (ex == explicit_best && (score > score_best || (score == score_best && r.id < best->id)))) {
                best = &r;
                score_best = score;
                explicit_best = ex;
            }
        }
        return best;
    }
};
enum class Tier { none, disabled, exact, family, transform };
inline const char* tier_name(Tier t) {
    const char* a[] = {"none", "disabled", "exact", "family", "transform"};
    return a[int(t)];
}
inline Tier policy(const Rule& r, bool exact, bool family, bool enabled = true, bool require_map = true,
                   bool global_transform = false, bool legacy_map = false, bool canonical = true) {
    if (!enabled) return legacy_map ? Tier::exact : global_transform || !require_map ? Tier::transform : Tier::none;
    if (canonical && exact) return Tier::exact;
    if (canonical && family && r.floor != "exact") return Tier::family;
    return r.allow && r.floor == "transform" ? Tier::transform : Tier::disabled;
}
} // namespace kja_appear

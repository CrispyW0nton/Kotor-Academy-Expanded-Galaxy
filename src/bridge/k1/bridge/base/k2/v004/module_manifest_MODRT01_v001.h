#pragma once
// K2 module manifest. 2.0-only.
//  The manifest is the [manifest] + [manifest.<module>] sections of <K2>/patches/kja_modules.ini. Those sections are
//  additive: MOD01b's kja_modb::parse_ini (K2 and JA) reads only [defaults]/[module.<m>] and skips any other section
//  whose lines are key=value. A module is READY for K2 only when its row is complete and its content file at the
//  install location hashes to the listed sha256. Everything else is refused (fail closed).
//
//    [manifest]
//    schema=KJA.MODRT01.manifest.v1      required as soon as one row exists
//    root=<absolute install directory>   e.g. ...\JAPassthroughK2\runtime\ja\base (the JA install location)
//    profile=director_test_c007          free label, logged
//    verify_content=1                    0 = trust the JA-side launch check only (logged as verify=0)
//    legacy_modules=plcaa                modules allowed without a row while JA's own map is kja_<module>
//    [manifest.101per]
//    status=READY                        anything else = not ready
//    map=kja_101per                      must equal kja_<module> (MOD01b v2 derives the JA map from the module)
//    content=kja_peragus_c007_v001.pk3   relative to root: the installed pk3 or loose maps/kja_<m>.bsp
//    content_sha256=<64 hex>             sha256 of that content file
//    map_sha256=<64 hex>                 optional: the BSP inside (the JA launch check verifies it)
//    objects2_sha256=<64 hex>            optional
//    units_per_metre=36                  only 36 is supported by protocol v2
//    origin=0,0,0                        JA = (K2 + origin) * 36; only 0,0,0 is supported by protocol v2
//    spawn=1.6342,23.965,9.055           optional generator-validated entry point (K2 metres), logged
//    spawn_yaw=0                         optional
//    generator=<text>                    optional provenance, logged
//    x_<anything>=<text>                 ignored (forward-compatible generator metadata)
//    x_hold=<text>                       C009DFIX D2: kept on the row (first 64 characters, '"' -> '\'') for the MODRT01 HOLD log line
#include "../../protocol/kja_module_MODRT01_v001.h"
#include "../../protocol/kja_module_core_MOD01b_v001.h"
#include <string>
#include <vector>
#include <sstream>
#include <locale>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")
#endif
namespace kja_modrt {
inline std::string trim(const std::string& s) {
    auto a = s.find_first_not_of(" \t\r\n");
    if (a == s.npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
inline std::string lower(std::string s) {
    for (auto& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c + 32);
    return s;
}
inline bool hex64(const std::string& s) {
    if (s.size() != 64) return false;
    for (char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}
inline bool floats(const std::string& text, float* out, int count) {
    std::stringstream in(text);
    std::string part;
    int n = 0;
    while (std::getline(in, part, ',')) {
        part = trim(part);
        if (n >= count || part.empty()) return false;
        std::istringstream number(part);
        number.imbue(std::locale::classic());
        float v = 0;
        if (!(number >> v) || number.peek() != std::char_traits<char>::eof() || !std::isfinite(v)) return false;
        out[n++] = v;
    }
    return n == count;
}
inline bool safe_relative(const std::string& p) {
    if (p.empty() || p.size() > 200 || p[0] == '/' || p[0] == '\\' || p.find(':') != p.npos || p.find("..") != p.npos)
        return false;
    for (unsigned char c : p)
        if (c < 32 || c == '"' || c == '*' || c == '?' || c == '<' || c == '>' || c == '|') return false;
    return true;
}
struct Row {
    std::string module, status, map, content, content_sha256, map_sha256, objects2_sha256, generator;
    float units = 36.f, origin[3]{0, 0, 0}, spawn[3]{0, 0, 0}, spawn_yaw = 0;
    bool has_spawn = false, bad = false;
    std::string error;
    std::string hold; // x_hold (why the row is not READY), logged only
};
inline bool row_key(Row& r, const std::string& k, const std::string& v) {
    if (k == "status")
        r.status = v;
    else if (k == "map")
        r.map = v;
    else if (k == "content")
        r.content = v;
    else if (k == "content_sha256") {
        r.content_sha256 = lower(v);
        if (!hex64(r.content_sha256)) return false;
    } else if (k == "map_sha256") {
        r.map_sha256 = lower(v);
        if (!v.empty() && !hex64(r.map_sha256)) return false;
    } else if (k == "objects2_sha256") {
        r.objects2_sha256 = lower(v);
        if (!v.empty() && !hex64(r.objects2_sha256)) return false;
    } else if (k == "units_per_metre") {
        float u = 0;
        if (!floats(v, &u, 1)) return false;
        r.units = u;
    } else if (k == "origin") {
        if (!floats(v, r.origin, 3)) return false;
    } else if (k == "spawn") {
        if (v.empty())
            r.has_spawn = false;
        else {
            if (!floats(v, r.spawn, 3)) return false;
            r.has_spawn = true;
        }
    } else if (k == "spawn_yaw") {
        if (!v.empty() && !floats(v, &r.spawn_yaw, 1)) return false;
    } else if (k == "generator")
        r.generator = v;
    else if (k == "x_hold") {
        r.hold = v.substr(0, 64);
        for (auto& c : r.hold)
            if (c == '"') c = '\'';
    } else if (k.rfind("x_", 0) == 0) {
    } else
        return false;
    return true;
}
struct Manifest {
    bool present = false, ok = true, verify = true;
    std::string schema, profile, error;
    std::wstring root;
    std::vector<std::string> legacy{"plcaa"};
    std::vector<Row> rows;
    const Row* find(const char* m) const {
        for (const auto& r : rows)
            if (!_stricmp(r.module.c_str(), m)) return &r;
        return nullptr;
    }
    bool is_legacy(const char* m) const {
        for (const auto& l : legacy)
            if (l == m || l == kja_modb::policy_module(m)) return true;
        return false;
    }
    // (L9): a typo in the hand-merged INI must not hold the legacy exemption. A malformed manifest keeps the list
    // parsed before the error (default plcaa); a malformed legacy_modules list itself means the default.
    bool legacy_exempt(const char* m) const {
        if (!ok && error == "legacy_modules") return kja_modb::arena_module(m);
        return is_legacy(m);
    }
};
inline std::wstring widen(const std::string& s) {
#ifdef _WIN32
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(size_t(n), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), &w[0], n);
    return w;
#else
    return std::wstring(s.begin(), s.end());
#endif
}
inline bool absolute_dir(const std::wstring& s) {
    return s.size() >= 3 && iswalpha(s[0]) && s[1] == L':' && (s[2] == L'\\' || s[2] == L'/') && s.find(L'"') == s.npos;
}
// Never throws on bad text: a malformed [manifest] makes the whole manifest refused; a malformed row refuses that row.
inline bool parse_manifest(const std::string& text, Manifest& out) {
    Manifest m;
    m.present = true;
    std::stringstream in(text);
    std::string line, section;
    int row = -1;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line[0] == '[') {
            if (line.back() != ']') {
                m.ok = false;
                m.error = "bad_section";
                break;
            }
            section = line.substr(1, line.size() - 2);
            row = -1;
            if (section.rfind("manifest.", 0) == 0) {
                const std::string name = section.substr(9);
                if (!kja_modb::name_valid(name.c_str())) {
                    m.ok = false;
                    m.error = "bad_row_name";
                    break;
                }
                if (m.find(name.c_str())) {
                    m.ok = false;
                    m.error = "duplicate_row";
                    break;
                }
                m.rows.push_back(Row{});
                row = int(m.rows.size()) - 1;
                m.rows[size_t(row)].module = name;
            }
            continue;
        }
        const auto eq = line.find('=');
        if (eq == line.npos) {
            m.ok = false;
            m.error = "line_without_equals";
            break;
        }
        const std::string k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
        if (section == "manifest") {
            if (k == "schema")
                m.schema = v;
            else if (k == "profile")
                m.profile = v;
            else if (k == "root") {
                m.root = widen(v);
                if (!v.empty() && !absolute_dir(m.root)) {
                    m.ok = false;
                    m.error = "root_not_absolute";
                    break;
                }
            } else if (k == "verify_content") {
                if (v != "0" && v != "1") {
                    m.ok = false;
                    m.error = "verify_content";
                    break;
                }
                m.verify = v == "1";
            } else if (k == "legacy_modules") {
                m.legacy.clear();
                std::stringstream parts(v);
                std::string p;
                while (std::getline(parts, p, ',')) {
                    p = trim(p);
                    if (p.empty()) continue;
                    if (!kja_modb::name_valid(p.c_str()) || m.legacy.size() >= 16) {
                        m.ok = false;
                        m.error = "legacy_modules";
                        break;
                    }
                    m.legacy.push_back(p);
                }
                if (!m.ok) break;
            } else if (k.rfind("x_", 0) != 0) {
                m.ok = false;
                m.error = "unknown_manifest_key";
                break;
            }
        } else if (row >= 0) {
            auto& r = m.rows[size_t(row)];
            if (!r.bad && !row_key(r, k, v)) {
                r.bad = true;
                r.error = "bad_key_" + k;
            }
        }
    }
    if (m.ok && !m.rows.empty() && m.schema != KJA_MODRT_SCHEMA) {
        m.ok = false;
        m.error = "schema";
    }
    out = std::move(m);
    return out.ok;
}
enum class RowState { ready, no_row, not_ready, invalid, transform };
inline RowState classify(const Manifest& m, const char* module, const Row*& r, std::string& why) {
    r = nullptr;
    if (!m.present) {
        why = "manifest_missing";
        return RowState::no_row;
    }
    if (!m.ok) {
        why = "manifest_" + m.error;
        return RowState::invalid;
    }
    r = m.find(module);
    if (!r) {
        why = "no_row";
        return RowState::no_row;
    }
    if (r->bad) {
        why = r->error;
        return RowState::invalid;
    }
    if (r->status != "READY") {
        why = "status_" + (r->status.empty() ? std::string("empty") : r->status);
        return RowState::not_ready;
    }
    if (r->map != kja_modb::map_name(module)) {
        why = "map_name";
        return RowState::invalid;
    }
    if (kja_modb::campaign_session.campaign == kja_modb::Campaign::k1 && kja_modb::k1_developer_foundry(module) &&
        (!m.verify || r->content != "kja_mod_kja_foundry_31cec243.pk3" ||
         r->content_sha256 != "15f31ca982f1ad82c9b8ec865c0e62e5a7cf3d42addca4ea1ca5166c2e02db14" ||
         r->map_sha256 != "31cec243106db25c597d43741af13808c04dfdf36913c84af2c16d08e0703f16" ||
         r->objects2_sha256 != "c552a226bfa7ec73aa24cff679a56ba2c328f7a1c31bac60b3fbe63ce41e4915")) {
        why = "developer_foundry_content";
        return RowState::invalid;
    }
    if (!safe_relative(r->content)) {
        why = "content_path";
        return RowState::invalid;
    }
    if (!hex64(r->content_sha256)) {
        why = "content_sha256";
        return RowState::invalid;
    }
    if (m.verify && !absolute_dir(m.root)) {
        why = "root_missing";
        return RowState::invalid;
    }
    if (r->units != 36.f) {
        why = "units_per_metre";
        return RowState::transform;
    }
    if (r->origin[0] != 0.f || r->origin[1] != 0.f || r->origin[2] != 0.f) {
        why = "origin";
        return RowState::transform;
    }
    why = "ready";
    return RowState::ready;
}
#ifdef _WIN32
inline bool sha256_file(const wchar_t* path, std::string& hex, uint64_t& bytes) {
    hex.clear();
    bytes = 0;
    HANDLE f =
        CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    bool ok = false;
    if (BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0)) &&
        BCRYPT_SUCCESS(BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0))) {
        std::vector<unsigned char> buffer(size_t(1) << 20);
        ok = true;
        for (;;) {
            DWORD got = 0;
            if (!ReadFile(f, buffer.data(), DWORD(buffer.size()), &got, nullptr)) {
                ok = false;
                break;
            }
            if (!got) break;
            if (!BCRYPT_SUCCESS(BCryptHashData(h, buffer.data(), got, 0))) {
                ok = false;
                break;
            }
            bytes += got;
        }
        unsigned char d[32]{};
        if (ok) ok = BCRYPT_SUCCESS(BCryptFinishHash(h, d, 32, 0));
        if (ok) {
            static const char x[] = "0123456789abcdef";
            hex.resize(64);
            for (int i = 0; i < 32; ++i) {
                hex[size_t(2 * i)] = x[d[i] >> 4];
                hex[size_t(2 * i + 1)] = x[d[i] & 15];
            }
        }
    }
    if (h) BCryptDestroyHash(h);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    CloseHandle(f);
    return ok;
}
inline std::wstring content_path(const Manifest& m, const Row& r) {
    std::wstring rel = widen(r.content);
    for (auto& c : rel)
        if (c == L'/') c = L'\\';
    std::wstring root = m.root;
    while (!root.empty() && (root.back() == L'\\' || root.back() == L'/')) root.pop_back();
    return root + L"\\" + rel;
}
enum class Content { ok, missing, mismatch, unverified };
// Cache unchanged local files by identity and change time. Unsupported stamps require a fresh hash.
struct ContentCache {
    struct Item {
        std::wstring path;
        uint64_t size = 0, mtime = 0, index = 0;
        DWORD volume = 0;
        LONGLONG changed = 0;
        std::string sha;
    };
    std::vector<Item> items;
    uint64_t last_bytes = 0, last_ms = 0;
    bool last_hashed = false;
    Content check(const Manifest& m, const Row& r) {
        last_bytes = 0;
        last_ms = 0;
        last_hashed = false;
        if (!m.verify) return Content::unverified;
        const std::wstring path = content_path(m, r);
        struct FileLease {
            HANDLE handle;
            ~FileLease() {
                if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
            }
        } lease{CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                            nullptr)};
        BY_HANDLE_FILE_INFORMATION a{};
        if (lease.handle == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(lease.handle, &a) ||
            (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            return Content::missing;
        FILE_BASIC_INFO stamp{};
        const uint64_t index = (uint64_t(a.nFileIndexHigh) << 32) | a.nFileIndexLow;
        // The optional change-time query accelerates repeat reads. Its absence requires hashing.
        static const auto basic_info = reinterpret_cast<decltype(&GetFileInformationByHandleEx)>(
            GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetFileInformationByHandleEx"));
        const bool cacheable = index && basic_info && basic_info(lease.handle, FileBasicInfo, &stamp, sizeof(stamp)) &&
                               stamp.ChangeTime.QuadPart > 0;
        const uint64_t size = (uint64_t(a.nFileSizeHigh) << 32) | a.nFileSizeLow,
                       mtime = (uint64_t(a.ftLastWriteTime.dwHighDateTime) << 32) | a.ftLastWriteTime.dwLowDateTime;
        Item* hit = nullptr;
        for (auto& i : items)
            if (i.path == path) {
                hit = &i;
                break;
            }
        if (!cacheable || !hit || hit->size != size || hit->mtime != mtime || hit->index != index ||
            hit->volume != a.dwVolumeSerialNumber || hit->changed != stamp.ChangeTime.QuadPart) {
            const uint64_t t0 = GetTickCount64();
            std::string sha;
            uint64_t bytes = 0;
            if (!sha256_file(path.c_str(), sha, bytes) || bytes != size) return Content::missing;
            if (!hit) {
                if (items.size() >= 64) items.erase(items.begin());
                items.push_back({});
                hit = &items.back();
            }
            hit->index = index;
            hit->volume = a.dwVolumeSerialNumber;
            hit->changed = stamp.ChangeTime.QuadPart;
            hit->path = path;
            hit->size = size;
            hit->mtime = mtime;
            hit->sha = sha;
            last_hashed = true;
            last_bytes = bytes;
            last_ms = GetTickCount64() - t0;
        } else
            last_bytes = size;
        return hit->sha == r.content_sha256 ? Content::ok : Content::mismatch;
    }
};
#endif
}

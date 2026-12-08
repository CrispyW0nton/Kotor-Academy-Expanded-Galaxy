#pragma once
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <future>
#include <memory>
#include <set>
#include <map>
#include <algorithm>
#include <vector>
#include <string>
#include <stdexcept>
#include <cstdint>
#include <cstring>
#include <cctype>
#include <chrono>
#include <thread>

// Disk-only worker. No pointers into the VM, game resource manager or graphics context.
namespace console363_items {
namespace fs = std::filesystem;
using Bytes = std::string;
using U = uint32_t;
struct WorkerSlice {
    using Clock = std::chrono::steady_clock;
    Clock::time_point deadline = Clock::now() + std::chrono::microseconds(650);
    void yield_if_due() {
        if (Clock::now() < deadline) return;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        deadline = Clock::now() + std::chrono::microseconds(650);
    }
};
struct Item {
    std::string ref, name, group, icon, stat, key;
    int base = -1, stack = 1, price = 0, slots = 0, page = -1, cell = 0;
    U bytes = 0;
    uint64_t digest = 0;
    bool plot = false;
};
struct Index {
    std::string module, error;
    std::vector<Item> rows;
    std::vector<std::string> hidden;
    uint64_t fingerprint = 14695981039346656037ull;
    bool cached = false;
};
inline std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c += 32;
    return s;
}
inline bool resref(const std::string& s) {
    return !s.empty() && s.size() <= 16 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == s.npos;
}
inline bool fits(size_t size, size_t at, size_t count) {
    return at <= size && count <= size - at;
}
inline U number(const Bytes& s, size_t at, size_t width = 4) {
    if (!fits(s.size(), at, width)) throw std::runtime_error("truncated field");
    U value = 0;
    for (size_t i = 0; i < width; ++i) value |= U(uint8_t(s[at + i])) << (8 * i);
    return value;
}
inline std::string field(const Bytes& b, size_t pos, size_t n) {
    if (!fits(b.size(), pos, n)) throw std::runtime_error("truncated name");
    auto value = b.substr(pos, n);
    value.resize(std::min(value.size(), value.find('\0')));
    return value;
}
inline Bytes read(const fs::path& f, uint64_t offset, size_t n) {
    if (n > 64 * 1024 * 1024) throw std::runtime_error("resource exceeds index budget");
    std::ifstream file(f, std::ios::binary);
    file.seekg(offset);
    Bytes data(n, '\0');
    if (!file.read(data.data(), n)) throw std::runtime_error("cannot read " + f.filename().string());
    return data;
}
inline void mix(uint64_t& hash, const std::string& s) {
    for (unsigned char c : s) {
        hash ^= c;
        hash *= 1099511628211ull;
    }
    hash ^= 0xff;
    hash *= 1099511628211ull;
}
inline int integer(const std::string& s, int fallback = 0) {
    try {
        size_t used = 0;
        int n = std::stoi(s, &used, 0);
        return used == s.size() ? n : fallback;
    } catch (...) {
        return fallback;
    }
}
inline std::string category(std::string label, const std::string& ref, bool plot) {
    label = lower(label);
    if (ref.find("kja_bh") == 0 || ref.find("kj256_") == 0 || ref.find("hka01_") == 0 || ref.find("hunter") == 0)
        return "Bounty hunter";
    if (label.find("datapad") != label.npos) return "Datapads";
    if (plot) return "Quest";
    for (const auto& rule : std::initializer_list<std::pair<const char*, const char*>>{
             {"crystal", "Crystals"},    {"upgrade", "Upgrades"},     {"saber", "Lightsabers"},
             {"grenade", "Grenades"},    {"mine", "Mines"},           {"implant", "Implants"},
             {"belt", "Belts"},          {"gauntlet", "Gloves"},      {"glove", "Gloves"},
             {"head", "Masks"},          {"mask", "Masks"},           {"robe", "Robes"},
             {"armor", "Armour"},        {"armour", "Armour"},        {"credit", "Credits"},
             {"med", "Medical / stims"}, {"stim", "Medical / stims"}, {"drug", "Medical / stims"},
             {"pistol", "Blasters"},     {"rifle", "Blasters"},       {"blaster", "Blasters"},
             {"carbine", "Blasters"},    {"sword", "Swords"},         {"blade", "Blades"},
             {"staff", "Staves"},        {"melee", "Melee"}})
        if (label.find(rule.first) != label.npos) return rule.second;
    return "Gear";
}
struct Resource {
    fs::path path;
    U offset = 0, size = 0;
};
struct Providers {
    std::map<std::string, Resource> items;
    std::set<std::string> models;
    Resource base;
    void put(std::string key, U type, const Resource& r) {
        key = lower(key);
        if (!resref(key)) return;
        if (type == 2025 && key != "k363_spawnmark") items[key] = r;
        if (type == 2002) models.insert(key);
        if (type == 2017 && key == "baseitems") base = r;
    }
};
inline void archive(const fs::path& p, Providers& out) {
    WorkerSlice slice;
    const auto h = read(p, 0, 64);
    bool rim = h.substr(0, 8) == "RIM V1.0";
    if (!rim && h.substr(0, 8) != "MOD V1.0" && h.substr(0, 8) != "ERF V1.0")
        throw std::runtime_error("unsupported module archive");
    U n = number(h, rim ? 12 : 16), stride = rim ? 32 : 24;
    if (n > 262144) throw std::runtime_error("module directory too large");
    auto keys = read(p, number(h, rim ? 16 : 24), size_t(n) * stride);
    auto refs = rim ? Bytes{} : read(p, number(h, 28), size_t(n) * 8);
    for (U i = 0; i < n; ++i) {
        slice.yield_if_due();
        size_t k = i * stride;
        U type = number(keys, k + (rim ? 16 : 20), rim ? 4 : 2);
        if (type != 2002 && type != 2025 && type != 2017) continue;
        const U id = rim ? i : number(keys, k + 16);
        if (id >= n) throw std::runtime_error("invalid module resource ID");
        const auto& dir = rim ? keys : refs;
        size_t pos = rim ? k + 24 : size_t(id) * 8;
        out.put(field(keys, k, 16), type, {p, number(dir, pos), number(dir, pos + 4)});
    }
}
inline fs::path relative_bif(const Bytes& key, U at, U length) {
    std::string s = field(key, at, length);
    std::replace(s.begin(), s.end(), '\\', '/');
    fs::path p(s);
    if (p.empty() || p.has_root_path() || s.find(':') != s.npos) throw std::runtime_error("invalid KEY path");
    for (auto& part : p)
        if (part == "..") throw std::runtime_error("invalid KEY component");
    return p;
}
inline void chitin(const fs::path& root, const Bytes& key, Providers& out) {
    WorkerSlice slice;
    if (key.substr(0, 8) != "KEY V1  ") throw std::runtime_error("invalid chitin.key");
    U files = number(key, 8), rows = number(key, 12), fo = number(key, 16), ko = number(key, 20);
    if (files > 4096 || rows > 262144 || !fits(key.size(), fo, size_t(files) * 12) ||
        !fits(key.size(), ko, size_t(rows) * 22))
        throw std::runtime_error("invalid KEY directory");
    std::map<U, std::pair<fs::path, Bytes>> tables;
    for (U i = 0; i < rows; ++i) {
        slice.yield_if_due();
        size_t k = ko + size_t(i) * 22;
        auto name = field(key, k, 16);
        U type = number(key, k + 16, 2);
        if (type == 2002) {
            out.put(name, type, {});
            continue;
        }
        if (type != 2025 && (type != 2017 || lower(name) != "baseitems")) continue;
        U id = number(key, k + 18), bif = id >> 20, idx = id & 0xfffff;
        if (bif >= files) throw std::runtime_error("bad BIF ID");
        if (!tables.count(bif)) {
            size_t f = fo + size_t(bif) * 12;
            auto p = root / relative_bif(key, number(key, f + 4), number(key, f + 8, 2));
            auto h = read(p, 0, 20);
            U count = number(h, 8);
            if (h.substr(0, 8) != "BIFFV1  " || count > 262144) throw std::runtime_error("bad BIF directory");
            tables[bif] = {p, read(p, number(h, 16), size_t(count) * 16)};
        }
        auto& b = tables.at(bif);
        size_t r = size_t(idx) * 16;
        if (number(b.second, r + 12) != type) throw std::runtime_error("KEY/BIF type mismatch");
        out.put(name, type, {b.first, number(b.second, r + 4), number(b.second, r + 8)});
    }
}
struct BaseTable {
    std::map<std::string, size_t> columns;
    U rows = 0;
    size_t offsets = 0, pool = 0, length = 0;
    Bytes data;
    explicit BaseTable(Bytes bytes) : data(std::move(bytes)) {
        if (data.substr(0, 9) != "2DA V2.b\n") throw std::runtime_error("baseitems binary 2DA unavailable");
        size_t p = 9, n = 0;
        while (p < data.size() && data[p]) {
            auto e = data.find_first_of(std::string("\t\0", 2), p);
            if (e == data.npos || n > 512) throw std::runtime_error("bad 2DA columns");
            if (e > p) columns[lower(data.substr(p, e - p))] = n++;
            p = e + (data[e] == '\t');
        }
        rows = number(data, ++p);
        p += 4;
        if (rows > 65536 || columns.size() != n || !n) throw std::runtime_error("bad 2DA shape");
        for (U r = 0; r < rows; ++r) {
            p = data.find('\t', p);
            if (p == data.npos) throw std::runtime_error("bad 2DA row labels");
            ++p;
        }
        offsets = p;
        p += size_t(rows) * n * 2;
        length = number(data, p, 2);
        pool = p + 2;
        if (!fits(data.size(), pool, length)) throw std::runtime_error("bad 2DA pool");
    }
    std::string at(U row, const char* col) const {
        auto it = columns.find(col);
        if (row >= rows || it == columns.end()) return {};
        size_t off = number(data, offsets + (row * columns.size() + it->second) * 2, 2);
        if (off >= length) return {};
        auto e = data.find('\0', pool + off);
        if (e >= pool + length) return {};
        auto s = data.substr(pool + off, e - pool - off);
        return s == "****" ? "" : s;
    }
};
struct Talk {
    fs::path path;
    Bytes entries;
    U pool;
    explicit Talk(const fs::path& p) : path(p) {
        auto h = read(path, 0, 20);
        U n = number(h, 12);
        pool = number(h, 16);
        if (h.substr(0, 8) != "TLK V3.0" || n > 1000000) throw std::runtime_error("bad dialog.tlk");
        entries = read(path, 20, size_t(n) * 40);
    }
    std::string name(U id) const {
        if (id >= entries.size() / 40) return {};
        size_t i = size_t(id) * 40;
        U size = number(entries, i + 32);
        return size && size <= 4096 ? read(path, uint64_t(pool) + number(entries, i + 28), size) : "";
    }
};
inline std::map<std::string, std::pair<U, U>> root_fields(const Bytes& bytes) {
    if (bytes.substr(0, 8) != "UTI V3.2") throw std::runtime_error("invalid UTI");
    U st = number(bytes, 8), fo = number(bytes, 16), fields = number(bytes, 20), labels = number(bytes, 24),
      labelcount = number(bytes, 28), dat = number(bytes, 32), indices = number(bytes, 40);
    U first = number(bytes, size_t(st) + 4), count = number(bytes, size_t(st) + 8);
    if (count > 4096) throw std::runtime_error("invalid UTI root");
    std::map<std::string, std::pair<U, U>> g;
    for (U i = 0; i < count; ++i) {
        U id = count == 1 ? first : number(bytes, size_t(indices) + first + i * 4);
        if (id >= fields) throw std::runtime_error("invalid field index");
        size_t f = size_t(fo) + id * 12;
        U li = number(bytes, f + 4);
        if (li >= labelcount) throw std::runtime_error("invalid label");
        g[field(bytes, size_t(labels) + li * 16, 16)] = {number(bytes, f), number(bytes, f + 8)};
    }
    return g;
}
inline Item parse_item(const std::string& ref, const Bytes& bytes, const BaseTable& base, const Talk& talk,
                       const Providers& providers) {
    auto g = root_fields(bytes);
    const U dat = number(bytes, 32);
    auto val = [&](const char* key, int fallback) {
        auto i = g.find(key);
        return i == g.end() ? fallback : int(i->second.second);
    };
    Item r;
    r.bytes = U(bytes.size());
    r.digest = 14695981039346656037ull;
    mix(r.digest, bytes);
    r.ref = ref;
    r.base = val("BaseItem", -1);
    auto label = base.at(r.base, "label");
    if (label.empty()) throw std::runtime_error("missing base item");
    auto loc = g.find("LocalizedName");
    if (loc != g.end() && loc->second.first == 12) {
        size_t p = size_t(dat) + loc->second.second;
        U id = number(bytes, p + 4);
        r.name = talk.name(id);
        if (r.name.empty() && number(bytes, p + 8)) {
            U len = number(bytes, p + 16);
            if (len <= 4096) r.name = field(bytes, p + 20, len);
        }
    }
    if (r.name.empty()) r.name = ref;
    r.plot = val("Plot", 0) != 0;
    r.group = category(label, ref, r.plot);
    r.price = std::max(0, val("Cost", 0));
    r.slots = integer(base.at(r.base, "equipableslots"));
    r.stack = std::clamp(integer(base.at(r.base, "stacking"), 1), 1, 65535);
    int variation = std::clamp(val("ModelVariation", 1), 1, 255);
    char suffix[8];
    snprintf(suffix, sizeof suffix, "_%03d", variation);
    auto cls = lower(base.at(r.base, "itemclass")), fallback = lower(base.at(r.base, "defaultmodel"));
    auto model = cls + suffix;
    if (!fallback.empty() && !providers.models.count(model) && !providers.models.count(fallback))
        throw std::runtime_error("missing model " + model + " / " + fallback);
    r.icon = "i" + cls + suffix;
    r.stat = label + "  |  " + std::to_string(r.price) + " credits";
    for (auto col : {"damageflags", "numdice", "dietoroll", "baseac"}) {
        auto v = base.at(r.base, col);
        if (!v.empty() && v != "0") r.stat += "  " + std::string(col) + " " + v;
    }
    r.key = lower(r.name + " " + ref + " " + r.group);
    return r;
}
struct FileStamp350 {
    uint64_t size, write_time;
};
inline bool file_stamp350(const fs::path& p, FileStamp350& stamp) {
    HANDLE file = CreateFileW(p.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const auto error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) return false;
        throw std::runtime_error("Cannot open catalogue input for verification");
    }
    BY_HANDLE_FILE_INFORMATION info{};
    const bool read = GetFileInformationByHandle(file, &info) != FALSE;
    CloseHandle(file);
    if (!read) throw std::runtime_error("Cannot verify catalogue input");
    if (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return false;
    stamp = {(uint64_t(info.nFileSizeHigh) << 32) | info.nFileSizeLow,
             (uint64_t(info.ftLastWriteTime.dwHighDateTime) << 32) | info.ftLastWriteTime.dwLowDateTime};
    return true;
}
inline uint64_t size350(const fs::path& p) {
    FileStamp350 stamp{};
    if (!file_stamp350(p, stamp)) throw std::runtime_error("Catalogue input is missing");
    return stamp.size;
}
inline bool stamp(uint64_t& hash, const fs::path& p, bool optional = false) {
    FileStamp350 stamp{};
    if (!file_stamp350(p, stamp)) {
        if (optional) return false;
        throw std::runtime_error("Catalogue input is missing");
    }
    mix(hash, p.lexically_normal().string());
    mix(hash, std::to_string(stamp.size));
    mix(hash, std::to_string(stamp.write_time));
    return true;
}
inline std::vector<fs::path> override_files350(const fs::path& directory) {
    std::vector<fs::path> paths;
    WIN32_FIND_DATAW entry{};
    struct Search {
        HANDLE file;
        ~Search() {
            if (file != INVALID_HANDLE_VALUE) FindClose(file);
        }
    } search{FindFirstFileW((directory / L"*").c_str(), &entry)};
    if (search.file == INVALID_HANDLE_VALUE) {
        DWORD error = GetLastError();
        if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND)
            throw std::runtime_error("Cannot open Override");
        return paths;
    }
    do {
        if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        auto p = directory / entry.cFileName;
        auto ext = lower(p.extension().string());
        if (ext == ".uti" || ext == ".mdl" || lower(p.filename().string()) == "baseitems.2da") {
            FileStamp350 stamp{};
            if (file_stamp350(p, stamp)) paths.push_back(p);
        }
    } while (FindNextFileW(search.file, &entry));
    if (GetLastError() != ERROR_NO_MORE_FILES) throw std::runtime_error("Incomplete Override listing");
    return paths;
}
inline void serialize(std::ostream& os, const Item& r) {
    os << std::quoted(r.ref) << ' ' << std::quoted(r.name) << ' ' << std::quoted(r.group) << ' ' << std::quoted(r.icon)
       << ' ' << std::quoted(r.stat) << ' ' << r.base << ' ' << r.stack << ' ' << r.price << ' ' << r.slots << ' '
       << r.bytes << ' ' << r.digest << ' ' << r.plot << '\n';
}
inline std::shared_ptr<Index> build(const fs::path& root, const fs::path& data, std::string module,
                                    bool refresh = false) {
    auto result = std::make_shared<Index>();
    result->module = module;
    try {
        if (!resref(module)) throw std::runtime_error("load a playable area");
        Providers providers;
        auto key = root / "chitin.key", tlk = root / "dialog.tlk";
        auto& fp = result->fingerprint;
        stamp(fp, key);
        stamp(fp, tlk);
        mix(fp, "CONSOLE363 items 1");
        mix(fp, module);
        auto keybytes = read(key, 0, size_t(size350(key)));
        U count = number(keybytes, 8), at = number(keybytes, 16);
        if (count > 4096 || !fits(keybytes.size(), at, size_t(count) * 12))
            throw std::runtime_error("invalid KEY file list");
        for (U i = 0; i < count; ++i) {
            size_t k = size_t(at) + 12 * i;
            auto p = root / relative_bif(keybytes, number(keybytes, k + 4), number(keybytes, k + 8, 2));
            stamp(fp, p, true);
        }
        std::vector<fs::path> modules, overrides;
        for (auto ext : {".rim", "_s.rim", "_dlg.erf", ".mod"}) {
            auto p = root / "Modules" / (module + ext);
            if (stamp(fp, p, true)) modules.push_back(p);
        }
        overrides = override_files350(root / "Override");
        std::sort(overrides.begin(), overrides.end());
        for (auto& p : overrides) stamp(fp, p);
        auto cache = data / ("console363_" + module + ".idx");
        std::ifstream in(cache, std::ios::binary);
        std::string magic;
        uint64_t fingerprint = 0;
        size_t n = 0, bad = 0;
        if (!refresh && in >> magic >> fingerprint >> n >> bad && magic == "C363v2" && fingerprint == fp &&
            n <= 65536 && bad <= 65536) {
            Item r;
            while (result->rows.size() < n && in >> std::quoted(r.ref) >> std::quoted(r.name) >> std::quoted(r.group) >>
                                                  std::quoted(r.icon) >> std::quoted(r.stat) >> r.base >> r.stack >>
                                                  r.price >> r.slots >> r.bytes >> r.digest >> r.plot) {
                if (!resref(r.ref) || r.stack < 1 || r.stack > 65535) break;
                r.key = lower(r.name + " " + r.ref + " " + r.group);
                result->rows.push_back(r);
            }
            std::string reason;
            while (result->hidden.size() < bad && in >> std::quoted(reason)) result->hidden.push_back(reason);
            if (result->rows.size() == n && result->hidden.size() == bad) {
                result->cached = true;
                return result;
            }
            result->rows.clear();
            result->hidden.clear();
        }
        in.close();
        chitin(root, keybytes, providers);
        for (auto& p : modules) archive(p, providers);
        for (auto& p : overrides) {
            auto ext = lower(p.extension().string());
            providers.put(lower(p.stem().string()),
                          ext == ".mdl"   ? 2002
                          : ext == ".uti" ? 2025
                                          : 2017,
                          {p, 0, U(std::min<uintmax_t>(size350(p), UINT32_MAX))});
        }
        BaseTable table(read(providers.base.path, providers.base.offset, providers.base.size));
        Talk talk(tlk);
        WorkerSlice slice;
        for (auto& pair : providers.items) {
            slice.yield_if_due();
            try {
                auto& r = pair.second;
                auto item = parse_item(pair.first, read(r.path, r.offset, r.size), table, talk, providers);
                // One wrist launcher in the console list (the all-in-one kja_bhrocket); the other wrist devices stay in
                // the game.
                const bool retired = item.base == 114 || item.base == 115 || item.base == 116 ||
                                     (item.base == 117 && lower(item.ref) != "kja_bhrocket");
                if (retired)
                    result->hidden.push_back(pair.first + " - merged into the all-in-one wrist launcher");
                else
                    result->rows.push_back(item);
            } catch (const std::exception& e) {
                result->hidden.push_back(pair.first + " - " + e.what());
            }
        }
        std::sort(result->rows.begin(), result->rows.end(), [](const auto& a, const auto& b) { return a.key < b.key; });
        auto temp = cache;
        temp += "." + std::to_string(GetCurrentProcessId()) + ".tmp";
        std::ofstream os(temp, std::ios::binary | std::ios::trunc);
        if (os) {
            os << "C363v2 " << fp << ' ' << result->rows.size() << ' ' << result->hidden.size() << '\n';
            for (auto& r : result->rows) serialize(os, r);
            for (auto& reason : result->hidden) os << std::quoted(reason) << '\n';
            os.close();
            if (os) MoveFileExW(temp.c_str(), cache.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
        }
    } catch (const std::exception& e) {
        result->rows.clear();
        result->error = e.what();
    }
    return result;
}
}

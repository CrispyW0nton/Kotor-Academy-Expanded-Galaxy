#pragma once
// Read only archive directories. Never opens/decompresses BIF payloads.
#include "devcon_core_DEVCON01_v001.h"
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
namespace kja_devcon_v2 {
constexpr size_t name_cap = 65536, entry_cap = 262144, cache_cap = 8;
using ReadAt = std::function<bool(uint64_t, void*, size_t)>;
inline uint32_t u32(const unsigned char* p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
inline bool range(uint64_t size, uint64_t off, uint64_t count, uint64_t stride) {
    return off <= size && count <= (size - off) / stride;
}
inline bool completion_type(unsigned t) {
    return t == 2025 || t == 2027 || t == 2010 || t == 2058;
}
inline std::string name16(const unsigned char* p) {
    size_t n = 0;
    while (n < 16 && p[n]) ++n;
    std::string s(reinterpret_cast<const char*>(p), n);
    return kja_devcon::resref(s) ? kja_devcon::lower(s) : "";
}
struct Names {
    bool ok = false, truncated = false;
    std::string reason;
    std::vector<std::string> values;
};
inline void clean(std::vector<std::string>& v) {
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end()), v.end());
    if (v.size() > name_cap) v.resize(name_cap);
}
inline Names archive_names(uint64_t size, const ReadAt& read) {
    Names out;
    unsigned char h[64]{};
    if (size < 64 || !read(0, h, sizeof(h))) {
        out.reason = "short/unreadable header";
        return out;
    }
    uint64_t off = 0, count = 0, stride = 0;
    unsigned typeoff = 0;
    if (!memcmp(h, "KEY V1  ", 8)) {
        count = u32(h + 12);
        off = u32(h + 20);
        stride = 22;
        typeoff = 16;
    } else if (!memcmp(h, "RIM V1.0", 8)) {
        count = u32(h + 12);
        off = u32(h + 16);
        stride = 32;
        typeoff = 16;
    } else if ((!memcmp(h, "MOD ", 4) || !memcmp(h, "ERF ", 4) || !memcmp(h, "SAV ", 4)) && !memcmp(h + 4, "V1.0", 4)) {
        if (size < 160) {
            out.reason = "short ERF header";
            return out;
        }
        count = u32(h + 16);
        off = u32(h + 24);
        stride = 24;
        typeoff = 20;
    } else {
        out.reason = "unsupported archive signature";
        return out;
    }
    if (off < 64 || count > entry_cap || !range(size, off, count, stride)) {
        out.reason = "directory bounds/count cap";
        return out;
    }
    // One bounded directory read (at most 8 MiB); transactionally reject short reads.
    std::vector<unsigned char> bytes(size_t(count * stride));
    if (!bytes.empty() && !read(off, bytes.data(), bytes.size())) {
        out.reason = "short directory";
        return out;
    }
    for (size_t i = 0; i < count; ++i) {
        const auto* p = bytes.data() + i * size_t(stride);
        const unsigned type = stride == 32 ? u32(p + typeoff) : unsigned(p[typeoff]) | (unsigned(p[typeoff + 1]) << 8);
        if (!completion_type(type)) continue;
        auto s = name16(p);
        if (!s.empty()) out.values.push_back(std::move(s));
        if (out.values.size() >= name_cap) {
            out.truncated = i + 1 < count;
            break;
        }
    }
    clean(out.values);
    out.ok = true;
    out.reason = out.truncated ? "name cap=65536" : "ok";
    return out;
}
struct FileStamp {
    bool exists = false;
    uint64_t size = 0, time = 0;
    bool operator==(const FileStamp& b) const { return exists == b.exists && size == b.size && time == b.time; }
};
// Includes negative results. Current-module changes clear the cache; stamp changes reload.
class ArchiveCache {
    struct Entry {
        FileStamp stamp;
        Names names;
        uint64_t used = 0;
    };
    std::map<std::wstring, Entry> entries;
    uint64_t clock = 0;

public:
    void clear() {
        entries.clear();
        clock = 0;
    }
    template <class Loader> const Names& get(const std::wstring& path, const FileStamp& stamp, Loader load) {
        auto i = entries.find(path);
        if (i != entries.end() && i->second.stamp == stamp) {
            i->second.used = ++clock;
            return i->second.names;
        }
        if (i == entries.end() && entries.size() >= cache_cap) {
            auto oldest = entries.begin();
            for (auto j = entries.begin(); j != entries.end(); ++j)
                if (j->second.used < oldest->second.used) oldest = j;
            entries.erase(oldest);
        }
        auto& e = entries[path];
        e.stamp = stamp;
        e.used = ++clock;
        e.names = stamp.exists ? load() : Names{false, false, "archive absent", {}};
        return e.names;
    }
    size_t size() const { return entries.size(); }
};
struct CreatureRecord {
    uint32_t id = 0x7f000000u;
    char resref[17]{};
};
struct TemplateResult {
    std::string resref = "<unknown>", reason;
};
inline TemplateResult creature_template(uint32_t id, const CreatureRecord* records, size_t count, bool records_ok,
                                        const std::string& failure) {
    TemplateResult out;
    if (!records_ok) {
        out.reason = failure;
        return out;
    }
    const CreatureRecord* match = nullptr;
    for (size_t i = 0; i < count; ++i)
        if (id != 0x7f000000u && records[i].id == id) {
            if (match) {
                out.reason = "duplicate ObjectId in area's Creature List";
                return out;
            }
            match = records + i;
        }
    if (!match) {
        out.reason =
            "no ObjectId match in area's GIT Creature List; original placements/dynamic or party creatures may have no retained template link";
        return out;
    }
    const size_t len = strnlen(match->resref, 17);
    if (len > 16 || !kja_devcon::resref(std::string(match->resref, len))) {
        out.reason = "matching area record has no valid TemplateResRef (full saved creatures need not retain it)";
        return out;
    }
    out.resref = kja_devcon::lower(match->resref);
    out.reason = "area GIT Creature List: exact ObjectId + TemplateResRef";
    return out;
}
} // namespace kja_devcon_v2

#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace kja_fpsuper {
struct TraceGate {
    char last[96]{};
    uint64_t at = 0;
    bool seen = false;
    bool due(const char* reason, uint64_t ms) {
        if (!reason) return false;
        if (seen && !std::strcmp(last, reason) && ms >= at && ms - at < 2000) return false;
        size_t k = 0;
        for (; k < sizeof(last) - 1 && reason[k]; ++k) last[k] = reason[k];
        last[k] = 0;
        at = ms;
        seen = true;
        return true;
    }
};
enum class Probe { started, missing, refused };
struct Choice {
    char name[33]{};
    bool variant_w = false;
    Probe result = Probe::refused;
};
inline Choice choose_variant(const char* base, bool w, Probe (*submit)(void*, const char*), void* context) {
    Choice c{};
    if (!base || !submit) return c;
    const size_t n = std::strlen(base);
    if (n == 0 || n >= 32 || (w && n + 2 >= 32)) return c;
    std::memcpy(c.name, base, n + 1);
    if (w) {
        c.name[n] = '_';
        c.name[n + 1] = 'w';
        c.name[n + 2] = 0;
        c.variant_w = true;
        c.result = submit(context, c.name);
        if (c.result != Probe::missing) return c;
        c.name[n] = 0;
        c.variant_w = false;
    }
    c.result = submit(context, c.name);
    return c;
}
// Native length must still match trusted resource data within the original 2 ms tolerance. Read ONLY the active MDL
// animation index after SHA admission; this lets add-only replacement clips have their own authored durations.
struct PinnedClips {
    struct Entry {
        char name[33]{};
        float seconds = 0;
    };
    Entry entries[512]{};
    unsigned count = 0;
    static uint32_t u32(const uint8_t* p) {
        uint32_t v = 0;
        std::memcpy(&v, p, 4);
        return v;
    }
    bool add_mdl(const uint8_t* p, size_t size) {
        if (!p || size < 208 || u32(p) != 0 || u32(p + 4) != size - 12) return false;
        const uint32_t index = u32(p + 100), n = u32(p + 104);
        if (n > 4096 || uint64_t(index) + 12 + uint64_t(n) * 4 > size) return false;
        const unsigned first = count;
        for (uint32_t k = 0; k < n; ++k) {
            const uint64_t off = uint64_t(u32(p + 12 + index + 4 * k)) + 12;
            if (off + 136 > size) return false;
            if (std::memcmp(p + off + 8, "kfp_", 4) &&
                std::strncmp(reinterpret_cast<const char*>(p + off + 8), "fp_hvy_flr", 32) &&
                std::strncmp(reinterpret_cast<const char*>(p + off + 8), "fp_hvy_flr_w", 32) &&
                std::strncmp(reinterpret_cast<const char*>(p + off + 8), "fp_hvy13l", 32) &&
                std::strncmp(reinterpret_cast<const char*>(p + off + 8), "fp_hvy13l_w", 32))
                continue; // One exact add-only FP name after SHA admission
            const char* name = reinterpret_cast<const char*>(p + off + 8);
            if (!std::memchr(name, 0, 32) || count >= 512) return false;
            for (unsigned j = first; j < count; ++j)
                if (!std::strncmp(entries[j].name, name, 32)) return false;
            float length = 0;
            std::memcpy(&length, p + off + 80, 4);
            if (!std::isfinite(length) || length <= 0) return false;
            std::memcpy(entries[count].name, name, 32);
            entries[count++].seconds = length;
        }
        return count > first;
    }
    float expected(const char* name, float actual, float fallback) const {
        float first = fallback;
        bool found = false;
        for (unsigned k = 0; k < count; ++k)
            if (!std::strncmp(entries[k].name, name, 32)) {
                if (!found) {
                    first = entries[k].seconds;
                    found = true;
                }
                if (std::fabs(entries[k].seconds - actual) <= .002f) return entries[k].seconds;
            }
        return first;
    }
    bool matches(const char* name, float seconds) const {
        if (!std::isfinite(seconds) || seconds <= 0) return false;
        for (unsigned k = 0; k < count; ++k)
            if (!std::strncmp(entries[k].name, name, 32) && std::fabs(entries[k].seconds - seconds) <= .002f)
                return true;
        return false;
    }
};
}

namespace kja_fpsuper {
inline bool body_class_w(const char* name) {
    if (!name) return false;
    char lower[33]{};
    for (unsigned k = 0; k < 32 && name[k]; ++k) {
        const char c = name[k];
        lower[k] = c >= 'A' && c <= 'Z' ? char(c + 32) : c;
    }
    if (!std::strncmp(lower, "kja_w", 5)) return true;
    static const char* const names[] = {
        "kja_w2f_black", "kja_w2f_brown", "kja_w2f_gingr", "kja_w2f_gold", "kja_w2f_grey",  "kja_w2f_umber",
        "kja_w2m_black", "kja_w2m_brown", "kja_w2m_gingr", "kja_w2m_gold", "kja_w2m_grey",  "kja_w2m_umber",
        "ktrfh_bhn",     "ktrfh_bhn_c02", "ktrfh_ech",     "ktrfh_jrb",    "ktrfh_jrb_c02", "ktrfh_jrb_c03",
        "ktrfh_jrb_c04", "ktrfh_ncommf",  "ktrfh_pfbam",   "ktrfh_pfbcm",  "ktrfh_pfbdm",   "ktrfh_pfbem",
        "ktrfh_pfbfm",   "ktrfh_pfbgm",   "ktrfh_pfbhm",   "ktrfh_pfbim",  "ktrfh_pfbjm",   "ktrfh_pfbkm",
        "ktrfh_pfbl",    "ktrfh_pfbmm",   "ktrfh_pfbnm",   "ktrfh_pfbom",  "ktrfh_plt",     "ktrfh_plt2",
        "ktrfh_sac",     "ktrfh_sac_c02", "ktrfh_sch",     "ktrfh_smg",    "ktrfh_smg_c02", "ktrfh_tec",
        "ktrmh_bhn",     "ktrmh_bhn_c02", "ktrmh_ech",     "ktrmh_hma",    "ktrmh_hma_c02", "ktrmh_hma_c03",
        "ktrmh_hma_c04", "ktrmh_ncommm",  "ktrmh_plt",     "ktrmh_plt2",   "ktrmh_pmbam",   "ktrmh_pmbcm",
        "ktrmh_pmbdm",   "ktrmh_pmbem",   "ktrmh_pmbfm",   "ktrmh_pmbgm",  "ktrmh_pmbhm",   "ktrmh_pmbim",
        "ktrmh_pmbkm",   "ktrmh_pmbmm",   "ktrmh_pmbnm",   "ktrmh_pmbom",  "ktrmh_sac",     "ktrmh_sac2",
        "ktrmh_sch",     "ktrmh_smg",     "ktrmh_smg_c02", "ktrmh_tec",    "n_wookief",     "n_wookiem",
    };
    for (const char* n : names)
        if (!std::strcmp(lower, n)) return true;
    return false;
}
}

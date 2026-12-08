#include "c6_armset_cells_fp6b.h"
// J-R01 isolated pure-core candidate. Existing O route port only; max_head_row=254 unchanged.
#pragma once
#include "ccui02_policy_v001.h"
#include "headrow01_policy_v001.h"
#include "c4_bindings_generated_v001.h"
#include "chargen_retired_rows_SPECIES_REMOVE01_v001.h"
#include "c4_trandoshan_models_v021.h"
#include "c4_wookiee_rules_v020.h"
#include "chargen_wholebody_CHARGEN08_v001.h"
#include "chargen_preview_refusal_WHOLEBODY_REACH01_v001.h"
#include "chargen_wookiee_split_CHARGEN06_v001.h"
// Versioned successor of chargen_core_CHARGEN05_v001.h (unchanged). Pure and portable: no <windows.h>, no native calls;
// every rule here is exercised offline by tests_CHARGEN05_v002.cpp. Native glue: chargen_native_CHARGEN05_v002.h.
// Catalog writer: tools/chargen_merge_2da_CHG05_v001.py.
//
// A. Camera: the session asks for BODY framing only after a Skin or Outfit change (or while the Skin/Outfit row has
// focus); on open and after Species/Head set/Head/Hair/Eyes/Marks changes the vanilla PORTCUST_p head camera is kept
// (the native glue restores it). The preview descriptor forces the clothed body letter only in body framing; in head
// framing it is the original descriptor with the recipe row (exactly what RefreshPortraitPreview 0x00918420 does). B.
// Stepping is hierarchical: stepping axis k never changes an axis of higher priority (axis_weight); lower axes may snap
// to land on an offered combination. An axis whose context offers a single value is not live (its arrows are disabled).
// Outfit now outranks Skin, so a human outfit carries its palette-matched skin and the Skin row is not live there. C.
// Layout: the vanilla head close-up fills the right-hand window of LBL_HEAD (between LBL_BEVEL_T/B; RE: cghead_light
// camerahookm/f look ~10 degrees right of the head, so the head projects right of the view centre), so no row may stand
// there. Two native-styled rows sit in the free strips of the portrait box instead (under LBL_BAR7 and over LBL_BAR8,
// around LBL_PORTRAIT): an option row "[<] Hair [>]" picks the axis, a value row "[<] Hair: Long bob [>]" steps it.
//
// Schema KJA_CHARGEN05_V001, what is new against CHARGEN02.
//  1. Generic AXES read from the catalog (A/V lines): Species, Head source (KOTOR/JKA), Head, Hair, Eyes, Markings,
//     Skin, Outfit. The appearance.2da row (Appearance_Type, the save identity) encodes the whole combination. The UI
//     only lands on available combinations (step); a recipe the loaded tables refuse is remembered and skipped.
//  2. Recipe domains (G lines): a recipe is offered for one native portrait (portrait-bound: the KOTOR head is the
//     portrait's own base head) or for every native PC base row of its sex (portrait-free: species, JKA and variant
//     heads). Domains of equal choices never overlap.
//  3. Palette binding (B lines): any TEX<letter>/TEX<letter>EVIL cell may name a catalog-hashed kj* texture PREFIX (<=
//     14 chars; GetBTypeModelAndTextureResRef 0x0085E320 appends "%02d", TEX?EVIL uses "01" via SetAppearanceAlignment
//     0x0085D430). Every Model<letter> cell stays native. validate is relaxed ONLY for a cell that is exactly a bound
//     prefix whose (model, native source cell, palette) equals the row's own native model/source cell and the recipe
//     palette; every bound variation must exist in the loaded resource index (CExoResMan::Exists 0x00711ED0, TGA or TPC).
//  4. Head variants (hair/eyes/markings/skin) are APPENDED heads.2da rows (D lines) or native rows (the Twi'lek colour
//     rows). RE: UpdateHeadModel 0x0085A9E0 takes descriptor byte [0x34] when != 0xFF, else NORMALHEAD/BACKUPHEAD of
//     the appearance row; heads.HEAD is the model; a non-empty existing ALTTEXTURE (TPC/TGA) is a SetTextureOverride on
//     part 0xFE. SetAppearanceAlignment swaps HEADTEXVVVE/VVE/VE/E below alignment 11/21/31/41 when the cell names an
//     existing texture, else ALTTEXTURE, else the model texture: a recoloured head row must carry recoloured dark cells
//     or EMPTY ones, never the native human dark textures. Head ids stay byte-sized (<= 254): the server head byte
//     (ExecuteCommandDuplicateHeadAppearance 0x00697EE0 stores NORMALHEAD into creature+0x1194 as a byte) and the 0xFF
//     descriptor sentinel. Heads C2DA = [rules+0x130]+0x114.
//  5. Per-recipe portrait (Q lines = appended portraits.2da rows, ForPC=0 so LoadPortraitChoices 0x00918030, which
//     reads PORTRAITS fresh and lists ForPC=1 rows of the sex, never shows them), applied through the native
//     SetPortraitId (creature vt+0xF4 0x00771050) at preview, at accept (AcceptPortraitSelection 0x00917F10 transient
//     list entry) and re-asserted at finish. Portraits C2DA = [rules+0x130]+0x40.
//  6. Cancel runs the native cancel FIRST (CancelPortraitSelection 0x00917D60 = FindIndex(original) + head-only
//     RefreshPortraitPreview), then restores the full tuple (descriptor, Appearance_Type, portrait id).
//  7. K2-styled rows built from clones of BTN_ARRL, SUB_TITLE_LBL and BTN_ARRR, placed by mirroring the vanilla
//     portrait column across the 3D preview (PORTCUST_p).
#include "chargen_choices_RACE01UI_v001.h"
#include "chargen_clothing_M17_v001.h"
#include "chargen_hair_controls_M17_v001.h"
#include "chargen_lifecycle_RACE01UI_v001.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace kja_chargen5 {

// SHA-256 (FIPS 180-4)
struct Sha256 {
    uint32_t h[8]{};
    uint64_t total = 0;
    uint8_t buffer[64]{};
    size_t used = 0;
    Sha256() {
        static const uint32_t init[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                         0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
        memcpy(h, init, sizeof(h));
    }
    static uint32_t rotr(uint32_t x, int r) { return (x >> r) | (x << (32 - r)); }
    void block(const uint8_t* p) {
        static const uint32_t k[64] = {
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
            0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
            0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
            0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
            0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
            0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
            0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
            0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
        uint32_t w[64];
        for (int t = 0; t < 16; ++t)
            w[t] = uint32_t(p[4 * t]) << 24 | uint32_t(p[4 * t + 1]) << 16 | uint32_t(p[4 * t + 2]) << 8 |
                   uint32_t(p[4 * t + 3]);
        for (int t = 16; t < 64; ++t) {
            const uint32_t s0 = rotr(w[t - 15], 7) ^ rotr(w[t - 15], 18) ^ (w[t - 15] >> 3);
            const uint32_t s1 = rotr(w[t - 2], 17) ^ rotr(w[t - 2], 19) ^ (w[t - 2] >> 10);
            w[t] = w[t - 16] + s0 + w[t - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int t = 0; t < 64; ++t) {
            const uint32_t t1 = hh + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + k[t] + w[t];
            const uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            hh = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        h[0] += a;
        h[1] += b;
        h[2] += c;
        h[3] += d;
        h[4] += e;
        h[5] += f;
        h[6] += g;
        h[7] += hh;
    }
    void update(const void* data, size_t n) {
        const uint8_t* p = static_cast<const uint8_t*>(data);
        total += n;
        while (n) {
            const size_t take = std::min(n, size_t(64) - used);
            memcpy(buffer + used, p, take);
            used += take;
            p += take;
            n -= take;
            if (used == 64) {
                block(buffer);
                used = 0;
            }
        }
    }
    std::string hex() {
        const uint64_t bits = total * 8;
        const uint8_t one = 0x80, zero = 0;
        update(&one, 1);
        while (used != 56) update(&zero, 1);
        uint8_t length[8];
        for (int i = 0; i < 8; ++i) length[i] = uint8_t(bits >> (56 - 8 * i));
        update(length, 8);
        static const char digits[] = "0123456789abcdef";
        std::string out;
        out.reserve(64);
        for (uint32_t v : h)
            for (int s = 28; s >= 0; s -= 4) out.push_back(digits[(v >> s) & 15]);
        return out;
    }
};
inline std::string sha256_hex(const void* p, size_t n) {
    Sha256 s;
    s.update(p, n);
    return s.hex();
}

// stable profile ID
// Unchanged from CHARGEN02 so saved identities stay comparable: FNV-1a 32 over "kja.chargen.profile/v1\x1f" + palette +
// "\x1f" + hand_profile; 0 is reserved for "native". Tools/chargen_merge_2da_CHG05_v001.py computes the identical
// value.
inline uint32_t fnv1a32(const std::string& s) {
    uint32_t h = 2166136261u;
    for (unsigned char c : s) {
        h ^= c;
        h *= 16777619u;
    }
    return h;
}
inline uint32_t profile_id(const std::string& palette, const std::string& hand_profile) {
    uint32_t v = fnv1a32(std::string("kja.chargen.profile/v1\x1f") + palette + "\x1f" + hand_profile);
    return v ? v : 1u;
}

// text helpers
inline std::string lower(std::string s) {
    for (auto& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return s;
}
inline bool same_ci(const std::string& a, const std::string& b) {
    return lower(a) == lower(b);
}
inline bool starts_ci(const std::string& s, const char* p) {
    const size_t n = strlen(p);
    return s.size() >= n && lower(s.substr(0, n)) == lower(std::string(p));
}
// Canonical kja resrefs are lowercase [a-z0-9_], 1..16 bytes (CResRef is 16 bytes, not necessarily NUL-terminated).
inline bool canonical_resref(const std::string& s, size_t limit = 16) {
    if (s.empty() || s.size() > limit) return false;
    for (char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}
inline bool key_text(const std::string& s, size_t limit) {
    return canonical_resref(s, limit);
}
enum : uint16_t { restype_tga = 3, restype_wav = 4, restype_mdl = 2002, restype_tpc = 3007, restype_mdx = 3008 };
inline int restype_of(const std::string& t) {
    if (t == "wav") return restype_wav;
    if (t == "tga") return restype_tga;
    if (t == "tpc") return restype_tpc;
    if (t == "mdl") return restype_mdl;
    if (t == "mdx") return restype_mdx;
    return -1;
}

// Column classes (appearance.2da). "modeltype" is NOT a model column.
inline bool letter_ok(char c) {
    return c >= 'a' && c <= 'o';
}
inline bool model_column(const std::string& c) {
    return c.size() == 6 && !c.compare(0, 5, "model") && letter_ok(c[5]);
}
inline bool texture_column(const std::string& c) {
    return (c.size() == 4 && !c.compare(0, 3, "tex") && letter_ok(c[3])) ||
           (c.size() == 8 && !c.compare(0, 3, "tex") && letter_ok(c[3]) && !c.compare(4, 4, "evil"));
}
inline std::string model_for(const std::string& texture_col) {
    return std::string("model") + texture_col[3];
}
inline bool clothing_column(const std::string& c) {
    return c == "modelb" || c == "texb" || c == "texbevil";
}
inline bool head_column(const std::string& c) {
    return c == "normalhead" || c == "backuphead";
}
inline bool underwear_column(const std::string& c) {
    return c == "modela" || c == "texa" || c == "texaevil";
}
inline bool head_texture_column(const std::string& c) {
    return c == "alttexture" || !c.compare(0, 7, "headtex");
}
inline bool portrait_texture_column(const std::string& c) {
    return !c.compare(0, 10, "baseresref");
}

// axes
constexpr int axis_count = 8, max_values = 64;
enum Axis : int { species = 0, headsrc = 1, head = 2, hair = 3, eyes = 4, markings = 5, skin = 6, outfit = 7 };
constexpr int value_limit(int axis) {
    return axis == head ? 256 : max_values;
}
inline const char* axis_key(int a) {
    static const char* k[] = {"species", "headsrc", "head", "hair", "eyes", "markings", "skin", "outfit"};
    return a >= 0 && a < axis_count ? k[a] : "?";
}
// When a change on one axis forces others to move, identity axes are kept first and cosmetics last. Outfit (1<<4)
// outranks Skin (1<<3) - the human palette rows tie the skin to the outfit's exposed hands, not the other way round.
inline int axis_weight(int a) {
    static const int w[] = {1 << 7, 1 << 6, 1 << 5, 1 << 2, 1 << 1, 1 << 0, 1 << 3, 1 << 4};
    return a >= 0 && a < axis_count ? w[a] : 0;
}
using Choice = std::array<uint8_t, axis_count>; // value ids, 0 = the native value of the axis
inline bool native_choice(const Choice& c) {
    for (auto v : c)
        if (v) return false;
    return true;
}
// Creator visibility is separate from saved identity and commit permission.
struct AxisDef {
    std::string key, label;
    bool row = true;
    std::vector<std::string> keys, names;
    std::vector<int> commit, creator_visible;
};

// catalog
constexpr const char* catalog_magic = "KJA_CHARGEN05_V001";
constexpr const char* label_prefix = "KJA_CG5_";
constexpr int max_columns = 256, max_rows = 32768, max_head_row = 254, max_group = 2048;
enum class CatalogError : int {
    none,
    size,
    magic,
    table_line,
    columns,
    required_column,
    column_name,
    order,
    row_kind,
    row_fields,
    number,
    range,
    text,
    profile,
    label_namespace,
    native_tuple,
    duplicate_row,
    duplicate_tuple,
    digest_missing,
    digest_bad,
    trailing,
    empty,
    newline,
    axis,
    value,
    group,
    asset,
    binding,
    head_def,
    portrait_def,
    coverage,
    commit,
    domain
};
inline const char* name(CatalogError e) {
    static const char* n[] = {
        "none",           "size",       "magic",           "table_line",   "columns",       "required_column",
        "column_name",    "order",      "row_kind",        "row_fields",   "number",        "range",
        "text",           "profile",    "label_namespace", "native_tuple", "duplicate_row", "duplicate_tuple",
        "digest_missing", "digest_bad", "trailing",        "empty",        "newline",       "axis",
        "value",          "group",      "asset",           "binding",      "head_def",      "portrait_def",
        "coverage",       "commit",     "domain"};
    const int i = int(e);
    return i >= 0 && i < int(sizeof(n) / sizeof(*n)) ? n[i] : "?";
}

enum Table : int { appearance = 0, heads = 1, portraits = 2 };
constexpr const char* table_names[3] = {"appearance", "heads", "portraits"};
struct TableBinding {
    int existing = 0, merged = 0;
    std::string sha256;
    std::vector<std::string> columns;
    int column(const std::string& n) const {
        for (size_t i = 0; i < columns.size(); ++i)
            if (columns[i] == n) return int(i);
        return -1;
    }
};
struct Group {
    int id = -1, sex = -1;
    std::vector<int> bases;
    bool has(int b) const { return std::binary_search(bases.begin(), bases.end(), b); }
};
struct Asset {
    std::string resref, type;
    uint64_t size = 0;
    std::string sha256;
};
struct Binding {
    std::string prefix, model, source, palette;
    std::vector<std::string> variations;
};
struct HeadDef {
    int row = -1, source = -1;
    std::string origin, palette;
    std::vector<std::string> cells;
};
struct PortraitDef {
    int row = -1, source = -1, species = 0;
    std::string palette;
    std::vector<std::string> cells;
};
struct Recipe {
    int row = -1, base = -1, group = -1, portrait = -1, sex = -1, donor = -1, commit = 0, headmode = 0, head = -1,
        portrait_id = -1, native_portrait = -1;
    Choice choice{};
    uint32_t profile = 0;
    std::string palette, hand_profile, origin;
    std::vector<std::string> cells;
    bool combined_body() const { return headmode == 2; }
    bool own_head() const { return headmode != 0; } // the descriptor head byte is forced to 0xFF (row NORMALHEAD)
    bool own_portrait() const { return portrait_id >= 0; }
};

struct Catalog {
    TableBinding tables[3];
    AxisDef axes[axis_count];
    std::vector<Group> groups;
    std::vector<Asset> assets;
    std::vector<Binding> bindings;
    std::vector<HeadDef> heads;
    std::vector<PortraitDef> portraits;
    std::vector<Recipe> rows;
    std::map<int, size_t> by_row_index;
    std::vector<kja_m17_clothing::Binding> clothing;
    std::string digest;
    CatalogError error = CatalogError::none;
    int error_line = 0;
    bool extended_heads = false;
    bool retired_tables = false;
    bool supplement_tables = false;
    bool k1_heads_ready = false;
    int head_row_limit() const { return extended_heads ? kja_headrow01::target_max_row : max_head_row; }
    const TableBinding& app() const { return tables[appearance]; }

    static std::vector<std::string> split(const std::string& s) {
        std::vector<std::string> v;
        size_t at = 0;
        for (;;) {
            const size_t end = s.find('\t', at);
            v.push_back(s.substr(at, end == std::string::npos ? std::string::npos : end - at));
            if (end == std::string::npos) break;
            at = end + 1;
        }
        return v;
    }
    static bool integer(const std::string& s, long low, long high, int& n) {
        if (s == "-1" && low <= -1) {
            n = -1;
            return true;
        }
        if (s.empty() || s.size() > 6 || (s.size() > 1 && s[0] == '0')) return false;
        for (char c : s)
            if (c < '0' || c > '9') return false;
        const long a = strtol(s.c_str(), nullptr, 10);
        if (a < low || a > high) return false;
        n = int(a);
        return true;
    }
    static bool hex64(const std::string& s) {
        if (s.size() != 64) return false;
        for (char c : s)
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
        return true;
    }
    static bool clean(const std::string& s, size_t limit, bool allow_empty) {
        if ((!allow_empty && s.empty()) || s.size() > limit) return false;
        for (unsigned char c : s)
            if (c < 0x20 || c == 0x7f) return false;
        return true;
    }
    bool fail(CatalogError e, int line) {
        const Catalog empty;
        *this = empty;
        error = e;
        error_line = line;
        return false;
    }

    const Group* group(int id) const { return id >= 0 && id < int(groups.size()) ? &groups[size_t(id)] : nullptr; }
    const Asset* asset(const std::string& resref, const std::string& type) const {
        for (const auto& a : assets)
            if (a.resref == resref && a.type == type) return &a;
        return nullptr;
    }
    bool texture_asset(const std::string& resref) const {
        const std::string r = lower(resref);
        return asset(r, "tga") || asset(r, "tpc");
    }
    bool model_asset(const std::string& resref) const {
        const std::string r = lower(resref);
        return asset(r, "mdl") && asset(r, "mdx");
    }
    const Binding* binding_by_prefix(const std::string& prefix) const {
        const std::string p = lower(prefix);
        for (const auto& b : bindings)
            if (b.prefix == p) return &b;
        return nullptr;
    }
    const HeadDef* head_def(int row) const {
        for (const auto& d : heads)
            if (d.row == row) return &d;
        return nullptr;
    }
    const PortraitDef* portrait_def(int row) const {
        for (const auto& q : portraits)
            if (q.row == row) return &q;
        return nullptr;
    }
    const Recipe* by_row(int row) const {
        auto it = by_row_index.find(row);
        return it == by_row_index.end() ? nullptr : &rows[it->second];
    }
    const kja_m17_clothing::Binding* clothing_for(int row) const {
        for (const auto& b : clothing)
            if (b.row == row) return &b;
        return nullptr;
    }
    int value_of(int axis, const std::string& key) const {
        const auto& k = axes[axis].keys;
        for (size_t i = 0; i < k.size(); ++i)
            if (k[i] == key) return int(i);
        return -1;
    }
    std::string palette_of(const Choice& c) const { return c[skin] ? axes[skin].keys[c[skin]] : std::string("native"); }
    std::string value_name(int axis, int id) const {
        return id >= 0 && id < int(axes[axis].names.size()) ? axes[axis].names[size_t(id)] : std::string("?");
    }
    // Retain all recipes for save/load and runtime lookups; only the creator calls this gate.
    bool creator_offered(const Choice& choice) const {
        if (choice[headsrc] < axes[headsrc].keys.size() && axes[headsrc].keys[choice[headsrc]] == "k1retail" &&
            !k1_heads_ready)
            return false;
        for (int a = 0; a < axis_count; ++a) {
            const auto& axis = axes[a];
            const size_t id = choice[size_t(a)];
            if (id >= axis.keys.size()) return false;
            if (!axis.creator_visible.empty() && (id >= axis.creator_visible.size() || !axis.creator_visible[id]))
                return false;
        }
        // Keep the rule keyed, so a legacy or held K1 catalog cannot re-offer it by omitting the optional flag.
        return axes[species].keys[choice[species]] != "devaronian";
    }
    bool domain_has(const Recipe& r, int portrait, int base) const {
        const Group* g = group(r.group);
        return g && (r.portrait < 0 || r.portrait == portrait) && g->has(base);
    }
    bool domains_overlap(const Recipe& a, const Recipe& b) const {
        if (a.portrait >= 0 && b.portrait >= 0 && a.portrait != b.portrait) return false;
        const Group* x = group(a.group);
        const Group* y = group(b.group);
        if (!x || !y) return true;
        for (int v : x->bases)
            if (y->has(v)) return true;
        return false;
    }

    // The whole file is parsed from memory so the closing digest covers exactly the bytes that were read. Line order:
    // magic, T x3, C x3, A x8, then V G X B D Q R (each kind may repeat; kinds never go backwards), Z.
    bool parse(const std::string& bytes, bool extend_heads = false) {
        {
            const Catalog empty;
            *this = empty;
        }
        extended_heads = extend_heads;
        if (bytes.empty() || bytes.size() > (32u << 20)) return fail(CatalogError::size, 0);
        if (bytes.find('\r') != std::string::npos || bytes.find('\0') != std::string::npos)
            return fail(CatalogError::newline, 0);
        if (bytes.back() != '\n') return fail(CatalogError::trailing, 0);
        const size_t z = bytes.rfind("\nZ\t");
        if (z == std::string::npos) return fail(CatalogError::digest_missing, 0);
        const std::string body = bytes.substr(0, z + 1), zline = bytes.substr(z + 1, bytes.size() - z - 2);
        if (zline.find('\n') != std::string::npos) return fail(CatalogError::trailing, 0);
        const std::string claimed = zline.substr(2);
        if (!hex64(claimed)) return fail(CatalogError::digest_missing, 0);
        if (sha256_hex(body.data(), body.size()) != claimed) return fail(CatalogError::digest_bad, 0);
        supplement_tables = claimed == kja_species_remove01::supplement_catalog_sha;
        retired_tables = claimed == kja_species_remove01::catalog_sha || supplement_tables;
        std::vector<std::string> lines;
        size_t at = 0;
        while (at < body.size()) {
            const size_t end = body.find('\n', at);
            lines.push_back(body.substr(at, end - at));
            at = end + 1;
        }
        if (lines.size() < 16) return fail(CatalogError::empty, 0);
        if (lines[0] != catalog_magic) return fail(CatalogError::magic, 1);
        for (int t = 0; t < 3; ++t) {
            const auto v = split(lines[size_t(1 + t)]);
            int a = 0, b = 0;
            const int ln = 2 + t;
            if (v.size() != 5 || v[0] != "T" || v[1] != table_names[t] || !integer(v[2], 1, 65534, a) ||
                !integer(v[3], 1, 65535, b) || b < a || !hex64(v[4]))
                return fail(CatalogError::table_line, ln);
            if (t == appearance && b <= a) return fail(CatalogError::table_line, ln);
            tables[t].existing = a;
            tables[t].merged = b;
            tables[t].sha256 = v[4];
        }
        if (tables[Table::heads].merged > head_row_limit() + 1) return fail(CatalogError::table_line, 3);
        for (int t = 0; t < 3; ++t) {
            const auto v = split(lines[size_t(4 + t)]);
            const int ln = 5 + t;
            if (v.size() < 3 || v[0] != "C" || v[1] != table_names[t] || v.size() > size_t(max_columns) + 2)
                return fail(CatalogError::columns, ln);
            auto& cols = tables[t].columns;
            cols.assign(v.begin() + 2, v.end());
            for (size_t i = 0; i < cols.size(); ++i) {
                const auto& c = cols[i];
                if (!clean(c, 64, false) || c.find(' ') != std::string::npos || c != lower(c))
                    return fail(CatalogError::column_name, ln);
                for (size_t j = 0; j < i; ++j)
                    if (cols[j] == c) return fail(CatalogError::column_name, ln);
            }
        }
        for (const char* need : {"label", "modeltype", "normalhead", "backuphead", "modela", "texa", "texaevil",
                                 "modelb", "texb", "texbevil"})
            if (tables[appearance].column(need) < 0) return fail(CatalogError::required_column, 5);
        for (const char* need : {"head", "alttexture", "headtexvvve", "headtexvve", "headtexve", "headtexe"})
            if (tables[Table::heads].column(need) < 0) return fail(CatalogError::required_column, 6);
        for (const char* need :
             {"baseresref", "sex", "forpc", "baseresrefe", "baseresrefve", "baseresrefvve", "baseresrefvvve"})
            if (tables[Table::portraits].column(need) < 0) return fail(CatalogError::required_column, 7);
        for (int a = 0; a < axis_count; ++a) {
            const auto v = split(lines[size_t(7 + a)]);
            const int ln = 8 + a;
            int id = 0;
            if (v.size() != 5 || v[0] != "A" || !integer(v[1], 0, axis_count - 1, id) || id != a ||
                v[2] != axis_key(a) || !clean(v[3], 24, false) || (v[4] != "row" && v[4] != "native"))
                return fail(CatalogError::axis, ln);
            axes[a].key = v[2];
            axes[a].label = v[3];
            axes[a].row = v[4] == "row";
        }
        const std::string kinds = "VGXBDQRO";
        int rank = 0;
        for (size_t li = 15; li < lines.size(); ++li) {
            const int ln = int(li) + 1;
            const auto& line = lines[li];
            if (line.empty()) return fail(CatalogError::row_kind, ln);
            const auto v = split(line);
            if (v[0].size() != 1) return fail(CatalogError::row_kind, ln);
            const size_t k = kinds.find(v[0][0]);
            if (k == std::string::npos) return fail(CatalogError::row_kind, ln);
            if (int(k) < rank) return fail(CatalogError::order, ln);
            if (int(k) > 0 && rank == 0)
                for (int a = 0; a < axis_count; ++a)
                    if (axes[a].keys.empty()) return fail(CatalogError::value, ln);
            rank = int(k);
            bool ok = true;
            CatalogError why = CatalogError::none;
            switch (v[0][0]) {
                case 'V': ok = parse_value(v, why); break;
                case 'G': ok = parse_group(v, why); break;
                case 'X': ok = parse_asset(v, why); break;
                case 'B': ok = parse_binding(v, why); break;
                case 'D': ok = parse_head(v, why); break;
                case 'Q': ok = parse_portrait(v, why); break;
                case 'O': ok = parse_clothing(v, why); break;
                default: ok = parse_recipe(v, why); break;
            }
            if (!ok) return fail(why, ln);
        }
        if (rows.empty()) return fail(CatalogError::empty, 0);
        // Every appended heads/portraits row must be described (no unknown rows inside the bound range).
        if (int(heads.size()) + (retired_tables ? kja_species_remove01::heads_total(supplement_tables) : 0) !=
                tables[Table::heads].merged - tables[Table::heads].existing ||
            int(portraits.size()) + (retired_tables ? kja_species_remove01::portraits_total(supplement_tables) : 0) !=
                tables[Table::portraits].merged - tables[Table::portraits].existing)
            return fail(CatalogError::coverage, 0);
        // For every (portrait, base) at most one recipe answers a choice.
        {
            std::vector<size_t> order(rows.size());
            for (size_t i = 0; i < order.size(); ++i) order[i] = i;
            std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return rows[a].choice < rows[b].choice; });
            for (size_t i = 0; i < order.size(); ++i)
                for (size_t j = i + 1; j < order.size() && rows[order[j]].choice == rows[order[i]].choice; ++j)
                    if (domains_overlap(rows[order[i]], rows[order[j]])) return fail(CatalogError::duplicate_tuple, 0);
        }
        digest = claimed;
        return true;
    }

private:
    // V <axis> <id> <key> <name> <commit> [<creator_visible>]: ids contiguous from 0 per axis; id 0 is the native value
    // ("native" for skin).
    bool parse_value(const std::vector<std::string>& v, CatalogError& why) {
        why = CatalogError::value;
        int a = 0, id = 0, commit = 0, visible = 1;
        if ((v.size() != 6 && v.size() != 7) || !integer(v[1], 0, axis_count - 1, a) ||
            !integer(v[2], 0, value_limit(a) - 1, id) || id != int(axes[a].keys.size()) || !key_text(v[3], 24) ||
            !clean(v[4], a == head ? 48 : 24, false) || !integer(v[5], 0, 1, commit) || value_of(a, v[3]) >= 0 ||
            (v.size() == 7 && !integer(v[6], 0, 1, visible)) || (id == 0 && !visible))
            return false;
        if (id == 0 && a == skin && v[3] != "native") return false;
        if (id == 0 && a == headsrc && v[3] != "kotor") return false;
        if (a == headsrc && v[3] != "kotor" && v[3] != "jka" && v[3] != "k1retail") return false;
        axes[a].keys.push_back(v[3]);
        axes[a].names.push_back(v[4]);
        axes[a].commit.push_back(commit);
        axes[a].creator_visible.push_back(visible);
        return true;
    }
    // G <id> <sex> <base,base,...>: sorted unique native PC base rows of one sex.
    bool parse_group(const std::vector<std::string>& v, CatalogError& why) {
        why = CatalogError::group;
        Group g;
        if (v.size() != 4 || !integer(v[1], 0, 65534, g.id) || g.id != int(groups.size()) ||
            !integer(v[2], 0, 1, g.sex))
            return false;
        size_t at = 0;
        const std::string& list = v[3];
        for (;;) {
            const size_t e = list.find(',', at);
            int b = 0;
            if (!integer(list.substr(at, e == std::string::npos ? std::string::npos : e - at), 0, 65534, b) ||
                b >= tables[appearance].existing)
                return false;
            if (!g.bases.empty() && b <= g.bases.back()) return false;
            g.bases.push_back(b);
            if (g.bases.size() > size_t(max_group)) return false;
            if (e == std::string::npos) break;
            at = e + 1;
        }
        groups.push_back(std::move(g));
        return true;
    }
    // X <resref> <tga|tpc|mdl|mdx|wav> <size> <sha256>: every kja file the catalog may reference.
    bool parse_asset(const std::vector<std::string>& v, CatalogError& why) {
        why = CatalogError::asset;
        Asset a;
        if (v.size() != 5 || !canonical_resref(v[1]) || restype_of(v[2]) < 0 || v[3].empty() || v[3].size() > 10 ||
            !hex64(v[4]))
            return false;
        for (char c : v[3])
            if (c < '0' || c > '9') return false;
        if (v[3].size() > 1 && v[3][0] == '0') return false;
        a.size = strtoull(v[3].c_str(), nullptr, 10);
        if (!a.size) return false;
        a.resref = v[1];
        a.type = v[2];
        a.sha256 = v[4];
        if (asset(a.resref, a.type)) return false;
        assets.push_back(a);
        return true;
    }
    // B <prefix> <model> <source> <palette> <01,02,...>: prefix <= 14 chars (two variation digits complete the resref).
    // Source "****" = the native cell is BLANK (the model's own bitmap, e.g. P_AttonBB TexB/TexBEvil -> P_AttonBA).
    bool parse_binding(const std::vector<std::string>& v, CatalogError& why) {
        why = CatalogError::binding;
        Binding b;
        if (v.size() != 6 || !canonical_resref(v[1], 14) || v[1].compare(0, 2, "kj") || !clean(v[2], 16, false) ||
            !clean(v[3], 14, false) || value_of(skin, v[4]) <= 0)
            return false;
        b.prefix = v[1];
        b.model = v[2];
        b.source = v[3] == "****" ? std::string() : v[3];
        b.palette = v[4];
        size_t at = 0;
        const std::string& list = v[5];
        for (;;) {
            const size_t end = list.find(',', at);
            const std::string n = list.substr(at, end == std::string::npos ? std::string::npos : end - at);
            if (n.size() != 2 || n[0] < '0' || n[0] > '9' || n[1] < '0' || n[1] > '9' || n == "00") return false;
            if (!b.variations.empty() && n <= b.variations.back()) return false;
            b.variations.push_back(n);
            if (end == std::string::npos) break;
            at = end + 1;
        }
        if (b.variations.front() != "01") return false; // 0x0085E320 falls back to 01; TEX?EVIL always uses "%s01"
        for (const auto& n : b.variations)
            if (!texture_asset(b.prefix + n)) return false;
        for (const auto& o : bindings)
            if (o.prefix == b.prefix ||
                (same_ci(o.model, b.model) && same_ci(o.source, b.source) && o.palette == b.palette))
                return false;
        bindings.push_back(b);
        return true;
    }
    // D <row> <source> <origin kotor|jka|tripo> <palette> <heads cells...>: appended heads.2da row, contiguous from existing.
    bool parse_head(const std::vector<std::string>& v, CatalogError& why) {
        why = CatalogError::head_def;
        HeadDef d;
        const auto& t = tables[Table::heads];
        if (v.size() != 5 + t.columns.size() || !integer(v[1], 0, 65534, d.row) || !integer(v[2], 0, 65534, d.source))
            return false;
        const int expected =
            retired_tables
                ? (supplement_tables
                       ? kja_species_remove01::next_supplement_heads(heads.empty() ? t.existing : heads.back().row + 1)
                       : kja_species_remove01::next_heads(heads.empty() ? t.existing : heads.back().row + 1))
                : t.existing + int(heads.size());
        if (d.row != expected || d.row >= t.merged || d.row > head_row_limit() || d.source >= t.existing) return false;
        if ((v[3] != "kotor" && v[3] != "jka" && v[3] != "tripo") || (v[4] != "native" && value_of(skin, v[4]) <= 0))
            return false;
        d.origin = v[3];
        d.palette = v[4];
        d.cells.assign(v.begin() + 5, v.end());
        for (const auto& s : d.cells)
            if (!clean(s, 16, true)) return false;
        const std::string& head = d.cells[size_t(t.column("head"))];
        if (head.empty()) return false;
        if (starts_ci(head, "kj") && !model_asset(head))
            return false; // converted/variant head models ship as declared assets
        if ((d.origin == "jka" || d.origin == "tripo") && !starts_ci(head, "kj")) return false;
        for (size_t i = 0; i < t.columns.size(); ++i)
            if (head_texture_column(t.columns[i]) && starts_ci(d.cells[i], "kj") && !texture_asset(d.cells[i]))
                return false;
        heads.push_back(std::move(d));
        return true;
    }
    // Q <row> <source> <species value id> <palette> <portraits cells...>: appended ForPC=0 row, contiguous from
    // existing.
    bool parse_portrait(const std::vector<std::string>& v, CatalogError& why) {
        why = CatalogError::portrait_def;
        PortraitDef q;
        const auto& t = tables[Table::portraits];
        if (v.size() != 5 + t.columns.size() || !integer(v[1], 0, 65534, q.row) || !integer(v[2], 0, 65534, q.source) ||
            !integer(v[3], 0, max_values - 1, q.species))
            return false;
        const int expected = retired_tables
                                 ? (supplement_tables ? kja_species_remove01::next_supplement_portraits(
                                                            portraits.empty() ? t.existing : portraits.back().row + 1)
                                                      : kja_species_remove01::next_portraits(
                                                            portraits.empty() ? t.existing : portraits.back().row + 1))
                                 : t.existing + int(portraits.size());
        if (q.row != expected || q.row >= t.merged || q.source >= t.existing ||
            q.species >= int(axes[species].keys.size()))
            return false;
        if (v[4] != "native" && value_of(skin, v[4]) <= 0) return false;
        q.palette = v[4];
        q.cells.assign(v.begin() + 5, v.end());
        for (const auto& s : q.cells)
            if (!clean(s, 32, true)) return false;
        if (q.cells[size_t(t.column("forpc"))] != "0") return false; // the native ForPC chooser list stays unchanged
        if (!texture_asset(q.cells[size_t(t.column("baseresref"))])) return false;
        for (size_t i = 0; i < t.columns.size(); ++i)
            if (portrait_texture_column(t.columns[i]) && starts_ci(q.cells[i], "kj") && !texture_asset(q.cells[i]))
                return false;
        portraits.push_back(std::move(q));
        return true;
    }
    // R <row> <base> <group> <portrait|-1> <sex> <donor> <commit> <headmode> <head> <portrait_id|-1> <native_portrait>
    //   <c0..c7> <profile> <palette> <hand_profile> <origin> <appearance cells...>
    bool parse_recipe(const std::vector<std::string>& v, CatalogError& why) {
        const auto& a = tables[appearance];
        why = CatalogError::row_fields;
        if (v.size() != 24 + a.columns.size()) return false;
        if (rows.size() >= size_t(max_rows)) {
            why = CatalogError::size;
            return false;
        }
        Recipe r;
        why = CatalogError::number;
        struct Field {
            int* out;
            long low, high;
        };
        const Field fields[] = {{&r.row, 1, 65534},
                                {&r.base, 0, 65534},
                                {&r.group, 0, 65534},
                                {&r.portrait, -1, 65534},
                                {&r.sex, 0, 1},
                                {&r.donor, 0, 65534},
                                {&r.commit, 0, 1},
                                {&r.headmode, 0, 2},
                                {&r.head, -1, 65534},
                                {&r.portrait_id, -1, 65534},
                                {&r.native_portrait, 0, 65534}};
        for (unsigned i = 0; i < 11; ++i)
            if (!integer(v[i + 1], fields[i].low, fields[i].high, *fields[i].out)) return false;
        for (int x = 0; x < axis_count; ++x) {
            int id = 0;
            if (!integer(v[size_t(12 + x)], 0, value_limit(x) - 1, id) || id >= int(axes[x].keys.size())) return false;
            r.choice[size_t(x)] = uint8_t(id);
        }
        {
            const std::string& p = v[20];
            if (p.empty() || p.size() > 10) return false;
            for (char c : p)
                if (c < '0' || c > '9') return false;
            const unsigned long long pv = strtoull(p.c_str(), nullptr, 10);
            if (pv == 0 || pv > 0xffffffffull) return false;
            r.profile = uint32_t(pv);
        }
        r.palette = v[21];
        r.hand_profile = v[22];
        r.origin = v[23];
        why = CatalogError::text;
        if (!clean(r.palette, 24, false) || !clean(r.hand_profile, 80, false) || !key_text(r.origin, 16)) return false;
        why = CatalogError::range; // appended rows only: a recipe never points at, or replaces, a pre-existing row
        const Group* g = group(r.group);
        const auto& ht = tables[Table::heads];
        const auto& pt = tables[Table::portraits];
        if (r.row < a.existing || r.row >= a.merged || r.base >= a.existing || r.donor >= a.existing ||
            r.row == r.base || !g || g->sex != r.sex || !g->has(r.base) || r.head >= ht.merged ||
            r.head > head_row_limit() || r.portrait >= pt.existing || r.native_portrait >= pt.existing ||
            r.portrait_id >= pt.merged)
            return false;
        if (r.head > max_head_row && r.headmode != 1) return false;
        why = CatalogError::native_tuple;
        if (native_choice(r.choice)) return false;
        why = CatalogError::profile;
        if (r.palette != palette_of(r.choice) || r.profile != profile_id(r.palette, r.hand_profile)) return false;
        why = CatalogError::commit;
        if (r.commit)
            for (int x = 0; x < axis_count; ++x)
                if (!axes[x].commit[r.choice[size_t(x)]]) return false;
        // Portrait-bound recipes keep their own native portrait (re-opened through the native list); portrait-free
        // recipes always name their head (the domain spans many portraits, so no portrait head can be "theirs").
        why = CatalogError::domain;
        if (r.portrait >= 0 && (r.portrait_id >= 0 || r.native_portrait != r.portrait)) return false;
        if (r.portrait < 0 && !r.headmode) return false;
        // A combined native Wookiee is explicit, never a missing B head.
        if (r.combined_body()) {
            if (r.head != -1 || r.origin != "native_body" || axes[headsrc].keys[r.choice[headsrc]] != "kotor" ||
                (!(kja_c4::is_fullbody(r.row, r.sex, r.donor, axes[species].keys[r.choice[species]].c_str(),
                                       r.hand_profile.c_str())) &&
                 (axes[species].keys[r.choice[species]] != "wookiee" ||
                  r.hand_profile != (r.sex ? "wookiee_f" : "wookiee_m"))))
                return false;
        } else if (r.head < 0 || r.origin == "native_body")
            return false;
        r.cells.assign(v.begin() + 24, v.end());
        why = CatalogError::text;
        for (const auto& s : r.cells)
            if (!clean(s, 255, true)) return false;
        why = CatalogError::label_namespace;
        if (r.cells[size_t(a.column("label"))].compare(0, strlen(label_prefix), label_prefix)) return false;
        why = CatalogError::head_def;
        if (r.combined_body()) {
            const int race = a.column("race"), rt = a.column("racetex");
            if (race < 0 || rt < 0 || r.cells[size_t(a.column("modeltype"))] != "F" ||
                !r.cells[size_t(a.column("normalhead"))].empty() || !r.cells[size_t(a.column("backuphead"))].empty() ||
                (!r.cells[size_t(rt)].empty() && !canonical_resref(lower(r.cells[size_t(rt)]))) ||
                !canonical_resref(r.cells[size_t(race)]) ||
                (!starts_ci(r.cells[size_t(race)], "kj") &&
                 !(kja_c4::is_fullbody(r.row, r.sex, r.donor, axes[species].keys[r.choice[species]].c_str(),
                                       r.hand_profile.c_str()))) ||
                (!model_asset(r.cells[size_t(race)]) &&
                 (!kja_wholebody::find(r.row) || !kja_wholebody::find(r.row)->stock)))
                return false;
        } else {
            {
                const std::string& nh = r.cells[size_t(a.column("normalhead"))];
                const std::string& bh = r.cells[size_t(a.column("backuphead"))];
                if (nh != std::to_string(r.head)) return false;
                if (r.headmode && bh != nh) return false;
            }
            {
                const HeadDef* d = r.head >= ht.existing ? head_def(r.head) : nullptr;
                if (r.head >= ht.existing && (!d || (d->palette != "native" && d->palette != r.palette))) return false;
                const bool jka = axes[headsrc].keys[r.choice[headsrc]] == "jka";
                if (jka != (d && d->origin == "jka")) return false; // a JKA head is always an appended jka row
                if (!r.headmode && r.head >= ht.existing) return false;
            }
        }
        why = CatalogError::portrait_def;
        if (r.own_portrait() && r.portrait_id >= pt.existing) {
            const PortraitDef* q = portrait_def(r.portrait_id);
            if (!q || q->species != r.choice[species]) return false;
        }
        // Bound texture cells must name a known prefix of the recipe's palette (the table cross-check is in validate).
        why = CatalogError::binding;
        for (size_t i = 0; i < a.columns.size(); ++i)
            if (texture_column(a.columns[i]) && starts_ci(r.cells[i], "kj")) {
                const Binding* b = binding_by_prefix(r.cells[i]);
                if ((!b || b->palette != r.palette || r.cells[i] != b->prefix) &&
                    !kja_fp6b::declared(r.row, r.sex, a.columns[i], r.cells[i]))
                    return false;
            }
        if (by_row_index.count(r.row)) {
            why = CatalogError::duplicate_row;
            return false;
        }
        for (const auto& o : rows)
            if (o.profile == r.profile && (o.palette != r.palette || o.hand_profile != r.hand_profile)) {
                why = CatalogError::profile;
                return false;
            }
        by_row_index[r.row] = rows.size();
        rows.push_back(std::move(r));
        return true;
    }
    // O row kept_id sex ModelB mdl_sha mdx_sha ModelA|-empty mdl_sha|-empty mdx_sha|-empty measured_sha.
    bool parse_clothing(const std::vector<std::string>& v, CatalogError& why) {
        why = CatalogError::row_fields;
        if (v.size() != 11) return false;
        kja_m17_clothing::Binding b;
        if (!integer(v[1], 1, 65534, b.row) || !integer(v[3], 0, 1, b.sex)) return false;
        b.id = v[2];
        b.clothing = {v[4], v[5], v[6]};
        b.underwear = {v[7], v[8], v[9]};
        b.measured = v[10];
        const Recipe* r = by_row(b.row);
        if (!b.valid() || !r || r->sex != b.sex || r->combined_body() || clothing_for(b.row)) return false;
        const std::string& choice = axes[outfit].keys[r->choice[outfit]];
        const std::string prefix = b.id + "_c";
        if (choice.size() != prefix.size() + 2 || choice.compare(0, prefix.size(), prefix) ||
            choice[prefix.size()] < '0' || choice[prefix.size()] > '9' || choice.back() < '0' || choice.back() > '9' ||
            choice.substr(prefix.size()) == "00")
            return false;
        for (const auto* model : {&b.clothing, &b.underwear})
            if (!model->absent()) {
                const auto* mdl = asset(model->ref, "mdl");
                const auto* mdx = asset(model->ref, "mdx");
                if (!mdl || !mdx || mdl->sha256 != model->mdl || mdx->sha256 != model->mdx) return false;
            }
        const auto& a = app();
        for (const auto pair :
             {std::pair<const char*, const kja_m17_clothing::Model*>{"b", &b.clothing}, {"a", &b.underwear}}) {
            if (pair.second->absent()) continue;
            const int model = a.column(std::string("model") + pair.first),
                      tex = a.column(std::string("tex") + pair.first),
                      evil = a.column(std::string("tex") + pair.first + "evil");
            if (model < 0 || tex < 0 || evil < 0 || r->cells[size_t(model)] != pair.second->ref ||
                !r->cells[size_t(evil)].empty())
                return false;
            const auto& texture = r->cells[size_t(tex)];
            if (!texture.empty() && !(pair.first[0] == 'b' && b.skin_atlas(texture) && texture_asset(texture + "01")))
                return false;
        }
        clothing.push_back(std::move(b));
        return true;
    }

public:
    // Recipe answering a choice in one native context (portrait id, base row); nullptr = none. The native tuple is
    // never a recipe.
    template <class Verify> void configure_optional_heads(Verify& verify) {
        k1_heads_ready = false;
        if (!supplement_tables) return;
        bool found = false;
        for (const auto& a : assets)
            if (a.resref.compare(0, 3, "kj1") == 0) {
                found = true;
                if (!verify(a)) return;
            }
        k1_heads_ready = found;
    }
    const Recipe* find(int portrait, int base, const Choice& c) const {
        for (const auto& r : rows)
            if (r.choice == c && domain_has(r, portrait, base)) return &r;
        return nullptr;
    }
};

// This policy is owned by the portrait chooser. Catalog lookup, persistence, and C4 binding admission keep using the
// complete verified catalog.
class CreatorAllowlist {
    using GroupKey = std::pair<int, int>; // resolved catalog species value, recipe sex
    std::map<GroupKey, std::set<int>> listed_;

public:
    static constexpr size_t max_bytes = 512u * 1024u;
    bool active() const { return !listed_.empty(); }
    bool restricts(int species_value, int sex) const { return listed_.count({species_value, sex}) != 0; }
    bool allows(const Recipe& recipe) const {
        const auto group = listed_.find({recipe.choice[species], recipe.sex});
        return group == listed_.end() || group->second.count(recipe.row) != 0;
    }
    bool parse(const std::string& bytes, const Catalog& catalog) {
        listed_.clear(); // publish the staged policy only after the last row passes
        if (bytes.empty() || bytes.size() > max_bytes || bytes.back() != '\n' ||
            bytes.find('\r') != std::string::npos || bytes.find('\0') != std::string::npos)
            return false;
        const size_t first = bytes.find('\n');
        const auto header = Catalog::split(bytes.substr(0, first));
        if (header.size() != 2 || header[0] != "KJA_CREATOR_ALLOWLIST_V001" || !Catalog::hex64(header[1]) ||
            header[1] != catalog.digest)
            return false;
        std::map<GroupKey, std::set<int>> staged;
        std::set<GroupKey> seen;
        std::set<int>* rows = nullptr;
        GroupKey key{};
        for (size_t at = first + 1; at < bytes.size();) {
            const size_t end = bytes.find('\n', at);
            const auto fields = Catalog::split(bytes.substr(at, end - at));
            at = end + 1;
            if (fields.size() == 4 && fields[0] == "G") {
                const int id = catalog.value_of(species, fields[1]);
                int sex = -1;
                if (id < 0 || !Catalog::integer(fields[2], 0, 1, sex) || !seen.emplace(id, sex).second) return false;
                key = {id, sex};
                rows = nullptr;
                if (fields[3] == "all") continue;
                // The native Human portrait has no R row and is always available. Retain that escape route when a file
                // empties every managed group.
                if (fields[3] != "list" || id == 0 ||
                    std::none_of(catalog.rows.begin(), catalog.rows.end(),
                                 [&](const Recipe& r) { return r.sex == sex && r.choice[species] == id; }))
                    return false;
                rows = &staged[key];
            } else if (fields.size() == 2 && fields[0] == "R" && rows) {
                int row = -1;
                if (!Catalog::integer(fields[1], 1, 65534, row)) return false;
                const Recipe* recipe = catalog.by_row(row);
                if (!recipe || recipe->choice[species] != key.first || recipe->sex != key.second ||
                    !rows->insert(row).second)
                    return false;
            } else
                return false;
        }
        listed_.swap(staged);
        return true;
    }
};

// choice stepping
// The UI only lands on available choices. Stepping axis k picks the next distinct value of k (direction dir) that some
// available choice has; among those choices it keeps as many other axes as possible (identity axes first, axis_weight),
// ties broken by the smallest choice. The native tuple (all zero) is always available.
inline int keep_score(const Choice& c, const Choice& cur, int k) {
    int s = 0;
    for (int j = 0; j < axis_count; ++j)
        if (j != k && c[size_t(j)] == cur[size_t(j)]) s += axis_weight(j);
    return s;
}
inline bool best_with(const std::vector<Choice>& avail, const Choice& cur, int k, int value, Choice& out,
                      int sex = -1) {
    // Only a quarantined male Zabrak default18 prefers approved55. Explicit head cycling and every other species/sex
    // retain the old ordering.
    const int destination_species = k == species ? value : int(cur[species]);
    bool missing18 = true, have55 = false;
    if (sex == 0 && destination_species == 2 && cur[head] == 18 && k != head) {
        for (const auto& c : avail) {
            if (k >= 0 && c[size_t(k)] != value) continue;
            if (c[species] != 2) continue;
            if (c[head] == 18) missing18 = false;
            if (c[head] == 55) have55 = true;
        }
    }
    const bool prefer55 = sex == 0 && destination_species == 2 && cur[head] == 18 && k != head && missing18 && have55;
    bool found = false;
    int best = -1;
    for (const auto& c : avail) {
        if (k >= 0 && c[size_t(k)] != value) continue;
        if (prefer55 && (c[species] != 2 || c[head] != 55)) continue;
        const int s = keep_score(c, cur, k);
        if (!found || s > best || (s == best && c < out)) {
            out = c;
            best = s;
            found = true;
        }
    }
    return found;
}
// Stepping k moves only inside it (a cosmetic row never drags Species, Head, Outfit or Skin along); lower axes may
// snap.
inline std::vector<Choice> context_of(const std::vector<Choice>& avail, const Choice& cur, int k) {
    std::vector<Choice> v;
    if (k < 0 || k >= axis_count) return v;
    for (const auto& c : avail) {
        bool keep = true;
        for (int j = 0; j < axis_count && keep; ++j)
            if (j != k && axis_weight(j) > axis_weight(k) && c[size_t(j)] != cur[size_t(j)]) keep = false;
        if (keep) v.push_back(c);
    }
    return v;
}
// Distinct values of axis k reachable from cur (the current value included when it is offered). < 2 = the axis is not
// live.
inline int axis_values(const std::vector<Choice>& avail, const Choice& cur, int k) {
    std::set<int> v;
    for (const auto& c : context_of(avail, cur, k)) v.insert(c[size_t(k)]);
    return int(v.size());
}
inline std::array<bool, axis_count> live_axes(const std::vector<Choice>& avail, const Choice& cur) {
    std::array<bool, axis_count> live{};
    for (int k = 0; k < axis_count; ++k) live[size_t(k)] = axis_values(avail, cur, k) > 1;
    return live;
}
inline bool step_in_context(const std::vector<Choice>& avail, const Choice& cur, int k, int dir, Choice& out, int sex) {
    std::vector<int> values;
    for (const auto& c : avail)
        if (std::find(values.begin(), values.end(), int(c[size_t(k)])) == values.end()) values.push_back(c[size_t(k)]);
    std::sort(values.begin(), values.end());
    const int n = int(values.size()), now = cur[size_t(k)];
    // Index of the current value, or of the slot it would occupy when it is no longer available.
    const int slot = int(std::lower_bound(values.begin(), values.end(), now) - values.begin());
    const bool present = slot < n && values[size_t(slot)] == now;
    int i = present ? slot : (dir > 0 ? slot - 1 : slot);
    for (int tries = 0; tries < n; ++tries) {
        i = ((i + dir) % n + n) % n;
        if (values[size_t(i)] == now) continue;
        if (best_with(avail, cur, k, values[size_t(i)], out, sex)) return true;
    }
    return false;
}
inline bool step(const std::vector<Choice>& all, const Choice& cur, int k, int dir, Choice& out, int sex = -1) {
    if (k < 0 || k >= axis_count || (dir != 1 && dir != -1)) return false;
    return step_in_context(context_of(all, cur, k), cur, k, dir, out, sex);
}
// Closest available choice to a stale one (after a native portrait change or a refusal): every axis weighs axis_weight.
inline Choice nearest(const std::vector<Choice>& avail, const Choice& cur, int sex = -1) {
    if (std::find(avail.begin(), avail.end(), cur) != avail.end()) return cur;
    Choice out{};
    best_with(avail, cur, -1, 0, out, sex);
    return out;
}

// recipe validation
enum class Refusal : int {
    none,
    table_unavailable,
    table_short,
    row_missing,
    column_missing,
    row_cell_mismatch,
    label_namespace,
    underwear_changed,
    base_cell_changed,
    clothing_mismatch,
    head_mismatch,
    modeltype,
    empty_clothing,
    no_recipe,
    preview_only,
    identity,
    apply_failed,
    models_missing,
    fault,
    texture_unbound,
    head_row_mismatch,
    portrait_mismatch,
    asset_missing,
    domain,
    race_rules
};
inline const char* name(Refusal r) {
    static const char* n[] = {"none",
                              "table_unavailable",
                              "table_short",
                              "row_missing",
                              "column_missing",
                              "row_cell_mismatch",
                              "label_namespace",
                              "underwear_changed",
                              "base_cell_changed",
                              "clothing_mismatch",
                              "head_mismatch",
                              "modeltype",
                              "empty_clothing",
                              "no_recipe",
                              "preview_only",
                              "identity",
                              "apply_failed",
                              "models_missing",
                              "fault",
                              "texture_unbound",
                              "head_row_mismatch",
                              "portrait_mismatch",
                              "asset_missing",
                              "domain",
                              "race_rules"};
    const int i = int(r);
    return i >= 0 && i < int(sizeof(n) / sizeof(*n)) ? n[i] : "?";
}
// A refusal about the recipe or the tables (skip it and keep the panel); the others are native failures (fail open).
inline bool recipe_refusal(Refusal r) {
    return r != Refusal::none && r != Refusal::apply_failed && r != Refusal::models_missing && r != Refusal::identity &&
           r != Refusal::fault;
}

// Res: bool rows(int table,int& n); bool cell(int table,int row,const std::string& column,std::string& out) (false =
// column absent/unreadable; an empty cell is true with out==""); bool exists(const std::string&
// lowercase_resref,uint16_t restype). The native implementation reads K2's own loaded C2DAs (Override wins) and
// CExoResMan::Exists 0x00711ED0.
template <class Res> bool texture_exists(Res& res, const std::string& resref) {
    const std::string r = lower(resref);
    return res.exists(r, restype_tga) || res.exists(r, restype_tpc);
}
template <class Res> Refusal validate_head(const Catalog& c, const Recipe& r, Res& res) {
    const auto& t = c.tables[heads];
    int n = 0;
    if (!res.rows(heads, n)) return Refusal::table_unavailable;
    if (r.head < t.existing) {
        std::string h;
        if (r.head >= n || !res.cell(heads, r.head, "head", h) || h.empty()) return Refusal::head_row_mismatch;
        return Refusal::none;
    }
    const HeadDef* d = c.head_def(r.head);
    if (!d) return Refusal::head_row_mismatch;
    if (n < t.merged) return Refusal::table_short;
    std::string now, source;
    const int alt = t.column("alttexture");
    const bool recoloured = d->cells[size_t(alt)] != "" && starts_ci(d->cells[size_t(alt)], "kj");
    for (size_t i = 0; i < t.columns.size(); ++i) {
        const std::string& col = t.columns[i];
        const std::string& want = d->cells[i];
        if (!res.cell(heads, r.head, col, now) || !res.cell(heads, d->source, col, source))
            return Refusal::column_missing;
        if (now != want) return Refusal::row_cell_mismatch;
        if (col == "head") {
            if (want == source) continue;
            if (!c.model_asset(want)) return Refusal::head_row_mismatch;
            if (!res.exists(lower(want), restype_mdl) || !res.exists(lower(want), restype_mdx))
                return Refusal::asset_missing;
            continue;
        }
        if (head_texture_column(col)) {
            if (want.empty()) continue;
            // A recoloured head never inherits the native dark-side textures (they would turn the face human-coloured).
            if (want == source && !(recoloured && col != "alttexture")) continue;
            if (!c.texture_asset(want)) return Refusal::head_row_mismatch;
            if (!texture_exists(res, want)) return Refusal::asset_missing;
            continue;
        }
        if (want != source) return Refusal::head_row_mismatch;
    }
    return Refusal::none;
}
template <class Res> Refusal validate_portrait(const Catalog& c, const Recipe& r, Res& res) {
    if (!r.own_portrait()) return Refusal::none;
    const auto& t = c.tables[portraits];
    int n = 0;
    if (!res.rows(portraits, n)) return Refusal::table_unavailable;
    if (r.portrait_id < t.existing) {
        std::string b;
        if (r.portrait_id >= n || !res.cell(portraits, r.portrait_id, "baseresref", b) || b.empty())
            return Refusal::portrait_mismatch;
        return Refusal::none;
    }
    const PortraitDef* q = c.portrait_def(r.portrait_id);
    if (!q) return Refusal::portrait_mismatch;
    if (n < t.merged) return Refusal::table_short;
    std::string now, source;
    for (size_t i = 0; i < t.columns.size(); ++i) {
        const std::string& col = t.columns[i];
        const std::string& want = q->cells[i];
        if (!res.cell(portraits, r.portrait_id, col, now) || !res.cell(portraits, q->source, col, source))
            return Refusal::column_missing;
        if (now != want) return Refusal::row_cell_mismatch;
        if (col == "forpc") continue; // parse requires "0"
        if (col == "sex") {
            if (want != std::to_string(r.sex) || want != source) return Refusal::portrait_mismatch;
            continue;
        }
        if (portrait_texture_column(col)) {
            if (col != "baseresref" && want.empty())
                continue; // empty alignment cells fall back to BaseResRef (0x0084A230)
            if (!c.texture_asset(want)) return Refusal::portrait_mismatch;
            if (!texture_exists(res, want)) return Refusal::asset_missing;
            continue;
        }
        if (want != source) return Refusal::portrait_mismatch;
    }
    return Refusal::none;
}
// F-type donor biology is authoritative. Only namespace label, the hash-declared combined model alias and an empty
// RaceTex may differ. Never apply B-type clothing/texture-prefix exceptions to this branch.
template <class Res> Refusal validate_combined_body(const Catalog& c, const Recipe& r, Res& res) {
    const auto* spec = kja_wholebody::find(r.row);
    const auto* binding = kja_c4::binding(r.row);
    if (!spec || !binding || !binding->fullbody || !binding->ready || !kja_c4::runtime_available ||
        !kja_c4::catalog_matches(c.digest))
        return Refusal::asset_missing;
    if (!r.combined_body() || r.head != -1 || r.origin != "native_body" || r.sex != int(spec->sex) ||
        r.donor != int(spec->donor) || c.axes[species].keys[r.choice[species]] != spec->species ||
        c.axes[headsrc].keys[r.choice[headsrc]] != "kotor" || r.choice[head] != spec->head_choice || r.choice[hair] ||
        r.choice[eyes] || r.choice[markings] || r.choice[outfit] ||
        r.hand_profile != std::string(spec->species) + (r.sex ? "_f" : "_m"))
        return Refusal::domain;
    const auto& a = c.app();
    std::string now, donor;
    if (!res.cell(appearance, r.donor, "modeltype", donor) || donor != "F") return Refusal::modeltype;
    for (size_t i = 0; i < a.columns.size(); ++i) {
        const auto& col = a.columns[i];
        if (!res.cell(appearance, r.row, col, now) || !res.cell(appearance, r.donor, col, donor))
            return Refusal::column_missing;
        if (now != r.cells[i]) return Refusal::row_cell_mismatch;
        if (donor == "****") donor.clear();
        if (col == "label") {
            if (now.compare(0, strlen(label_prefix), label_prefix)) return Refusal::label_namespace;
            continue;
        }
        if (col == "race") {
            if (!same_ci(now, spec->model) || (!spec->stock && !c.model_asset(now)) ||
                (spec->stock && !same_ci(now, donor)) || !res.exists(lower(now), restype_mdl) ||
                !res.exists(lower(now), restype_mdx))
                return Refusal::asset_missing;
            continue;
        }
        if (col == "racetex") {
            if (!same_ci(now, spec->racetex) || (spec->stock && !same_ci(now, donor))) return Refusal::texture_unbound;
            if (!now.empty() && !texture_exists(res, now)) return Refusal::asset_missing;
            continue;
        }
        if (head_column(col)) {
            if (!now.empty()) return Refusal::head_mismatch;
            continue;
        }
        if (col == "equipslotslocked") {
            if (now != "2") return Refusal::base_cell_changed;
            continue;
        }
        if (now != donor) return Refusal::base_cell_changed;
    }
    return validate_portrait(c, r, res);
}
// Rule: the installed row equals the recipe; every column except label, clothing (ModelB/TexB/TexBEvil from the donor),
// the two head columns (recipe head when headmode=1) and BOUND texture cells equals the native base row. A texture cell
// may differ from its native value only when it is exactly the prefix of a catalog binding whose model equals the row's
// own (native) Model<letter> cell, whose source equals the native texture cell and whose palette is the recipe palette.
// CHARGEN06 canonical B row: original Wookiee donor biology plus exact fixed body/head assets. Current F recipes remain
// refused before mutation.
template <class Res> Refusal validate_c6_wookiee_split(const Catalog& c, const Recipe& r, Res& res) {
    const auto* spec = kja_chargen6_split::find(r.row);
    if (!spec || r.sex != int(spec->sex) || r.donor != int(spec->donor) || r.headmode != 1 || r.head < 0 ||
        r.head > max_head_row || r.origin != "native_split" || c.axes[species].keys[r.choice[species]] != "wookiee" ||
        c.axes[headsrc].keys[r.choice[headsrc]] != "kotor" || r.choice[hair] || r.choice[outfit] ||
        r.hand_profile != (r.sex ? "wookiee_f" : "wookiee_m"))
        return Refusal::domain;
    std::string now, donor;
    if (!res.cell(appearance, r.base, "modeltype", now) || now != "B" ||
        !res.cell(appearance, r.donor, "modeltype", donor) || donor != "F")
        return Refusal::modeltype;
    for (const auto* model : {spec->body, spec->head})
        if (!c.model_asset(model) || !res.exists(model, restype_mdl) || !res.exists(model, restype_mdx))
            return Refusal::asset_missing;
    const auto& a = c.app();
    for (size_t i = 0; i < a.columns.size(); ++i) {
        const auto& col = a.columns[i];
        if (!res.cell(appearance, r.row, col, now) || !res.cell(appearance, r.donor, col, donor))
            return Refusal::column_missing;
        if (now != r.cells[i]) return Refusal::row_cell_mismatch;
        if (donor == "****") donor.clear();
        if (col == "label") {
            if (now.compare(0, strlen(label_prefix), label_prefix)) return Refusal::label_namespace;
            continue;
        }
        if (col == "modeltype") {
            if (now != "B") return Refusal::modeltype;
            continue;
        }
        if (col == "race" || model_column(col)) {
            if (now != spec->body) return Refusal::clothing_mismatch;
            continue;
        }
        if (head_column(col)) {
            if (now != std::to_string(r.head)) return Refusal::head_mismatch;
            continue;
        }
        if (col == "racetex" || texture_column(col)) {
            if (!now.empty()) return Refusal::texture_unbound;
            continue;
        }
        if (col == "equipslotslocked") {
            if (now != "2") return Refusal::base_cell_changed;
            continue;
        }
        if (now != donor) return Refusal::base_cell_changed;
    }
    for (const auto& col : c.tables[heads].columns) {
        if (!res.cell(heads, r.head, col, now)) return Refusal::column_missing;
        if (col == "head") {
            if (now != spec->head) return Refusal::head_row_mismatch;
        } else if (!now.empty())
            return Refusal::head_row_mismatch;
    }
    return validate_portrait(c, r, res);
}

template <class Res> Refusal validate(const Catalog& c, const Recipe& r, Res& res) {
    if (const auto* b = kja_c4::binding(r.row)) {
        if (!kja_c4::runtime_available || !b->ready || !kja_c4::catalog_matches(c.digest) ||
            !res.exists(b->model, restype_mdl) || !res.exists(b->model, restype_mdx) ||
            (*b->hair && (!res.exists(b->hair, restype_mdl) || !res.exists(b->hair, restype_mdx))))
            return Refusal::asset_missing;
    }
    const auto& a = c.app();
    int n = 0, nh = 0, np = 0;
    if (!res.rows(appearance, n) || !res.rows(heads, nh) || !res.rows(portraits, np)) return Refusal::table_unavailable;
    // The three bound tables are one install: a partial install refuses every recipe (the native panel keeps working).
    if (n < a.merged || nh < c.tables[heads].merged || np < c.tables[portraits].merged) return Refusal::table_short;
    if (r.row >= n || r.base >= n || r.donor >= n) return Refusal::row_missing;
    if (r.cells.size() != a.columns.size()) return Refusal::row_cell_mismatch;
    if (r.combined_body()) return validate_combined_body(c, r, res);
    const auto* garment = c.clothing_for(r.row);
    if (garment) {
        if (!garment->valid() || garment->sex != r.sex) return Refusal::clothing_mismatch;
        for (const auto* model : {&garment->clothing, &garment->underwear})
            if (!model->absent()) {
                const auto* mdl = c.asset(model->ref, "mdl");
                const auto* mdx = c.asset(model->ref, "mdx");
                if (!mdl || !mdx || mdl->sha256 != model->mdl || mdx->sha256 != model->mdx ||
                    !res.exists(model->ref, restype_mdl) || !res.exists(model->ref, restype_mdx))
                    return Refusal::asset_missing;
            }
    }
    std::string now, base, donor;
    std::vector<const Binding*> used;
    for (size_t i = 0; i < a.columns.size(); ++i) {
        const std::string& col = a.columns[i];
        if (!res.cell(appearance, r.row, col, now) || !res.cell(appearance, r.base, col, base))
            return Refusal::column_missing;
        if (now != r.cells[i]) return Refusal::row_cell_mismatch;
        if (col == "label") {
            if (now.compare(0, strlen(label_prefix), label_prefix)) return Refusal::label_namespace;
            continue;
        }
        const bool clothing = clothing_column(col);
        if (clothing && !res.cell(appearance, r.donor, col, donor)) return Refusal::column_missing;
        const std::string& native = clothing ? donor : base;
        if (head_column(col)) {
            if (r.headmode) {
                if (now != std::to_string(r.head)) return Refusal::head_mismatch;
            } else if (now != base)
                return Refusal::head_mismatch;
            continue;
        }
        if (kja_fp6b::allows(r.row, r.sex, col, native, now)) {
            if (col.size() == 6 && col.compare(0, 5, "model") == 0) {
                if (!c.model_asset(now) || !res.exists(now, restype_mdl) || !res.exists(now, restype_mdx))
                    return Refusal::asset_missing;
            } else if (!now.empty() && (!c.texture_asset(now + "01") || !texture_exists(res, now + "01")))
                return Refusal::asset_missing;
            continue;
        }
        if (garment) {
            const bool body_b = col == "modelb" || col == "texb" || col == "texbevil";
            const bool body_a = !garment->underwear.absent() && (col == "modela" || col == "texa" || col == "texaevil");
            if (body_b || body_a) {
                const auto& model = body_b ? garment->clothing : garment->underwear;
                if (col == "texb" && garment->skin_atlas(now)) {
                    if (!c.texture_asset(now + "01") || !texture_exists(res, now + "01")) return Refusal::asset_missing;
                    continue;
                }
                if (now != (col[0] == 'm' ? model.ref : std::string())) return Refusal::clothing_mismatch;
                continue;
            }
        }
        if (col.size() == 6 && col.compare(0, 5, "model") == 0 && now != native &&
            kja_c4::trandoshan_body(r.row, r.sex, native, now)) {
            if (!c.model_asset(now) || !res.exists(now, restype_mdl) || !res.exists(now, restype_mdx))
                return Refusal::asset_missing;
            continue;
        }
        if (texture_column(col) && now != native && kja_c4::trandoshan_skin(r.row, r.sex, col, native, now)) {
            if (!c.texture_asset(now + "01") || !texture_exists(res, now + "01")) return Refusal::asset_missing;
            continue;
        }
        if (texture_column(col) && now != native) {
            const Binding* b = c.binding_by_prefix(now);
            if (!b || b->prefix != now || b->palette != r.palette || r.palette == "native" ||
                !same_ci(b->source, native))
                return Refusal::texture_unbound;
            const int mc = a.column(model_for(col));
            if (mc < 0) return Refusal::texture_unbound;
            if (!same_ci(b->model, r.cells[size_t(mc)]))
                return Refusal::texture_unbound; // model cells themselves are checked native
            used.push_back(b);
            continue;
        }
        if (now != native)
            return clothing ? Refusal::clothing_mismatch
                            : (underwear_column(col) ? Refusal::underwear_changed : Refusal::base_cell_changed);
    }
    if (!res.cell(appearance, r.base, "modeltype", base) || base != "B" ||
        !res.cell(appearance, r.donor, "modeltype", donor) || donor != "B")
        return Refusal::modeltype;
    if (!res.cell(appearance, r.row, "modelb", now) || now.empty()) return Refusal::empty_clothing;
    const Refusal h = validate_head(c, r, res);
    if (h != Refusal::none) return h;
    const Refusal p = validate_portrait(c, r, res);
    if (p != Refusal::none) return p;
    for (const Binding* b : used)
        for (const auto& v : b->variations)
            if (!texture_exists(res, b->prefix + v)) return Refusal::asset_missing;
    return Refusal::none;
}

// appearance descriptor
// CSWCCreature+0x224 -> 60-byte descriptor (0x0F dwords copied by 00918420 and 00906570). [0x00] body letter (0->A,
// 2->B.
// 0085E320), [0x01] texture variation, [0x14] dword "use the equipped body letter" (0 = ModelA/TexA underwear), [0x18] word
// appearance.2da row, [0x34] head byte (0xFF = NORMALHEAD/BACKUPHEAD of the row; 0085A9E0/0085D430). The template is
// always the session's ORIGINAL descriptor, so leaving a headmode-1 choice gets the original head byte back.
using Descriptor = std::array<uint8_t, 60>;
namespace field {
constexpr unsigned body_letter = 0x00, variation = 0x01, has_body = 0x14, row = 0x18, head = 0x34;
}
inline uint16_t row_of(const Descriptor& d) {
    uint16_t v;
    memcpy(&v, d.data() + field::row, 2);
    return v;
}
inline uint32_t has_body(const Descriptor& d) {
    uint32_t v;
    memcpy(&v, d.data() + field::has_body, 4);
    return v;
}
// The clothed body letter B (BodyVarB) only in body framing (Skin/Outfit); head framing keeps the original descriptor's
// letter and has_body, like the native RefreshPortraitPreview.
inline Descriptor preview_descriptor(const Descriptor& original, uint16_t row, bool own_head, bool body) {
    Descriptor d = original;
    if (body) {
        d[field::body_letter] = 2;
        const uint32_t one = 1;
        memcpy(d.data() + field::has_body, &one, 4);
    }
    memcpy(d.data() + field::row, &row, 2);
    if (own_head) d[field::head] = 0xff;
    return d;
}
inline Descriptor commit_descriptor(const Descriptor& original, uint16_t row, bool own_head) {
    Descriptor d = original;
    memcpy(d.data() + field::row, &row, 2);
    if (own_head) d[field::head] = 0xff;
    return d;
}

// Native GetModel(id,0) never forces a pending appearance. Type F removes FE in RebuildHeadAppearance; admit absence
// only for the current validated recipe. Name agreement rejects a stale prior FF. It is not loaded-byte provenance.
inline bool preview_models_ready(const Catalog& c, const Descriptor& current, bool body_ready, bool head_present,
                                 bool head_ready, const std::string& body_name, bool combined_validated) {
    const Recipe* r = c.by_row(row_of(current));
    if (!r || !r->combined_body()) return body_ready && head_ready;
    const int race = c.app().column("race");
    return combined_validated && current[field::head] == 0xff && body_ready && !head_present && race >= 0 &&
           size_t(race) < r->cells.size() && same_ci(body_name, r->cells[size_t(race)]);
}
inline bool hair_row_admitted(const Catalog& c, const Recipe& r, const kja_cghair::Table* table) {
    if (!kja_ccui02::creator_route(r.row)) return false;
    if (r.combined_body()) {
        const auto* spec = kja_wholebody::find(r.row);
        if (!spec || r.choice[head] != spec->head_choice || r.choice[hair] || r.choice[eyes] || r.choice[markings] ||
            r.choice[outfit])
            return false;
    }
    if (const auto* b = kja_c4::binding(r.row))
        return kja_c4::runtime_available && b->ready && kja_c4::catalog_matches(c.digest);
    const auto value = r.choice[hair];
    if (value >= c.axes[hair].keys.size()) return false;
    const auto& key = c.axes[hair].keys[value];
    const bool legacy = key == "native"; // Nondefault bald/shaved also require exact released binding.
    if (!table || table->catalog() != c.digest) return legacy;
    return table->manages(r.row) ? table->allowed(r.row) : legacy;
}
// session
struct Identity {
    uintptr_t panel = 0, creature = 0, stats = 0, descriptor = 0, portraits = 0, appearances = 0;
    uint64_t generation = 0;
    uint32_t actor = 0;
    int count = 0, sex = -1;
    bool same(const Identity& b) const {
        return panel && panel == b.panel && creature == b.creature && stats == b.stats && descriptor == b.descriptor &&
               portraits == b.portraits && appearances == b.appearances && generation == b.generation &&
               actor == b.actor && count == b.count && sex == b.sex;
    }
};
// portrait = native list entry at index; portrait_id = stats+0x124 (what the save exports as PortraitId).
struct NativeState {
    Identity identity;
    int index = 0, portrait = 0, base = 0;
    uint16_t appearance = 0, portrait_id = 0;
    Descriptor descriptor{};
};
enum class Phase : int { idle, previewing, committed, cancelled, abandoned };
enum class Verdict : int {
    pass,
    handled,
    refused
}; // pass: caller runs the native handler; handled: done; refused: swallow
enum class HumanPortraitStep { existing, previewed, wrap_native, refused };

inline bool stock_human_head(const Choice& choice) {
    return choice[species] == 0 && choice[headsrc] == 0 && choice[head] == 0;
}
inline std::vector<Choice> human_portrait_context(std::vector<Choice> choices, int retail_set) {
    choices.erase(std::remove_if(choices.begin(), choices.end(),
                                 [=](const Choice& choice) {
                                     const bool retail =
                                         choice[species] == 0 && choice[headsrc] == retail_set && choice[head] != 0;
                                     return !retail && !stock_human_head(choice);
                                 }),
                  choices.end());
    return choices;
}

// Portrait to show/export for a choice in a native context: the recipe's own portrait, else the native list entry.
inline int wanted_portrait(const Recipe* r, int native_portrait) {
    return r && r->own_portrait() ? r->portrait_id : native_portrait;
}

// IO contract (native: chargen_native_CHARGEN05_v002.h; offline: tests_CHARGEN05_v002.cpp): const Catalog& catalog;
// bool snapshot(NativeState&) [re-resolves every pointer]; Refusal validate(const Recipe&); bool apply(const
// Descriptor&) [UpdateAppearance body+head]; bool models_present; bool write_appearance(uint16_t); bool
// set_portrait(uint16_t) [creature vt+0xF4 SetPortraitId + LBL_PORTRAIT image]; bool native_accept(uint16_t
// row,uint16_t portrait) [list entries -> row/portrait, native accept, entries restored]; bool native_cancel [native
// cancel ran]; void framing(bool body); void status(const Choice&,const Recipe*,Refusal,Phase) [the session's
// focus/live members are current when it runs].
struct ChoiceFaultBudget {
    unsigned count = 0;
    static constexpr unsigned limit = 3;
    bool record() {
        if (count < limit) ++count;
        return count >= limit;
    }
};
// Only a native adapter that verified a complete transactional rollback may turn an apply failure into a skippable
// recipe. Older/pure IOs remain fail-stop.
template <class IO>
inline auto choice_failure_recovered(IO& io, int) -> decltype(io.choice_failure_recovered(), bool()) {
    return io.choice_failure_recovered();
}
template <class IO> inline bool choice_failure_recovered(IO&, long) {
    return false;
}
struct Session {
    Choice last_good_selection{};
    bool last_good_body = false, last_good_valid = false;
    int last_good_focus = species;
    NativeState original{};
    Choice selection{}, original_selection{};
    Phase phase = Phase::idle;
    uint16_t original_portrait_id = 0;
    int last_index = -1, applied_row = -1, applied_portrait = -1;
    bool dirty = true, preview_ok = false;
    bool recovered_apply_failure = false;
    Refusal refusal = Refusal::none;
    uint32_t profile = 0;
    std::set<int> invalid; // recipe rows refused this session (skipped)
    // Body = full-body framing (Skin/Outfit) instead of the vanilla head camera; live[k] = axis k offers more than one
    // value in the current context (arrows enabled).
    int focus = species;
    bool body = false;
    std::array<bool, axis_count> live{};
    // Species share opaque Head/Hair value IDs (e.g. c4_01); never carry an alien's values back into a previously
    // selected Human recipe. Session lifetime and native portrait index bound this memory.
    std::map<unsigned, Choice> species_choices;
    // Optional non-row providers; disconnected = exact CHARGEN05 behavior.
    kja_chargen_choices::ExtraAxisHost* extra_host = nullptr;
    kja_chargen_choices::ChoiceHandoff* choice_handoff = nullptr;
    uint64_t choices_epoch = 0;
    kja_chargen_lifecycle::Lifecycle* lifecycle = nullptr;
    std::shared_ptr<const kja_cghair::Table> hair_table;
    const CreatorAllowlist* creator_allowlist = nullptr;
    std::array<bool, 2> hair_visible{}, hair_live{};
    bool hair_allowed(const Catalog& catalog, int row) const {
        const auto* r = catalog.by_row(row);
        return r && (!creator_allowlist || creator_allowlist->allows(*r)) && catalog.creator_offered(r->choice) &&
               hair_row_admitted(catalog, *r, hair_table.get());
    }
    bool creator_group_restricted(int species_value, int sex) const {
        return creator_allowlist && creator_allowlist->restricts(species_value, sex);
    }
    static kja_chargen_lifecycle::Binding binding(const NativeState& n) {
        return {{n.identity.creature, n.identity.stats, n.identity.descriptor, n.identity.actor},
                n.appearance,
                n.portrait_id};
    }
    void bind_lifecycle(kja_chargen_lifecycle::Lifecycle& l) { lifecycle = &l; }
    void before_rebuild() {
        if (lifecycle) lifecycle->before_rebuild({selection, choices_epoch, applied_row, focus, body});
    }
    template <class IO> bool apply(IO& io, const Descriptor& d) {
        before_rebuild();
        return io.apply(d);
    }
    template <class IO> bool set_portrait(IO& io, uint16_t p) {
        before_rebuild();
        return io.set_portrait(p);
    }
    template <class IO> void restored(IO& io, const char* reason) {
        if (!lifecycle) return;
        NativeState n;
        if (io.snapshot(n) && original.identity.same(n.identity))
            lifecycle->portrait_restore(binding(n), reason);
        else
            lifecycle->invalidate("creature_mismatch");
    }

    void bind_extras(kja_chargen_choices::ExtraAxisHost& h, kja_chargen_choices::ChoiceHandoff& c) {
        extra_host = &h;
        choice_handoff = &c;
    }
    void end_extras(bool invalidate) {
        if (extra_host) extra_host->end();
        if (invalidate) {
            if (lifecycle)
                lifecycle->invalidate("session_drop");
            else if (choice_handoff)
                choice_handoff->invalidate();
        }
    }
    void clear() {
        auto h = extra_host;
        auto c = choice_handoff;
        auto l = lifecycle;
        auto hair = hair_table;
        const auto* allowlist = creator_allowlist;
        if (h) h->end();
        *this = Session{};
        extra_host = h;
        choice_handoff = c;
        lifecycle = l;
        hair_table = std::move(hair);
        creator_allowlist = allowlist;
    }
    bool value_live(int a) const {
        if (kja_cghair::alias(a)) return hair_live[size_t(a - kja_cghair::style_focus)];
        return a >= 0 && a < axis_count ? live[size_t(a)] : (extra_host && extra_host->live(a));
    }
    bool focus_available(int a) const {
        if (kja_cghair::alias(a)) return hair_visible[size_t(a - kja_cghair::style_focus)];
        return a >= axis_count ? extra_host && extra_host->visible(a) : value_live(a);
    }
    void extra_preview() {
        if (extra_host) extra_host->preview({selection, choices_epoch, applied_row, focus, body});
    }
    static bool body_axis(int k) { return k == skin || k == outfit; }
    template <class IO> kja_cghair::Domain hair_domain(IO& io, const NativeState& n) const {
        if (const auto* selected = io.catalog().find(n.portrait, n.base, selection))
            if (selected->combined_body()) return {};
        if (!hair_table || !hair_table->sealed() || hair_table->catalog() != io.catalog().digest) return {};
        std::vector<int> rows;
        for (const auto& r : io.catalog().rows)
            if (!invalid.count(r.row) && hair_allowed(io.catalog(), r.row) &&
                io.catalog().domain_has(r, n.portrait, n.base))
                rows.push_back(r.row);
        const std::set<int> reachable(rows.begin(), rows.end());
        kja_cghair::Context ctx;
        ctx.epoch = choices_epoch ? choices_epoch : original.identity.generation;
        ctx.revision = 1;
        ctx.catalog_sha256 = io.catalog().digest;
        bool found = false;
        for (const auto& b : hair_table->bindings())
            if (hair_allowed(io.catalog(), b.row) && reachable.count(b.row) && b.fit.sex == n.identity.sex &&
                kja_cghair::same_other_axes(b.choice, selection)) {
                if (found && !kja_cghair::fit_domain(ctx.fit, ctx.integrated_family, b.fit, b.integrated_family))
                    return {};
                ctx.fit = b.fit;
                ctx.integrated_family = b.integrated_family;
                found = true;
            }
        return found ? kja_cghair::Domain(hair_table, ctx, selection, rows, false) : kja_cghair::Domain{};
    }
    // Existing native/bald/shav rows remain selectable through Hair style. These restore their own native recipe; they
    // do not assert a scalp fit, manufacture an attachment, or reinterpret an opaque colour key.
    template <class IO> std::vector<Choice> legacy_hair(IO& io, const NativeState& n) const {
        std::vector<Choice> out;
        const auto& keys = io.catalog().axes[hair].keys;
        for (const auto& c : available(io, n))
            if (kja_cghair::same_other_axes(c, selection) && c[hair] < keys.size()) {
                const auto& key = keys[c[hair]];
                if (key != "native" && key != "bald" && key != "shav") continue;
                if (std::find(out.begin(), out.end(), c) == out.end()) out.push_back(c);
            }
        std::sort(out.begin(), out.end(), [](const Choice& a, const Choice& b) { return a[hair] < b[hair]; });
        return out;
    }
    template <class IO>
    bool style_step(IO& io, const NativeState& n, const kja_cghair::Domain& domain, int dir, Choice& out) const {
        if (dir != 1 && dir != -1) return false;
        const auto legacy = legacy_hair(io, n);
        const auto styles = domain.styles();
        const int count = int(legacy.size() + styles.size());
        if (count < 2) return false;
        int at = -1;
        for (size_t i = 0; i < legacy.size(); ++i)
            if (legacy[i] == selection) at = int(i);
        const auto current = domain.style_key();
        for (size_t i = 0; i < styles.size(); ++i)
            if (styles[i] == current) at = int(legacy.size() + i);
        if (at < 0) at = dir > 0 ? -1 : 0;
        const int next = (at + dir + count) % count;
        if (next < int(legacy.size())) {
            out = legacy[size_t(next)];
            return out != selection;
        }
        kja_cghair::Selection selected;
        if (!domain.choose_style(styles[size_t(next - int(legacy.size()))], selected) ||
            !domain.revalidate(domain.context(), selected))
            return false;
        out = selected.choice;
        return out != selection;
    }
    template <class IO> void refresh_live(IO& io, const NativeState& n) {
        live = live_axes(available(io, n), selection);
        if (const auto* selected = io.catalog().find(n.portrait, n.base, selection))
            if (selected->combined_body()) {
                live[headsrc] = live[head] = live[hair] = live[eyes] = live[markings] = live[outfit] = false;
            }
        const auto domain = hair_domain(io, n);
        for (int a = 0; a < 2; ++a) {
            hair_visible[size_t(a)] = domain.visible(kja_cghair::style_focus + a);
            hair_live[size_t(a)] = domain.live(kja_cghair::style_focus + a);
        }
        if (hair_visible[0]) hair_live[0] = domain.styles().size() + legacy_hair(io, n).size() > 1;
        if (extra_host) extra_host->sync(selection);
        if (focus == hair && (hair_visible[0] || hair_visible[1]))
            focus = hair_visible[0] ? kja_cghair::style_focus : kja_cghair::colour_focus;
        if (kja_cghair::alias(focus)) {
            if (!focus_available(focus)) focus = species;
        } else if (focus >= axis_count && (!extra_host || !extra_host->visible(focus)))
            focus = species;
    }
    // Row axes (catalog order) that are live now, the focus first when live; the option row cycles through them.
    template <class IO> std::vector<int> live_rows(IO& io) const {
        std::vector<int> v;
        for (int a = 0; a < axis_count; ++a)
            if (io.catalog().axes[a].row) {
                if (a == hair && (hair_visible[0] || hair_visible[1])) {
                    for (int x = 0; x < 2; ++x)
                        if (hair_visible[size_t(x)]) v.push_back(kja_cghair::style_focus + x);
                } else if (live[size_t(a)])
                    v.push_back(a);
            }
        if (extra_host) {
            const auto extra = extra_host->axes();
            v.insert(v.end(), extra.begin(), extra.end());
        }
        return v;
    }
    // The option row has somewhere to go: a live row axis other than the focus.
    template <class IO> bool focus_live(IO& io) const {
        for (int a : live_rows(io))
            if (a != focus) return true;
        return false;
    }

    template <class IO> std::vector<Choice> available(IO& io, const NativeState& n) const {
        std::vector<Choice> v{Choice{}};
        for (const auto& r : io.catalog().rows)
            if (!invalid.count(r.row) && hair_allowed(io.catalog(), r.row) &&
                io.catalog().domain_has(r, n.portrait, n.base))
                v.push_back(r.choice);
        return v;
    }
    // restore_portrait: stats+0x124 when the panel opened. The constructor hook maps an appended (unlisted) recipe
    // portrait to the recipe's native_portrait before LoadPortraitChoices runs, so the native list selects it and the
    // native cancel can find it; the caller passes the recipe portrait here so cancel/abandon put it back.
    template <class IO> bool begin(IO& io, int restore_portrait = -1) {
        clear();
        if (choice_handoff && !lifecycle) choice_handoff->invalidate();
        NativeState n;
        if (!io.snapshot(n)) {
            if (lifecycle) lifecycle->invalidate("portrait_snapshot");
            return false;
        }
        Choice s{};
        uint16_t restore = uint16_t(restore_portrait >= 0 ? restore_portrait : n.portrait_id);
        if (const Recipe* r = io.catalog().by_row(n.appearance)) {
            if (!io.catalog().domain_has(*r, n.portrait, n.base)) {
                refusal = Refusal::domain;
                if (lifecycle) lifecycle->invalidate("portrait_domain");
                return false;
            }
            s = r->choice;
            if (restore_portrait < 0 && r->own_portrait() && n.portrait_id == r->native_portrait)
                restore = uint16_t(r->portrait_id);
        }
        original = n;
        original_portrait_id = restore;
        selection = original_selection = s;
        phase = Phase::previewing;
        dirty = true;
        last_index = n.index;
        if (creator_allowlist) {
            const auto* r = io.catalog().by_row(n.appearance);
            if (r && !creator_allowlist->allows(*r)) selection = nearest(available(io, n), s, n.identity.sex);
        }
        applied_row = -1;
        applied_portrait = -1;
        body = false;
        focus = species;
        for (int a = 0; a < axis_count; ++a)
            if (io.catalog().axes[a].row) {
                focus = a;
                break;
            }
        if (extra_host && choice_handoff) {
            auto opened = binding(n);
            opened.portrait = restore;
            choices_epoch = lifecycle ? lifecycle->portrait_begin(opened) : choice_handoff->begin();
            if (!extra_host->begin(choices_epoch, selection)) {
                end_extras(true);
                phase = Phase::abandoned;
                return false;
            }
        }
        if (lifecycle && extra_host) lifecycle->restore_provider_values(*extra_host, selection);
        refresh_live(io, n);
        return true;
    }
    template <class IO> bool current(IO& io, NativeState& n) {
        return phase == Phase::previewing && io.snapshot(n) && original.identity.same(n.identity);
    }
    template <class IO> bool preview_refused(IO& io, const Recipe* r, const char* stage) {
        preview_refusal_event(io, selection, r, refusal, stage, 0);
        return false;
    }
    template <class IO> bool preview(IO& io) {
        NativeState n;
        if (!current(io, n)) {
            refusal = Refusal::identity;
            return preview_refused(io, nullptr, "snapshot");
        }
        if (last_index != n.index) {
            last_index = n.index;
            dirty = true;
            species_choices.clear();
            body = body_axis(focus) || (extra_host && extra_host->body(focus));
        } // a native portrait step retains the selected Outfit/Skin view
        if (!dirty) {
            if (!preview_ok)
                preview_refusal_event(io, selection, io.catalog().find(n.portrait, n.base, selection), refusal,
                                      "cached", 0);
            return preview_ok;
        }
        dirty = false;
        preview_ok = false;
        recovered_apply_failure = false;
        const Recipe* r = nullptr;
        if (!native_choice(selection)) {
            r = io.catalog().find(n.portrait, n.base, selection);
            if (!r) {
                refusal = Refusal::no_recipe;
                refresh_live(io, n);
                io.status(selection, nullptr, refusal, phase);
                return preview_refused(io, nullptr, "recipe");
            }
            if (!hair_allowed(io.catalog(), r->row)) {
                refusal = Refusal::domain;
                refresh_live(io, n);
                io.status(selection, r, refusal, phase);
                return preview_refused(io, r, "availability");
            }
            const Refusal v = io.validate(*r);
            if (v != Refusal::none) {
                refusal = v;
                invalid.insert(r->row);
                refresh_live(io, n);
                io.status(selection, r, refusal, phase);
                return preview_refused(io, r, "validate");
            }
        }
        const uint16_t row = uint16_t(r ? r->row : n.base);
        const Descriptor before = n.descriptor;
        if (r && r->combined_body()) body = true;
        if (!apply(io, preview_descriptor(original.descriptor, row, r && r->own_head(), body))) {
            recovered_apply_failure = choice_failure_recovered(io, 0);
            if (!recovered_apply_failure) apply(io, before);
            refusal = Refusal::apply_failed;
            return preview_refused(io, r, "apply");
        }
        const int want = wanted_portrait(r, n.portrait);
        if (want != int(n.portrait_id) && !set_portrait(io, uint16_t(want))) {
            apply(io, before);
            refusal = Refusal::apply_failed;
            return preview_refused(io, r, "portrait");
        }
        NativeState after;
        if (!io.snapshot(after) || !original.identity.same(after.identity)) {
            refusal = Refusal::identity;
            return preview_refused(io, r, "readback");
        }
        if (!io.models_present()) {
            apply(io, before);
            refusal = Refusal::models_missing;
            refresh_live(io, n);
            io.status(selection, r, refusal, phase);
            return preview_refused(io, r, "models");
        }
        applied_row = row;
        applied_portrait = want;
        preview_ok = true;
        refusal = Refusal::none;
        species_choices[selection[species]] = selection;
        io.framing(body);
        refresh_live(io, n);
        extra_preview();
        io.status(selection, r, Refusal::none, phase);
        last_good_selection = selection;
        last_good_body = body;
        last_good_focus = focus;
        last_good_valid = true;
        return true;
    }
    // The camera follows the focus (Skin/Outfit = full body, any other axis = the vanilla head camera); the choice
    // itself does not change.
    template <class IO> bool focus_step(IO& io, int dir) {
        if (phase != Phase::previewing || (dir != 1 && dir != -1)) return false;
        std::vector<int> rows;
        for (int a = 0; a < axis_count; ++a)
            if (io.catalog().axes[a].row) {
                if (a == hair && (hair_visible[0] || hair_visible[1])) {
                    for (int x = 0; x < 2; ++x)
                        if (hair_visible[size_t(x)]) rows.push_back(kja_cghair::style_focus + x);
                } else
                    rows.push_back(a);
            }
        if (extra_host) {
            const auto extra = extra_host->axes();
            rows.insert(rows.end(), extra.begin(), extra.end());
        }
        const int n = int(rows.size());
        if (n < 2) return false;
        int i = int(std::find(rows.begin(), rows.end(), focus) - rows.begin());
        if (i >= n) i = 0;
        for (int tries = 0; tries < n - 1; ++tries) {
            i = ((i + dir) % n + n) % n;
            if (focus_available(rows[size_t(i)])) {
                focus = rows[size_t(i)];
                const bool want = body_axis(focus) || (extra_host && extra_host->body(focus));
                if (want != body) {
                    body = want;
                    dirty = true;
                } else {
                    NativeState s;
                    if (current(io, s)) {
                        refresh_live(io, s);
                        io.status(selection,
                                  native_choice(selection) ? nullptr : io.catalog().find(s.portrait, s.base, selection),
                                  refusal, phase);
                    }
                }
                const bool rebuild = dirty;
                if (preview(io) && !rebuild) extra_preview();
                return true;
            }
        }
        return false;
    }
    // Per-frame entry. A native portrait change can leave the selection without a recipe in the new context; it moves
    // to the nearest available choice (keeping species, head source, skin, outfit where offered) and to native only as
    // a last resort.
    template <class IO> bool update(IO& io) {
        if (preview(io)) return true;
        if (phase != Phase::previewing || native_choice(selection) || !recipe_refusal(refusal)) return false;
        NativeState n;
        if (!current(io, n)) return false;
        for (int tries = 0; tries < 16 && !native_choice(selection); ++tries) {
            selection = nearest(available(io, n), selection, n.identity.sex);
            dirty = true;
            if (preview(io)) return true;
            if (!recipe_refusal(refusal)) return false;
        }
        if (!native_choice(selection)) {
            selection = Choice{};
            dirty = true;
        }
        return preview(io);
    }
    // Choose a head/source/hair tuple uniformly. Extra costumes or colours for one head do not give it more chances.
    // Reuse the nearest cosmetics.
    template <class IO, class Generator> bool randomize(IO& io, Generator& generator) {
        NativeState n;
        if (!current(io, n) || !creator_group_restricted(selection[species], n.identity.sex)) return false;
        std::map<std::array<uint8_t, 3>, Choice> candidates;
        for (const auto& choice : available(io, n)) {
            if (choice[species] != selection[species]) continue;
            const auto key = std::array<uint8_t, 3>{choice[headsrc], choice[head], choice[hair]};
            const auto result = candidates.emplace(key, choice);
            if (!result.second) {
                Choice& best = result.first->second;
                const int score = keep_score(choice, selection, -1), best_score = keep_score(best, selection, -1);
                if (score > best_score || (score == best_score && choice < best)) best = choice;
            }
        }
        if (candidates.empty()) return false;
        std::uniform_int_distribution<size_t> pick(0, candidates.size() - 1);
        auto it = candidates.begin();
        for (size_t offset = pick(generator); offset; --offset) ++it;
        if (it->second == selection) return false;
        const Choice old = selection;
        const bool old_body = body;
        selection = it->second;
        body = false;
        dirty = true;
        if (preview(io)) return true;
        const Refusal why = refusal;
        selection = old;
        body = old_body;
        dirty = true;
        preview(io);
        refusal = why;
        return false;
    }
    // One arrow click on axis k (dir -1 left, +1 right). Refused recipes are remembered and skipped (the next available
    // value is tried); a native failure restores the previous choice. Returns true when the preview changed.
    template <class IO> bool cycle(IO& io, int k, int dir, int retail_set = -1) {
        NativeState n;
        if (k < 0 || (dir != 1 && dir != -1) || !current(io, n)) return false;
        if (const auto* selected = io.catalog().find(n.portrait, n.base, selection))
            if (selected->combined_body() && (k == headsrc || k == head || k == hair || k == eyes || k == markings ||
                                              k == outfit || kja_cghair::alias(k)))
                return false;
        if (kja_cghair::alias(k)) {
            const auto domain = hair_domain(io, n);
            kja_cghair::Selection next;
            Choice chosen{};
            if (k == kja_cghair::style_focus) {
                if (!domain.visible(k) || !style_step(io, n, domain, dir, chosen)) return false;
            } else {
                if (!domain.step(k, dir, next) || !domain.revalidate(domain.context(), next)) return false;
                chosen = next.choice;
            }
            const Choice old = selection;
            const bool old_body = body;
            selection = chosen;
            body = false;
            dirty = true;
            if (preview(io)) return true;
            const Refusal why = refusal;
            selection = old;
            body = old_body;
            dirty = true;
            preview(io);
            refusal = why;
            return false;
        }
        if (k >= axis_count) {
            if (!extra_host || !extra_host->step(k, dir, selection)) return false;
            // Non-row values never rebuild the appearance or change its descriptor.
            refresh_live(io, n);
            extra_preview();
            io.status(selection, native_choice(selection) ? nullptr : io.catalog().find(n.portrait, n.base, selection),
                      refusal, phase);
            return true;
        }
        // probe = the old choice with axis k at the value being tried, so every candidate is scored against the OLD
        // choice (a refused candidate never drags its other axes along) and the cursor still advances along axis k.
        const Choice old = selection;
        const bool old_body = body;
        Choice probe = old;
        Refusal why = Refusal::none;
        bool moved = false;
        const auto context_for = [&](const Choice& current) {
            auto choices = available(io, n);
            if (retail_set > 0) return human_portrait_context(std::move(choices), retail_set);
            return context_of(choices, current, k);
        };
        body = body_axis(
            k); // Skin/Outfit changes are judged on the full body, every other axis on the vanilla head camera
        for (size_t attempt = 0; attempt < io.catalog().rows.size() + 2; ++attempt) {
            Choice next{};
            if (!step_in_context(context_for(probe), probe, k, dir, next, n.identity.sex) || next == old) break;
            if (k == species) {
                const auto saved = species_choices.find(next[species]);
                if (saved != species_choices.end()) {
                    Choice recalled{};
                    if (best_with(available(io, n), saved->second, species, next[species], recalled, n.identity.sex))
                        next = recalled;
                }
            }
            for (size_t same = 0; same < io.catalog().rows.size() + 1;
                 ++same) { // other recipes with the same value of axis k
                selection = next;
                dirty = true;
                moved = true;
                if (preview(io)) return true;
                why = refusal;
                const bool recovered = why == Refusal::apply_failed && recovered_apply_failure;
                const Recipe* failed = recovered ? io.catalog().find(n.portrait, n.base, next) : nullptr;
                if (failed) invalid.insert(failed->row); // do not retry this failed row this session
                if (!recipe_refusal(why) && !failed) {
                    selection = old;
                    body = old_body;
                    dirty = true;
                    preview(io);
                    refusal = why;
                    return false;
                }
                const auto candidates = context_for(old);
                std::vector<Choice> different_models;
                if (failed) {
                    const auto* bad = kja_c4::binding(failed->row);
                    for (const auto& candidate : candidates) {
                        if (candidate[size_t(k)] != next[size_t(k)]) continue;
                        const auto* recipe = io.catalog().find(n.portrait, n.base, candidate);
                        if (!recipe) continue;
                        const auto* alternate = kja_c4::binding(recipe->row);
                        const bool same_model = bad && alternate ? !strcmp(bad->model, alternate->model)
                                                                 : !bad && !alternate && failed->head == recipe->head;
                        if (!same_model) different_models.push_back(candidate);
                    }
                }
                // First try a different construction within the SAME axis value (e.g. another Zabrak head), then the
                // remaining recipes. Never change an axis above k or continue after an unverified rollback.
                Choice again{};
                if (!best_with(different_models, old, k, next[size_t(k)], again, n.identity.sex) &&
                    !best_with(candidates, old, k, next[size_t(k)], again, n.identity.sex))
                    break;
                if (again == next) break;
                next = again;
            }
            probe = old;
            probe[size_t(k)] = next[size_t(k)];
        }
        if (!moved) {
            body = old_body;
            return false;
        } // a single available value: nothing to rebuild
        selection = old;
        body = old_body;
        dirty = true;
        preview(io);
        if (why != Refusal::none) refusal = why;
        return false;
    }
    int k1_human_headset(const Catalog& catalog, bool k1_campaign) const {
        if (!k1_campaign || !catalog.k1_heads_ready || selection[species] != 0 ||
            catalog.value_of(species, "human") != 0)
            return -1;
        return catalog.value_of(headsrc, "k1retail");
    }
    template <class IO> HumanPortraitStep cycle_human_portrait(IO& io, bool k1_campaign, int dir) {
        const int retail_set = k1_human_headset(io.catalog(), k1_campaign);
        if (retail_set <= 0 || (dir != 1 && dir != -1)) return HumanPortraitStep::existing;
        const bool from_stock = stock_human_head(selection);
        if (!from_stock && selection[headsrc] != retail_set) return HumanPortraitStep::existing;
        NativeState n;
        if (!current(io, n)) return HumanPortraitStep::existing;
        // The native list index stays put while a K1 recipe is displayed. Put the K1 run at the wrap point, then
        // restore a stock recipe before passing a wrap to the host.
        const bool wrap = dir > 0 ? n.index == n.identity.count - 1 : n.index == 0;
        if (from_stock && (!wrap || !live[headsrc])) return HumanPortraitStep::existing;
        if (!cycle(io, head, dir, retail_set))
            return from_stock && preview_ok ? HumanPortraitStep::existing : HumanPortraitStep::refused;
        return stock_human_head(selection) && wrap ? HumanPortraitStep::wrap_native : HumanPortraitStep::previewed;
    }
    // Re-resolve identity before restoring; never write through a stale creature/panel.
    template <class IO> bool recover_choice(IO& io) {
        NativeState n;
        if (!last_good_valid || !current(io, n)) return false;
        selection = last_good_selection;
        body = last_good_body;
        focus = last_good_focus;
        dirty = true;
        return preview(io);
    }
    // The native portrait arrows act as the Head axis when the choice does not use the portrait's own KOTOR head.
    bool arrows_drive_head() const {
        return phase == Phase::previewing && (selection[species] || selection[headsrc] || selection[head]);
    }

    // Full-tuple restore: original descriptor through a body+head rebuild, original Appearance_Type, original portrait
    // id (through the native SetPortraitId), original selection.
    template <class IO> bool restore_original(IO& io) {
        bool ok = apply(io, original.descriptor);
        before_rebuild();
        ok = io.write_appearance(original.appearance) && ok;
        NativeState n;
        if (io.snapshot(n) && n.portrait_id != original_portrait_id) ok = set_portrait(io, original_portrait_id) && ok;
        selection = original_selection;
        applied_row = -1;
        applied_portrait = -1;
        preview_ok = false;
        return ok;
    }
    // Fault/failure exit: restore only while every pointer is still the same object set; never write through new ones.
    template <class IO> void abandon(IO& io) {
        NativeState n;
        bool ok = false;
        if (phase == Phase::previewing && io.snapshot(n) && original.identity.same(n.identity))
            ok = restore_original(io);
        phase = Phase::abandoned;
        end_extras(!lifecycle);
        if (ok)
            restored(io, "portrait_abandon");
        else if (lifecycle)
            lifecycle->invalidate("abandon");
    }

    // Native cancel is head-only. Restore the full original tuple before it can change controller class, then reassert
    // it after native list/index updates.
    template <class IO> Verdict cancel(IO& io) {
        if (phase != Phase::previewing) return Verdict::pass;
        end_extras(!lifecycle);
        NativeState n;
        if (!io.snapshot(n) || !original.identity.same(n.identity)) {
            phase = Phase::abandoned;
            if (lifecycle) lifecycle->invalidate("creature_mismatch");
            return Verdict::pass;
        }
        // Rebuild BOTH parts before native Cancel's head-only refresh. A B head load on an F controller destroys its FF
        // body (769f60), so native-first cancel can fault inside alignment before rollback.
        if (!restore_original(io) || !io.models_present()) {
            refusal = Refusal::apply_failed;
            return Verdict::refused;
        }
        before_rebuild();
        if (!io.native_cancel()) {
            phase = Phase::abandoned;
            if (lifecycle) lifecycle->invalidate("cancel_failed");
            return Verdict::refused;
        }
        const bool restored_ok = restore_original(io);
        if (restored_ok)
            restored(io, "portrait_cancel");
        else if (lifecycle)
            lifecycle->invalidate("restore_failed");
        phase = Phase::cancelled;
        io.status(selection, nullptr, Refusal::none, phase);
        return Verdict::handled;
    }
    template <class IO> Verdict accept(IO& io) {
        if (phase != Phase::previewing) return Verdict::pass;
        NativeState n;
        if (!io.snapshot(n) || !original.identity.same(n.identity)) {
            phase = Phase::abandoned;
            end_extras(true);
            return Verdict::pass;
        }
        dirty = true; // revalidate the exact selection against the loaded tables and resources right now
        if (!preview(io)) {
            // Recipe/table/asset refusals keep the panel open (status names the reason). A native failure (rebuild,
            // models, identity) abandons to the untouched native accept instead: fail-open.
            if (!native_choice(selection) && recipe_refusal(refusal)) return Verdict::refused;
            abandon(io);
            return Verdict::refused;
        }
        const Recipe* r = native_choice(selection) ? nullptr : io.catalog().find(n.portrait, n.base, selection);
        if (r && !r->commit) {
            refusal = Refusal::preview_only;
            io.status(selection, r, refusal, phase);
            return Verdict::refused;
        }
        kja_chargen_choices::ChargenChoices extra_choices;
        if (extra_host && (!choice_handoff || !extra_host->commit(extra_choices))) {
            refusal = Refusal::preview_only;
            io.status(selection, r, refusal, phase);
            return Verdict::refused;
        }
        const uint16_t row = uint16_t(r ? r->row : n.base), portrait = uint16_t(wanted_portrait(r, n.portrait));
        if (!apply(io, commit_descriptor(original.descriptor, row, r && r->own_head()))) {
            abandon(io);
            return Verdict::refused;
        }
        if (!io.models_present()) {
            refusal = Refusal::models_missing;
            abandon(io);
            return Verdict::refused;
        }
        if (!kja_c4_wookiee::accept_io(io, row, 0)) {
            refusal = Refusal::race_rules;
            io.status(selection, r, refusal, phase);
            return Verdict::refused;
        }
        before_rebuild();
        if (!io.native_accept(row, portrait)) {
            abandon(io);
            return Verdict::refused;
        }
        NativeState after;
        if (io.snapshot(after) && after.appearance == row && after.portrait_id == portrait) {
            phase = Phase::committed;
            profile = r ? r->profile : 0;
            if (extra_host && choice_handoff && !choice_handoff->stage(extra_choices)) {
                end_extras(true);
            } else {
                if (lifecycle && extra_host) lifecycle->committed(binding(after), *extra_host);
                end_extras(false);
            }
            io.status(selection, r, Refusal::none, phase);
        } else {
            phase = Phase::abandoned;
            refusal = Refusal::identity;
            end_extras(true);
        }
        return Verdict::handled;
    }
};

// finish decision
// Pure decision for ForwardCharGenCompletion: which Appearance_Type and PortraitId to export. A preview-only or refused
// recipe row exports its native base row and native portrait; a valid one exports its own portrait id (re-asserted
// here).
struct FinishDecision {
    int appearance = -1, portrait = -1;
    Refusal refusal = Refusal::none;
    const Recipe* recipe = nullptr;
};
template <class Res>
FinishDecision finish_decision(const Catalog& c, uint16_t appearance, uint16_t portrait, Res& res,
                               const kja_cghair::Table* hair_table = nullptr) {
    FinishDecision f;
    f.appearance = appearance;
    f.portrait = portrait;
    const Recipe* r = c.by_row(appearance);
    if (!r) return f;
    f.recipe = r;
    const bool hair_ok = hair_row_admitted(c, *r, hair_table);
    f.refusal = r->commit && hair_ok ? validate(c, *r, res) : Refusal::preview_only;
    if (f.refusal != Refusal::none) {
        f.appearance = r->base;
        if (r->own_portrait() || portrait >= c.tables[portraits].existing) f.portrait = r->native_portrait;
    } else if (r->own_portrait())
        f.portrait = r->portrait_id;
    return f;
}

// layout
// K2-styled rows "[<] text [>]" built from clones of the panel's own BTN_ARRL / SUB_TITLE_LBL / BTN_ARRR. PORTCUST_p
// (800x600 authored; data/gui.bif) is two framed boxes inside the 3D view LBL_HEAD (114,169 572x270): the portrait box
// on the left (LBL_BEVEL_L/R 114..343; LBL_BAR7 118,205 230x26 on top, LBL_BAR8 118,377 230x26 below, LBL_PORTRAIT
// 186,259 90x90 between BTN_ARRL 157,279 and BTN_ARRR 281,279 25x50) and the head window on the right (LBL_BEVEL_T/B
// 339..690). Same width as the bars (label 200 px = 182 px of dialogfont16x16 inside the clone border, the merge tool's
// fit basis), row height min(SUB_TITLE_LBL h, strip - 2), arrows at the native 1:2 aspect (the native 25x50 needs a 50
// px strip; the strips are 28). Everything is derived from the LIVE control rects; any overlap with a visible native
// control refuses the layout (panel stays native).
struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
};
inline bool valid(const Rect& r) {
    return r.w > 0 && r.h > 0 && r.w <= 16384 && r.h <= 16384 && r.x >= -16384 && r.y >= -16384 && r.x <= 16384 &&
           r.y <= 16384;
}
inline bool contains(const Rect& a, const Rect& b) {
    return valid(a) && valid(b) && b.x >= a.x && b.y >= a.y && b.x + b.w <= a.x + a.w && b.y + b.h <= a.y + a.h;
}
inline bool overlaps(const Rect& a, const Rect& b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}
struct LayoutIn {
    Rect panel, view, bar_top, bar_bottom, arrow, arrow_r, label, portrait;
    std::vector<Rect> others;
    int rows = 0;
};
struct RowRects {
    Rect left, label, right;
};
constexpr int ui_rows = 2; // [0] option row (which axis), [1] value row (the focused axis' value)
enum class LayoutRefusal : int { none, anchors, count, space, width, bounds, overlap };
inline const char* name(LayoutRefusal r) {
    static const char* n[] = {"none", "anchors", "count", "space", "width", "bounds", "overlap"};
    const int i = int(r);
    return i >= 0 && i < int(sizeof(n) / sizeof(*n)) ? n[i] : "?";
}
inline LayoutRefusal plan_strips(const LayoutIn& in, std::vector<RowRects>& out) {
    out.clear();
    for (const Rect* r :
         {&in.panel, &in.view, &in.bar_top, &in.bar_bottom, &in.arrow, &in.arrow_r, &in.label, &in.portrait})
        if (!valid(*r)) return LayoutRefusal::anchors;
    if (in.rows != ui_rows) return LayoutRefusal::count;
    // The selector block (portrait image + both native arrows) must sit between the two bars.
    const int block_top = std::min({in.portrait.y, in.arrow.y, in.arrow_r.y});
    const int block_bottom =
        std::max({in.portrait.y + in.portrait.h, in.arrow.y + in.arrow.h, in.arrow_r.y + in.arrow_r.h});
    const int s1 = in.bar_top.y + in.bar_top.h, e1 = block_top, s2 = block_bottom, e2 = in.bar_bottom.y;
    if (e1 < s1 || e2 < s2 || in.bar_bottom.x != in.bar_top.x || in.bar_bottom.w != in.bar_top.w)
        return LayoutRefusal::anchors;
    const int h = std::min({in.label.h, e1 - s1 - 2, e2 - s2 - 2});
    if (h < 16) return LayoutRefusal::space; // the panel font is 16 px (dialogfont16x16)
    const int gap = 2, aw = std::max(8, (h * in.arrow.w + in.arrow.h / 2) / in.arrow.h); // native arrow aspect (25x50)
    const int left = in.bar_top.x, width = in.bar_top.w, right = left + width, lw = width - 2 * (aw + gap);
    if (lw < 120) return LayoutRefusal::width;
    for (const int y : {s1 + (e1 - s1 - h) / 2, s2 + (e2 - s2 - h) / 2}) {
        RowRects r;
        r.left = {left, y, aw, h};
        r.label = {left + aw + gap, y, lw, h};
        r.right = {right - aw, y, aw, h};
        out.push_back(r);
    }
    for (const auto& r : out)
        for (const Rect* x : {&r.left, &r.label, &r.right}) {
            if (!contains(in.panel, *x) || !contains(in.view, *x)) {
                out.clear();
                return LayoutRefusal::bounds;
            }
            for (const auto& o : in.others)
                if (valid(o) && overlaps(*x, o)) {
                    out.clear();
                    return LayoutRefusal::overlap;
                }
        }
    return LayoutRefusal::none;
}
// Axes that get a row, in catalog order (Head stays on the native portrait arrows).
inline std::vector<int> row_axes(const Catalog& c) {
    std::vector<int> v;
    for (int a = 0; a < axis_count; ++a)
        if (c.axes[a].row) v.push_back(a);
    return v;
}
// Row text, e.g. "Species: Twi'lek"; a preview-only (not committable) choice reads "Preview Twi'lek" on the species row
// so the refused Accept is explained in place. The merge tool fits every value name to the clone's inner width (182 px
// of dialogfont16x16 at 800x600) for both forms.
inline std::string row_text(const Catalog& c, int axis, const Choice& s, const Recipe* r) {
    if (r && r->combined_body()) {
        if (axis == skin) return "Variant: " + c.value_name(skin, s[skin]);
        if (axis == head) return "Head: fixed whole body";
        if (axis == hair) return "Hair: fixed whole body";
        if (axis == outfit) return "Outfit: fixed whole body";
    }
    if (r)
        if (const auto* b = kja_c4::binding(r->row)) {
            // Remade base heads keep saved row identities and show their supplied look.
            if (axis == head) {
                if (std::string(b->model) == "kogf03") return "Head: Togruta - orange-red";
                if (std::string(b->model) == "kogm03") return "Head: Togruta - orange-red";
                if (std::string(b->model) == "kzim03") return "Head: Iridonian - pale tan";
                if (std::string(b->model) == "kzdm03") return "Head: Iridonian - brown";
                if (std::string(b->model) == "kzif03") return "Head: Iridonian - warm brown";
            }
            // Duros integrated variants use the same recipe Hair axis as human swaps.
            if (std::string(b->species) == "duros") {
                if (axis == head)
                    return c.axes[head].keys[s[head]] == "duros_apparatus" ? "Head: Duros (breathing apparatus)"
                                                                           : "Head: Duros";
                if (axis == hair) return s[hair] ? "Hair: Wide-brim hat" : "Hair: None";
            }
            if (axis == head && b->fullbody)
                return std::string("Fur: ") + b->variant + (b->placeholder ? " (temp portrait)" : "");
            if (axis == head && b->placeholder)
                return std::string("Head: ") + c.value_name(axis, s[size_t(axis)]) + " (temp portrait)";
        }
    if (axis == species && r && !r->commit) return "Preview " + c.value_name(axis, s[size_t(axis)]);
    return c.axes[axis].label + ": " + c.value_name(axis, s[size_t(axis)]);
}
inline std::string option_text(const Catalog& c, int axis) {
    return axis >= 0 && axis < axis_count ? c.axes[axis].label : std::string();
}
} // namespace kja_chargen5

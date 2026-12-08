#pragma once
// Pure model, no windows.h, no engine pointer. Offline suite: tests_saber_gui_SABERGUI03_v003.cpp.
//
// Why: a save made before the chargen designer can never get a design from SABERGUI02: the chargen design is armed only
// by the chargen Play wrapper and dropped by any save load, and the workbench Customize changes only the ModelVariation
// byte of a lightsaber the workbench already holds (none exists before 262TEL). SABERGUI03 opens the same screen A from
// the workbench's first screen (CSWGuiUpgradeSelection, upgradesel_p) in any save and writes the design with exactly
// SABERGUI02's global_plan (KJA_SBR_* + 003EBO_PC_Hilt / 003EBO_PC_Lightsaber, marker 1 -> 2).
//
// Rules (the native layer and tools/kja_save_saber_design_v003.py implement the same ones).
//  * Every kja_ats2_inc.nss path that creates the display saber (AtsReveal -> AtsMake) runs after AtsPrepare bumped
//    KJA_ATS2_EPOCH (1..250, never back to 0), so a non-zero epoch means a display item may exist on Atris and
//    kja_ats2_give would hand THAT item over: the remembered design must not change any more. The NCS side additionally
//    remakes a display item stamped with another design.
//  * an existing design is replaced (that is the point of "change the design"); the marker is written 1 first and 2
//    last, so a partial write reads as 1 (SABERGUI02 semantics); a marker that does not read back 1 = globalcat.2da
//    lacks the rows.
//  * no item, XP, feat or story global other than the 12 plan globals and the marker is ever written.
//  * Only a probe where every step round-trips shows the entry, so the never-before-live global write route is proven
//    in this session before the player relies on it; anything else hides the entry (fail closed) and the save tool
//    (Route B) remains.
//  * the screen opens on the stored design (numeric mirror first, then the SABER01b string plan, then the vanilla Atton
//    answers), else on Recommended.
#include "saber_gui_core_SABERGUI02_v001.h"

namespace kja_sabergui {

// Everything the campaign layer reads from the save, in read order (numbers 0..255 as K2 stores them; strings <= 32
// chars).
struct StoredDesign {
    int type = 0, form = 0, h1 = 0, h2 = 0, col1 = 0, col2 = 0; // KJA_SBR_TYPE / FORM / H1 / H2 / COL1 / COL2
    int marker = 0, early = 0, ats2_phase = 0;                  // KJA_SBR_APPLIED / KJA_SBR_EARLY / KJA_ATS2_PHASE
    int pc_hilt = 0, pc_colour = 0; // 003EBO_PC_Hilt / 003EBO_PC_Lightsaber (vanilla Atton answers)
    int ats2_epoch = 0;
    std::string hilt1, hilt2;
    bool valid = false; // every read succeeded
};
constexpr size_t stored_number_count = 12;
inline const std::array<const char*, stored_number_count>& stored_number_names() {
    static const std::array<const char*, stored_number_count> n{
        {"KJA_SBR_TYPE", "KJA_SBR_FORM", "KJA_SBR_H1", "KJA_SBR_H2", "KJA_SBR_COL1", "KJA_SBR_COL2", "KJA_SBR_APPLIED",
         "KJA_SBR_EARLY", "KJA_ATS2_PHASE", "003EBO_PC_Hilt", "003EBO_PC_Lightsaber", "KJA_ATS2_EPOCH"}};
    return n;
}
inline int* stored_number(StoredDesign& s, size_t i) {
    int* p[stored_number_count] = {&s.type,   &s.form,  &s.h1,         &s.h2,      &s.col1,      &s.col2,
                                   &s.marker, &s.early, &s.ats2_phase, &s.pc_hilt, &s.pc_colour, &s.ats2_epoch};
    return i < stored_number_count ? p[i] : nullptr;
}

enum class CampaignVerdict : uint8_t { allowed, returned, reveal_active, reveal_started, unknown };
inline const char* name(CampaignVerdict v) {
    switch (v) {
        case CampaignVerdict::allowed: return "allowed";
        case CampaignVerdict::returned: return "returned";
        case CampaignVerdict::reveal_active: return "reveal_active";
        case CampaignVerdict::reveal_started: return "reveal_started";
        case CampaignVerdict::unknown: return "unknown";
    }
    return "?";
}
inline CampaignVerdict campaign_verdict(const StoredDesign& s) {
    if (!s.valid) return CampaignVerdict::unknown;
    if (s.early >= 2) return CampaignVerdict::returned;
    if (s.ats2_phase != 0) return CampaignVerdict::reveal_active;
    if (s.ats2_epoch != 0) return CampaignVerdict::reveal_started;
    return CampaignVerdict::allowed;
}

// Write probe state (once per process; the handler route does not change between saves).
enum class ProbeState : uint8_t { pending, ok, failed };
inline const char* name(ProbeState p) {
    switch (p) {
        case ProbeState::pending: return "pending";
        case ProbeState::ok: return "ok";
        case ProbeState::failed: return "failed";
    }
    return "?";
}
// The entry is shown only when a write may happen AND the write route was proven in this session (fail closed
// otherwise).
inline bool campaign_entry_visible(CampaignVerdict v, ProbeState p) {
    return v == CampaignVerdict::allowed && p == ProbeState::ok;
}
// The probe runs only on a fully read save that allows writes (never after the Atris scene began: nothing would be
// written).
inline bool probe_wanted(const StoredDesign& s, ProbeState p) {
    return p == ProbeState::pending && campaign_verdict(s) == CampaignVerdict::allowed;
}

// A write the engine silently ignored (SetGlobalNumber/SetGlobalString ignore a name globalcat.2da does not list; the
// getters then return 0 / "", exactly the values of a save without a design) passed as well.
//   1. read the originals of both probe globals through the stock getters (refused: nothing written).
//   2. write a DISTINCT sentinel into each through the stock setter and read it back at once through the stock getter.
//   3. read both sentinels again after BOTH writes (a store that reverts on the next VM action, or after one read, is
//      caught).
//   4. restore both originals and read them back (one retry if the first restore does not read back; the retry still
//      fails the probe, because the route did not behave).
//   any step that does not round-trip fails the probe (fail closed: the workbench entry stays hidden; Route B remains).
// Probe globals (both are in the campaign write set, so a pass proves the exact handlers apply_campaign uses).
//   number KJA_SBR_APPLIED: legal values 0..2 (an original outside that range is refused before any write). Sentinel 0x5A
//          (0x2D when the original is 0x5A): outside the marker domain and inside 0..127, so a signed or an unsigned byte
//          getter reads it the same (SetGlobalNumber stores value & 0xFF). No kja_ats2_*.nss reads the marker (nss/src_v002).
//   string KJA_SBR_HILT2: sentinel "kja_sg03_probe_a" ("..._b" when the original equals it): longer than every hilt key the
//          plan writes, <= 32 chars (TESTKIT01 copy_name limit), no hilt family prefix. Not HILT1: kja_ats2_inc.nss
//          KjaDesignType counts a non-empty HILT1 as a design and reads HILT2 only for a pair, and seed_design likewise.
//          so even a failed restore cannot turn "no design" into a design.
constexpr int probe_number_sentinel_a = 0x5a, probe_number_sentinel_b = 0x2d;
constexpr const char* probe_string_sentinel_a = "kja_sg03_probe_a";
constexpr const char* probe_string_sentinel_b = "kja_sg03_probe_b";
constexpr const char* probe_string_global = "KJA_SBR_HILT2";
enum class ProbeFault : uint8_t {
    none,
    read_failed,
    out_of_range,
    set_refused,
    get_refused,
    ignored,
    partial,
    reverted,
    restore_failed
};
inline const char* name(ProbeFault f) {
    switch (f) {
        case ProbeFault::none: return "none";
        case ProbeFault::read_failed: return "read_failed";
        case ProbeFault::out_of_range: return "out_of_range";
        case ProbeFault::set_refused: return "set_refused";
        case ProbeFault::get_refused: return "get_refused";
        case ProbeFault::ignored: return "ignored";
        case ProbeFault::partial: return "partial";
        case ProbeFault::reverted: return "reverted";
        case ProbeFault::restore_failed: return "restore_failed";
    }
    return "?";
}
struct ProbeValue {
    bool read = false;
    int number = -1;
    std::string text;
}; // read = the getter returned a value
struct ProbeGlobal {
    const char* name = nullptr;
    bool is_string = false;
    ProbeValue original, sentinel, first, second, restored; // first = right after its write; second = after both writes
    bool written = false;                                   // a sentinel write was issued (so it is restored)
};
struct ProbeReport {
    std::array<ProbeGlobal, 2> g{};
    ProbeFault fault = ProbeFault::none;
    const char* fault_global = nullptr;
    int sentinels_seen = 0; // globals whose sentinel read back right after the write AND after both writes
    bool restored = false;  // every written global reads its original again (true when nothing was written)
    int restore_rounds = 0; // 0 nothing written, 1, or 2 when the first restore did not read back
    bool ok() const { return fault == ProbeFault::none && restored && sentinels_seen == int(g.size()); }
};
inline bool probe_same(const ProbeGlobal& g, const ProbeValue& a, const ProbeValue& b) {
    return a.read && b.read && (g.is_string ? a.text == b.text : a.number == b.number);
}
inline ProbeValue probe_sentinel(const ProbeGlobal& g) {
    ProbeValue s;
    s.read = true;
    if (g.is_string)
        s.text = g.original.text == probe_string_sentinel_a ? probe_string_sentinel_b : probe_string_sentinel_a;
    else
        s.number = g.original.number == probe_number_sentinel_a ? probe_number_sentinel_b : probe_number_sentinel_a;
    return s;
}
// The two probe globals, in probe order (names only; the values come from the save).
inline std::array<ProbeGlobal, 2> probe_globals() {
    std::array<ProbeGlobal, 2> g{};
    g[0].name = marker_global;
    g[0].is_string = false;
    g[1].name = probe_string_global;
    g[1].is_string = true;
    return g;
}
// Io: bool get_number(const char*,int&), bool set_number(const char*,int), bool get_string(const char*,std::string&),
// bool set_string(const char*,const std::string&). Native: the stock handlers 580/581/194/160 on the idle VM
// (saber_gui_campaign_SABERGUI03_v003.h VmProbeIo); offline: simulated stores (tests_saber_gui_SABERGUI03_v003.cpp).
template <class Io> bool probe_get(Io& io, const ProbeGlobal& g, ProbeValue& out) {
    out = ProbeValue{};
    out.read = g.is_string ? io.get_string(g.name, out.text) : io.get_number(g.name, out.number);
    return out.read;
}
template <class Io> bool probe_set(Io& io, const ProbeGlobal& g, const ProbeValue& v) {
    return g.is_string ? io.set_string(g.name, v.text) : io.set_number(g.name, v.number);
}
template <class Io> ProbeReport run_write_probe(Io& io) {
    ProbeReport r;
    r.g = probe_globals();
    auto fail = [&r](ProbeFault f, const ProbeGlobal& x) {
        if (r.fault == ProbeFault::none) {
            r.fault = f;
            r.fault_global = x.name;
        }
    };
    // 1. originals; nothing is written when a read fails or the marker is outside 0..2
    for (auto& x : r.g)
        if (!probe_get(io, x, x.original)) {
            fail(ProbeFault::read_failed, x);
            r.restored = true;
            return r;
        }
    if (r.g[0].original.number < 0 || r.g[0].original.number > 2) {
        fail(ProbeFault::out_of_range, r.g[0]);
        r.restored = true;
        return r;
    }
    for (auto& x : r.g) x.sentinel = probe_sentinel(x);
    // 2. each sentinel: write, read back at once
    for (auto& x : r.g) {
        x.written = true; // a refused set may still have changed something: always restore
        if (!probe_set(io, x, x.sentinel)) {
            fail(ProbeFault::set_refused, x);
            break;
        }
        if (!probe_get(io, x, x.first)) {
            fail(ProbeFault::get_refused, x);
            break;
        }
        if (!probe_same(x, x.first, x.sentinel)) {
            fail(probe_same(x, x.first, x.original) ? ProbeFault::ignored : ProbeFault::partial, x);
            break;
        }
    }
    // 3. both sentinels still read back after both writes
    if (r.fault == ProbeFault::none)
        for (auto& x : r.g) {
            if (!probe_get(io, x, x.second)) {
                fail(ProbeFault::get_refused, x);
                break;
            }
            if (!probe_same(x, x.second, x.sentinel)) {
                fail(ProbeFault::reverted, x);
                break;
            }
            ++r.sentinels_seen;
        }
    // 4. restore every global a sentinel write was issued for, judged by the readback only (one retry)
    while (!r.restored && r.restore_rounds < 2) {
        ++r.restore_rounds;
        bool all = true;
        for (auto& x : r.g)
            if (x.written) probe_set(io, x, x.original);
        for (auto& x : r.g)
            if (x.written && !(probe_get(io, x, x.restored) && probe_same(x, x.restored, x.original))) all = false;
        r.restored = all;
        if (!all)
            for (auto& x : r.g)
                if (x.written && !probe_same(x, x.restored, x.original)) fail(ProbeFault::restore_failed, x);
    }
    return r;
}
inline ProbeState probe_result(const ProbeReport& r) {
    return r.ok() ? ProbeState::ok : ProbeState::failed;
}

// Type code (TECH_PLAN numeric mirror) -> Type; false for 0 / unknown.
inline bool type_from_code(int code, Type& t) {
    switch (code) {
        case 1: t = Type::lightsaber; return true;
        case 2: t = Type::short_lightsaber; return true;
        case 3: t = Type::two_lightsabers; return true;
        case 4: t = Type::double_bladed; return true;
    }
    return false;
}
// Persistent key (family_hilt) -> catalog hilt id of that family. False = unknown key or another family.
inline bool hilt_from_key(const std::string& key, Family f, int& hilt) {
    static const char* fam[3] = {"single_", "short_", "staff_"};
    const std::string prefix = fam[unsigned(f)];
    if (key.compare(0, prefix.size(), prefix) != 0) return false;
    const std::string rest = key.substr(prefix.size());
    if (rest == "native") {
        hilt = standard;
        return true;
    }
    for (size_t r = 0; r < hilt_rows().size(); ++r)
        if (hilt_rows()[r].family == f && rest == hilt_rows()[r].key) {
            hilt = int(r + 1);
            return true;
        }
    return false;
}
// Standard hilt; colour 0..9.
inline Design vanilla_design(int pc_hilt, int pc_colour) {
    Design d;
    d.type = pc_hilt == 1 ? Type::short_lightsaber : (pc_hilt == 2 ? Type::double_bladed : Type::lightsaber);
    const int c = pc_colour >= 0 && pc_colour < colour_count ? pc_colour : 0;
    d.colour = {{c, c}};
    d.hilt = {{standard, standard}};
    d.valid = true;
    return d;
}
// Keep each hand of a seed inside the catalog: an unavailable hilt becomes Standard, an unavailable colour falls back
// as a hilt change does (spec 3.5). False = no colour at all (catalog empty for that family).
inline bool sanitise(const Catalog& cat, Design& d) {
    const Family f = family_of(d.type);
    for (int h = 0; h < hand_count; ++h) {
        int& hilt = d.hilt[size_t(h)];
        bool listed = false;
        for (int x : cat.hilts(f)) listed |= x == hilt;
        if (!listed) hilt = standard;
        const int c = fallback_colour(cat, f, hilt, d.colour[size_t(h)]);
        if (c < 0) return false;
        d.colour[size_t(h)] = c;
    }
    if (d.type != Type::two_lightsabers) {
        d.hilt[1] = d.hilt[0];
        d.colour[1] = d.colour[0];
    }
    return true;
}
enum class SeedSource : uint8_t { none, mirror, string_plan, vanilla };
inline const char* name(SeedSource s) {
    switch (s) {
        case SeedSource::none: return "recommended";
        case SeedSource::mirror: return "mirror";
        case SeedSource::string_plan: return "string_plan";
        case SeedSource::vanilla: return "vanilla_atton";
    }
    return "?";
}
// The design the campaign screen opens with. Valid=false = Recommended (nothing stored, no Atton answer).
inline Design seed_design(const Catalog& cat, const StoredDesign& s, SeedSource* source = nullptr) {
    Design d;
    SeedSource src = SeedSource::none;
    if (!s.valid) {
        if (source) *source = src;
        return d;
    }
    Type t{};
    if (type_from_code(s.type, t)) {
        d.type = t;
        const Family f = family_of(t);
        const int idx[2] = {s.h1, s.h2};
        for (int h = 0; h < hand_count; ++h) {
            int hilt = standard;
            const int i = idx[h];
            if (i > 0 && size_t(i) < hilt_index_keys().size()) hilt_from_key(hilt_index_keys()[size_t(i)], f, hilt);
            d.hilt[size_t(h)] = hilt;
        }
        d.colour = {{s.col1, t == Type::two_lightsabers ? s.col2 : s.col1}};
        src = SeedSource::mirror;
    } else if (!s.hilt1.empty()) {
        const bool short_key = s.hilt1.compare(0, 6, "short_") == 0;
        d.type = s.form == 1
                     ? Type::two_lightsabers
                     : (s.form == 2 ? Type::double_bladed : (short_key ? Type::short_lightsaber : Type::lightsaber));
        const Family f = family_of(d.type);
        int a = standard, b = standard;
        hilt_from_key(s.hilt1, f, a);
        if (d.type == Type::two_lightsabers)
            hilt_from_key(s.hilt2, f, b);
        else
            b = a;
        d.hilt = {{a, b}};
        d.colour = {{s.col1, d.type == Type::two_lightsabers ? s.col2 : s.col1}};
        src = SeedSource::string_plan;
    } else if (s.pc_hilt != 0 || s.pc_colour != 0) {
        d = vanilla_design(s.pc_hilt, s.pc_colour);
        src = SeedSource::vanilla;
    } else {
        if (source) *source = src;
        return d;
    }
    for (int h = 0; h < hand_count; ++h)
        if (d.colour[size_t(h)] < 0 || d.colour[size_t(h)] >= colour_count) d.colour[size_t(h)] = 0;
    d.valid = sanitise(cat, d);
    if (!d.valid) src = SeedSource::none;
    if (source) *source = src;
    return d;
}
// The write set of one campaign design, in order: marker 1, SABERGUI02's global_plan values, marker 2. False = the
// design does not resolve in this catalog (nothing to write). Identical values to SABERGUI02 chargen apply (same
// function).
inline bool campaign_plan(const Catalog& cat, const Design& d, std::vector<GlobalValue>& out) {
    std::vector<GlobalValue> v;
    if (!global_plan(cat, d, v)) {
        out.clear();
        return false;
    }
    out.clear();
    out.push_back({marker_global, false, 1, {}});
    for (auto& g : v) out.push_back(g);
    out.push_back({marker_global, false, 2, {}});
    return true;
}

// Selection-panel button geometry: BTN_UPGRADEITEMS (upgradesel_p 312,514 304x26, the same cell as upgrade_p's
// Assemble) is split exactly like SABERGUI01's Customize: our button takes the right 150/304, Upgrade Items keeps the
// left 150/304.
inline bool selection_split(const Rect4& items, Rect4& design, Rect4& upgrade) {
    SplitRects s;
    if (!customize_split(items, items, s)) return false;
    design = s.customize;
    upgrade = s.assemble;
    return true;
}

} // namespace kja_sabergui

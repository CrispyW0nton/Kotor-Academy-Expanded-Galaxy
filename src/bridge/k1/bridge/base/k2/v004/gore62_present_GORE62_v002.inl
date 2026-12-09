// K2 bridge only (the K1 campaign runs the same DLL). Included at global scope in bridge_root_registration after
// sabervfx_cut_bridge_SABERVFX03_v003.inl (needs combat_stream, kja_dism4_native, log).
//
// What it does (presentation only; no lethal gate, no JA change).
//  - melee-weapon cut (KJA_W_MELEE / MELEE_STAFF, not blunt) on a living profile: stump + piece use the GORE62B kjb_
//    blood-cap copies from patches/kja_gore62_blood.ini, matched by from_*_mdl_sha == the live profile's sha (never by
//    name); each kjb_ asset is verified once with kja_dism4_native::resource (bytes + sha). Then one g62_spurt at the
//    seam.
//  - mechanical (droid) cut by any weapon: one g62_droidcut (sparks + oil) at the seam.
//  - saber cuts: unchanged (cauterized kja_ caps, SABERVFX03 glow).
//  - blunt melee (MELEE + Stun_Baton base 1, MELEE_STAFF + Quarter_Staff base 0, BATON_PENDING class): the cut is
//    refused on living profiles (gore62=1 only) -> blood only. Unknown base (NPC / companion attacker) counts as a
//    blade.
//  - landed melee-weapon hit on a non-droid (blade or blunt; never unarmed, never saber): one g62_spray at the contact.
//  - blaster: flesh / armour hit -> b63_hit_char, droid -> b63_hit_droid, world (stone / metal; not dirt, not shields)
//    -> b63_hole_model (cooling glow + wisp) 2 cm off the surface along the normal; at most hole_cap live holes, oldest
//    destroyed.
// Every model plays its authored 'default' animation (the birth windows; GORE62FX_v002 / BLASTFX63FX_v003 rows) and is
// destroyed by native timed ownership after its life. [kja] (kja_bridge.ini): gore62 (0) master; gore62_caps (1);
// gore62_fx (1); gore62_blunt_refuse (1); blastfx63 (0); blastfx63_hole_cap (12); gore62_trace (8 = first N event
// lines). Code defaults are OFF; the shipped ini turns them on.
#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <string>
namespace kja_gore62 {
struct Config {
    bool enabled = false, caps = true, fx = true, blunt_refuse = true, blast = false;
    unsigned hole_cap = 12, trace = 8;
    unsigned spurt_ms = 900, spray_ms = 600, droidcut_ms = 800, hit_ms = 500, hole_ms = 4600;
};
inline Config cfg;
struct Cap {
    kja_dism4::Asset part, body;
    std::string from_body;
    int state = 0;
};                                              // state 0 unchecked, 1 ok, 2 refused
inline std::map<std::string, Cap> caps_by_part; // key = from_part_mdl_sha (live profile part sha)
inline std::string overlay_why = "not_loaded";
struct Counters {
    unsigned caps = 0, cap_miss = 0, cap_bad = 0, spurts = 0, droidcuts = 0, blunt_refused = 0, sprays = 0, hits = 0,
             droid_hits = 0, holes = 0, holes_evicted = 0, make_failed = 0, faults = 0;
};
inline Counters n;
inline uint32_t holes[32]{}; // b63_hole_model = cooling glow + wisp (one model)
inline unsigned hole_next = 0;
inline unsigned traced = 0, spawned = 0;
inline void status(const char* why);
inline bool hex64(const std::string& s) {
    if (s.size() != 64) return false;
    for (char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}
inline bool u32(const std::string& s, uint32_t& out) {
    if (s.empty() || s.size() > 10) return false;
    uint64_t v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        v = v * 10 + uint64_t(c - '0');
    }
    if (v > 0xffffffffull) return false;
    out = uint32_t(v);
    return true;
}
inline std::string low(std::string s) {
    for (auto& c : s) c = char(tolower((unsigned char)c));
    return s;
}
inline std::string trim2(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}
// Strict: one bad section turns the whole overlay off (the caps stay plain kja_; nothing else changes).
inline bool load_overlay(const std::wstring& path) {
    caps_by_part.clear();
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        overlay_why = "missing";
        return false;
    }
    std::map<std::string, std::map<std::string, std::string>> sec;
    std::string line, cur;
    while (std::getline(f, line)) {
        line = trim2(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line.size() > 1024) {
            overlay_why = "line_size";
            return false;
        }
        if (line.front() == '[' && line.back() == ']') {
            cur = low(trim2(line.substr(1, line.size() - 2)));
            if (cur.empty() || sec.count(cur)) {
                overlay_why = "duplicate_section";
                return false;
            }
            sec[cur];
            continue;
        }
        auto eq = line.find('=');
        if (cur.empty() || eq == std::string::npos) {
            overlay_why = "syntax";
            return false;
        }
        if (!sec[cur].emplace(low(trim2(line.substr(0, eq))), low(trim2(line.substr(eq + 1)))).second) {
            overlay_why = "duplicate_key";
            return false;
        }
    }
    if (!sec.count("gore62") || sec["gore62"]["format"] != "1") {
        overlay_why = "format";
        return false;
    }
    for (auto& s : sec) {
        if (s.first == "gore62") continue;
        if (s.first.rfind("cut ", 0) != 0) {
            overlay_why = "section";
            return false;
        }
        auto& m = s.second;
        Cap c;
        for (auto pr : {std::make_pair("part", &c.part), std::make_pair("body", &c.body)}) {
            auto k = std::string(pr.first);
            auto& a = *pr.second;
            a.name = m[k];
            a.mdl_sha = m[k + "_mdl_sha"];
            a.mdx_sha = m[k + "_mdx_sha"];
            if (a.name.size() < 5 || a.name.size() > 16 || a.name.rfind("kjb_", 0) != 0 || !hex64(a.mdl_sha) ||
                !hex64(a.mdx_sha) || !u32(m[k + "_mdl_bytes"], a.mdl_bytes) || !u32(m[k + "_mdx_bytes"], a.mdx_bytes)) {
                overlay_why = "asset " + s.first;
                return false;
            }
        }
        const auto from_part = m["from_part_mdl_sha"];
        c.from_body = m["from_body_mdl_sha"];
        if (!hex64(from_part) || !hex64(c.from_body)) {
            overlay_why = "from " + s.first;
            return false;
        }
        caps_by_part[from_part] = c;
    }
    overlay_why = "ok";
    return true;
}
inline bool verified(Cap& c) {
    if (c.state) return c.state == 1;
    bool ok = true;
    for (auto* a : {&c.part, &c.body})
        ok = ok && kja_dism4_native::resource(a->name, false, a->mdl_bytes, a->mdl_sha) &&
             kja_dism4_native::resource(a->name, true, a->mdx_bytes, a->mdx_sha);
    c.state = ok ? 1 : 2;
    if (!ok) {
        ++n.cap_bad;
        log("GORE62 cap_refused part=%s body=%s reason=resource_bytes_or_sha", c.part.name.c_str(),
            c.body.name.c_str());
    }
    return ok;
}
// baseitems.2da: 0 Quarter_Staff (wield 3, bludgeoning), 1 Stun_Baton (bludgeoning); CB01 cut_base = 0xffffffff for NPC
// attackers
inline bool blunt(uint32_t weapon, uint32_t base) {
    return weapon == KJA_W_BATON_PENDING || (weapon == KJA_W_MELEE && base == 1) ||
           (weapon == KJA_W_MELEE_STAFF && base == 0);
}
inline bool bloody(uint32_t weapon, uint32_t base) {
    return (weapon == KJA_W_MELEE || weapon == KJA_W_MELEE_STAFF) && !blunt(weapon, base);
}
// The accepted hit's weapon, only when its receipt is the exact one this cut came from (same rule as SABERVFX03
// colour).
inline bool weapon_of(uint32_t session, const kja_cut_event& c, uint32_t& weapon, uint32_t& base) {
    const auto* r = combat_stream.cut_gate.receipt(session, c);
    if (!r || !r->lethal || r->target != c.target || r->generation != c.target_generation ||
        r->attacker != c.attacker || r->qpc != c.qpc)
        return false;
    weapon = combat_stream.cut_weapon[c.hit_sequence % KJA_CB_EVENTS];
    base = combat_stream.cut_base[c.hit_sequence % KJA_CB_EVENTS];
    return true;
}
inline uint32_t make_seh(const char* model, kja_vec3 p, kja_vec3 d, unsigned life) {
    __try {
        return kja_vfx_native::make(model, p, d, 1, life);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++n.faults;
        return 0;
    }
}
inline void destroy_seh(uint32_t id) {
    __try {
        kja_vfx_native::destroy(id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++n.faults;
    }
}
inline kja_vec3 unit_or(kja_vec3 v, kja_vec3 fallback) {
    const float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    if (!(l > 1e-4f) || !std::isfinite(l)) return fallback;
    return {v.x / l, v.y / l, v.z / l};
}
// make faces the model along d; which model axis that turns is UNMEASURED, so every GORE62 / BLASTFX63 model stays
// upright (facing = the horizontal part of d). Emitters spray along their local +Z = world up; billboards are
// unaffected.
inline kja_vec3 upright(kja_vec3 d) {
    return unit_or({d.x, d.y, 0}, {1, 0, 0});
}
inline bool spawn(const char* model, kja_vec3 p, kja_vec3 d, unsigned life, uint32_t* id_out = nullptr) {
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) || (p.x == 0 && p.y == 0 && p.z == 0))
        return false;
    const uint32_t id = make_seh(model, p, upright(d), life);
    if (!id) {
        ++n.make_failed;
        return false;
    }
    if (id_out) *id_out = id;
    if (++spawned % 20 == 0) status("every20");
    return true;
}
inline void trace(const char* what, const char* model, uint32_t target, kja_vec3 p, uint32_t weapon) {
    if (traced >= cfg.trace) return;
    ++traced;
    log("GORE62 %s model=%s target=%08x at=%.2f,%.2f,%.2f weapon=%u", what, model, target, double(p.x), double(p.y),
        double(p.z), weapon);
}
// DISM04 seams (function pointers in kja_dism4_native) ----
inline bool caps(uint32_t session, const kja_cut_event& c, const kja_dism4::Profile& p, const kja_dism4::Asset*& part,
                 const kja_dism4::Asset*& stump) {
    part = stump = nullptr;
    if (!cfg.enabled || !cfg.caps || p.mechanical) return false;
    uint32_t weapon = 0, base = 0xffffffffu;
    if (!weapon_of(session, c, weapon, base) || !bloody(weapon, base)) return false;
    auto it = caps_by_part.find(p.part.mdl_sha);
    if (it == caps_by_part.end()) {
        ++n.cap_miss;
        return false;
    }
    if (!verified(it->second)) return false;
    part = &it->second.part;
    const bool has_stump = !p.subtree || p.has_patch;
    const auto& live = p.subtree ? p.patch : p.body;
    if (has_stump && it->second.from_body == live.mdl_sha) stump = &it->second.body;
    ++n.caps;
    trace("cap", part->name.c_str(), c.target, c.point, weapon);
    return true;
}
inline bool refuse_blunt(uint32_t session, const kja_cut_event& c) {
    if (!cfg.enabled || !cfg.blunt_refuse) return false;
    uint32_t weapon = 0, base = 0xffffffffu;
    if (!weapon_of(session, c, weapon, base) || !blunt(weapon, base)) return false;
    ++n.blunt_refused;
    trace("blunt_refused", "-", c.target, c.point, weapon);
    return true;
}
inline void on_cut(uint32_t session, const kja_cut_event& c, const kja_dism4::Profile& p, kja_vec3 origin,
                   kja_vec3 velocity) {
    if (!cfg.enabled || !cfg.fx) return;
    uint32_t weapon = 0, base = 0xffffffffu;
    const bool known = weapon_of(session, c, weapon, base);
    kja_vec3 d = unit_or(velocity, unit_or(c.normal, {0, 0, 1}));
    d.z += .35f;
    d = unit_or(d, {0, 0, 1});
    if (p.mechanical) {
        if (spawn("g62_droidcut", origin, d, cfg.droidcut_ms)) {
            ++n.droidcuts;
            trace("droidcut", "g62_droidcut", c.target, origin, weapon);
        }
        return;
    }
    if (!known || !bloody(weapon, base)) return; // sabers stay cauterized; blunt never reaches a cut
    if (spawn("g62_spurt", origin, d, cfg.spurt_ms)) {
        ++n.spurts;
        trace("spurt", "g62_spurt", c.target, origin, weapon);
    }
}
// CB01 / BLASTER13N seams (function pointers in kja_blaster13n_hook) ----
inline bool target_feet(uint32_t target, kja_vec3& feet) {
    const auto& st = combat_stream.state;
    for (uint32_t i = 0; i < st.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& e = st.entities[i];
        if (e.object_id == target) {
            feet = e.feet;
            return true;
        }
    }
    return false;
}
inline void melee_hit(const kja_vec3& point, uint32_t target, uint32_t weapon, uint32_t seed, bool killed) {
    if (!cfg.enabled || !cfg.fx ||
        !(weapon == KJA_W_MELEE || weapon == KJA_W_MELEE_STAFF || weapon == KJA_W_BATON_PENDING))
        return;
    kja_vec3 feet{};
    kja_vec3 d{0, 0, 1};
    if (target_feet(target, feet)) d = unit_or({point.x - feet.x, point.y - feet.y, 0}, {0, 0, 1});
    d.z += .3f;
    d = unit_or(d, {0, 0, 1});
    (void)seed;
    (void)killed;
    if (spawn("g62_spray", point, d, cfg.spray_ms)) {
        ++n.sprays;
        trace("spray", "g62_spray", target, point, weapon);
    }
}
inline void b63_contact(const kja_vec3& point, const kja_vec3& normal, unsigned kind) {
    if (!cfg.blast || kind == 0 || kind > 3) return;
    const kja_vec3 nn = unit_or(normal, {0, 0, 1});
    if (kind == 1) {
        if (spawn("b63_hit_char", point, nn, cfg.hit_ms)) ++n.hits;
        return;
    }
    if (kind == 2) {
        if (spawn("b63_hit_droid", point, nn, cfg.hit_ms)) ++n.droid_hits;
        return;
    }
    const kja_vec3 at{point.x + nn.x * .02f, point.y + nn.y * .02f, point.z + nn.z * .02f};
    uint32_t id = 0;
    if (!spawn("b63_hole_model", at, nn, cfg.hole_ms, &id)) return;
    ++n.holes;
    const unsigned cap = cfg.hole_cap ? cfg.hole_cap : 1;
    const unsigned k = hole_next % cap;
    if (holes[k]) {
        destroy_seh(holes[k]);
        ++n.holes_evicted;
    }
    holes[k] = id;
    hole_next = (hole_next + 1) % cap;
    if (traced < cfg.trace) {
        ++traced;
        log("BLASTFX63 hole at=%.2f,%.2f,%.2f normal=%.2f,%.2f,%.2f", double(at.x), double(at.y), double(at.z),
            double(nn.x), double(nn.y), double(nn.z));
    }
}
inline void status(const char* why) {
    log("GORE62 status why=%s enabled=%d caps=%u cap_miss=%u cap_bad=%u spurts=%u droidcuts=%u blunt_refused=%u sprays=%u | BLASTFX63 enabled=%d hits=%u droid_hits=%u holes=%u evicted=%u make_failed=%u faults=%u overlay=%s sections=%u",
        why, int(cfg.enabled), n.caps, n.cap_miss, n.cap_bad, n.spurts, n.droidcuts, n.blunt_refused, n.sprays,
        int(cfg.blast), n.hits, n.droid_hits, n.holes, n.holes_evicted, n.make_failed, n.faults, overlay_why.c_str(),
        unsigned(caps_by_part.size()));
}
} // namespace kja_gore62
void gore62_configure(const wchar_t* ini) { // forward-declared beside blaster13n_configure
    namespace g = kja_gore62;
    auto key = [&](const wchar_t* k, int d) { return int(GetPrivateProfileIntW(L"kja", k, d, ini)); };
    g::cfg = g::Config{};
    g::n = g::Counters{};
    g::traced = 0;
    g::cfg.enabled = key(L"gore62", 0) != 0;
    g::cfg.caps = key(L"gore62_caps", 1) != 0;
    g::cfg.fx = key(L"gore62_fx", 1) != 0;
    g::cfg.blunt_refuse = key(L"gore62_blunt_refuse", 1) != 0;
    g::cfg.blast = key(L"blastfx63", 0) != 0;
    g::cfg.hole_cap = unsigned(std::clamp(key(L"blastfx63_hole_cap", 12), 1, 32));
    g::cfg.trace = unsigned(std::clamp(key(L"gore62_trace", 8), 0, 64));
    if (g::cfg.enabled && g::cfg.caps) {
        std::wstring dir(ini);
        auto slash = dir.find_last_of(L"\\/");
        dir = slash == std::wstring::npos ? std::wstring() : dir.substr(0, slash + 1);
        if (!g::load_overlay(dir + L"kja_gore62_blood.ini")) g::caps_by_part.clear();
    }
    kja_dism4_native::gore62_caps = g::cfg.enabled ? g::caps : nullptr;
    kja_dism4_native::gore62_refuse = g::cfg.enabled ? g::refuse_blunt : nullptr;
    kja_dism4_native::gore62_cut = g::cfg.enabled ? g::on_cut : nullptr;
    kja_blaster13n_hook::gore62_melee = g::cfg.enabled ? g::melee_hit : nullptr;
    kja_blaster13n_hook::b63_contact = g::cfg.blast ? g::b63_contact : nullptr;
    g::status("configure");
}

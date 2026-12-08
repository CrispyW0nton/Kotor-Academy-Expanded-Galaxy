// Mechanical-family layer on top of DISM01 receipts and the DISM04 visual path. Pure policy, no Windows and no native
// memory: the native adapter is dism_droid_native_DISMDROID01_v001.h.
//  - Weapon styles: saber/staff/short = cut, melee/melee-staff (torch/baton) = break, ranged = blast. Organics stay
//    saber-only (DISM04 unchanged).
//  - Part selection on the K2 model (model space, +Y forward); the JA limb is only a hint.
//  - K2-origin trigger: a lethal receipt for a listed family that no JA proposal consumed within the window is consumed
//    by K2 (receipt.consumed=true, corpse ledger) and takes the same DISM04 path. Ranged: the DISM01 Gate never marks
//    ranged receipts lethal (blade class only, protocol header unchanged); a ranged receipt qualifies here only when
//    every other Gate term passed (why=weapon) and lat_ms<100 (lat_ms rounds down, so <100 keeps the Gate's own 100 ms
//    bound). ranged_break defaults to 1; a mechanical INI may still override it.
//  - Debris pieces: ballistic arc, one bounce, friction, walkmesh stop, travel cap, lifetime; recycle oldest.
//    Horizontal speed is budgeted so the whole path lands inside .8*travel (the travel clamp is a ground-only
//    backstop), and predict is the single clamped XY used by both step and the native ground probe.
// Never: non-lethal severs, NPC/party attackers, telemetry counted as a cut.
#pragma once
#include "dism_visual_DISM04_v003.h"
#include "../../protocol/kja_dismember_DISM01_v001.h"
#include <cstring>
namespace kja_dismdroid {
using kja_dism2::V;
using kja_dism2::Q;
using kja_dism2::rotate;
using kja_dism2::cross;
using kja_dism2::dot;
enum class Style : uint8_t { None, Cut, Break, Blast };
inline const char* style_name(Style s) {
    switch (s) {
        case Style::Cut: return "cut";
        case Style::Break: return "break";
        case Style::Blast: return "blast";
        default: return "none";
    }
}
inline Style style_for(uint32_t weapon) {
    if (weapon == KJA_W_SABER || weapon == KJA_W_STAFF || weapon == KJA_W_SHORT) return Style::Cut;
    if (weapon == KJA_W_MELEE || weapon == KJA_W_MELEE_STAFF) return Style::Break;
    if (weapon >= KJA_W_PISTOL && weapon <= KJA_W_HEAVY) return Style::Blast;
    return Style::None;
}
inline const char* weapon_name(uint32_t w) {
    switch (w) {
        case KJA_W_SABER: return "saber";
        case KJA_W_STAFF: return "staff";
        case KJA_W_SHORT: return "short";
        case KJA_W_MELEE: return "melee";
        case KJA_W_MELEE_STAFF: return "melee_staff";
        case KJA_W_PISTOL: return "pistol";
        case KJA_W_RIFLE: return "rifle";
        case KJA_W_REPEATER: return "repeater";
        case KJA_W_SNIPER: return "sniper";
        case KJA_W_HEAVY: return "heavy";
        case KJA_W_NONE: return "none";
        default: return "other";
    }
}
struct Part {
    std::string name;
    uint32_t limb = 0;
    V anchor;
    bool qualified = false;
    std::string why = "unchecked";
    V pivot;
    std::string joint;
};
struct Family {
    std::string model;
    std::vector<Part> parts;
    bool saber_only = false;
};
struct Config {
    bool enabled = false, k2_origin = true, blunt_break = true, ranged_break = true, emitter = false;
    uint32_t window_ms = 250, window_ticks = 2, debris_cap = 12, debris_per_cut = 2, emitter_cap = 4, emitter_anim = 0;
    float debris_life = 10, debris_speed = 2.5f, debris_up = 2.f, debris_push = 1.f, debris_restitution = .25f,
          debris_travel = 1.5f, emitter_life = 4, gravity = 9.81f;
    uint32_t fx_cut = 4011, fx_break = 1007, fx_blast = 1007;
    std::string sound_cut, sound_break, sound_blast, sound_crackle, emitter_model;
    std::vector<std::string> scrap_models;
    std::vector<Family> families;
};
using kja_dism4::lower;
using kja_dism4::trim;
using kja_dism4::resref;
using kja_dism4::number;
using kja_dism4::integer;
using kja_dism4::flag;
inline bool list(const std::string& v, std::vector<std::string>& out, size_t max) {
    out.clear();
    if (v.empty()) return true;
    for (size_t a = 0; a <= v.size();) {
        auto b = v.find(',', a);
        if (b == v.npos) b = v.size();
        auto x = trim(v.substr(a, b - a));
        if (!resref(x) || out.size() >= max) return false;
        for (auto& y : out)
            if (y == x) return false;
        out.push_back(x);
        a = b + 1;
    }
    return true;
}
inline bool sound_ok(const std::string& s) {
    return s.empty() || resref(s);
}
// Strict parser, same contract as DISM04: an unknown section/key, a duplicate, a bad value or nonlethal!=0 disables the
// file.
inline bool parse(const std::string& text, Config& result, std::string& why) {
    Config c;
    if (text.size() > 256 * 1024) {
        why = "ini_size";
        return false;
    }
    std::map<std::string, std::map<std::string, std::string>> sections;
    std::vector<std::string> order;
    std::string section, line;
    std::istringstream input(text);
    while (std::getline(input, line)) {
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line.size() > 1024) {
            why = "line_size";
            return false;
        }
        if (line.front() == '[' && line.back() == ']') {
            section = lower(trim(line.substr(1, line.size() - 2)));
            if (section.empty() || sections.count(section)) {
                why = "duplicate_section";
                return false;
            }
            sections[section];
            order.push_back(section);
            continue;
        }
        auto at = line.find('=');
        if (section.empty() || at == line.npos) {
            why = "syntax";
            return false;
        }
        auto key = lower(trim(line.substr(0, at)));
        auto val = lower(trim(line.substr(at + 1)));
        if (!sections[section].emplace(key, val).second) {
            why = "duplicate_key";
            return false;
        }
    }
    if (!sections.count("dismdroid")) {
        why = "missing_global";
        return false;
    }
    for (auto& name : order) {
        auto& m = sections[name];
        if (name == "dismdroid") {
            for (auto& kv : m) {
                auto& k = kv.first;
                auto& v = kv.second;
                bool ok = false;
                uint32_t n = 0;
                if (k == "format")
                    ok = v == "1";
                else if (k == "enabled")
                    ok = flag(v, c.enabled);
                else if (k == "k2_origin")
                    ok = flag(v, c.k2_origin);
                else if (k == "blunt_break")
                    ok = flag(v, c.blunt_break);
                else if (k == "ranged_break")
                    ok = flag(v, c.ranged_break);
                else if (k == "nonlethal")
                    ok = v == "0"; // L7: there is no non-lethal sever; any other value rejects the file
                else if (k == "window_ms") {
                    ok = integer(v, n) && n >= 16 && n <= 1000;
                    c.window_ms = n;
                } else if (k == "window_ticks") {
                    ok = integer(v, n) && n >= 1 && n <= 60;
                    c.window_ticks = n;
                } else if (k == "debris_cap") {
                    ok = integer(v, n) && n <= 24;
                    c.debris_cap = n;
                } else if (k == "debris_per_cut") {
                    ok = integer(v, n) && n <= 4;
                    c.debris_per_cut = n;
                } else if (k == "debris_life")
                    ok = number(v, c.debris_life) && c.debris_life >= 1 && c.debris_life <= 60;
                else if (k == "debris_speed")
                    ok = number(v, c.debris_speed) && c.debris_speed >= 0 && c.debris_speed <= 10;
                else if (k == "debris_up")
                    ok = number(v, c.debris_up) && c.debris_up >= 0 && c.debris_up <= 10;
                else if (k == "debris_push")
                    ok = number(v, c.debris_push) && c.debris_push >= 0 && c.debris_push <= 10;
                else if (k == "debris_restitution")
                    ok = number(v, c.debris_restitution) && c.debris_restitution >= 0 && c.debris_restitution <= .9f;
                else if (k == "debris_travel")
                    ok = number(v, c.debris_travel) && c.debris_travel >= .1f && c.debris_travel <= 5;
                else if (k == "scrap_models")
                    ok = list(v, c.scrap_models, 8);
                else if (k == "emitter")
                    ok = flag(v, c.emitter);
                else if (k == "emitter_model")
                    ok = resref(v) && (c.emitter_model = v, true);
                else if (k == "emitter_cap") {
                    ok = integer(v, n) && n <= 8;
                    c.emitter_cap = n;
                } else if (k == "emitter_anim") {
                    ok = integer(v, n) && n <= 64;
                    c.emitter_anim = n;
                } else if (k == "emitter_life")
                    ok = number(v, c.emitter_life) && c.emitter_life >= .5f && c.emitter_life <= 30;
                else if (k == "fx_cut") {
                    ok = integer(v, n) && n <= 65535;
                    c.fx_cut = n;
                } else if (k == "fx_break") {
                    ok = integer(v, n) && n <= 65535;
                    c.fx_break = n;
                } else if (k == "fx_blast") {
                    ok = integer(v, n) && n <= 65535;
                    c.fx_blast = n;
                } else if (k == "sound_cut")
                    ok = sound_ok(v) && (c.sound_cut = v, true);
                else if (k == "sound_break")
                    ok = sound_ok(v) && (c.sound_break = v, true);
                else if (k == "sound_blast")
                    ok = sound_ok(v) && (c.sound_blast = v, true);
                else if (k == "sound_crackle")
                    ok = sound_ok(v) && (c.sound_crackle = v, true);
                if (!ok) {
                    why = "global_" + k;
                    return false;
                }
            }
            if (m["format"] != "1") {
                why = "format";
                return false;
            }
            if (c.emitter && c.emitter_model.empty()) {
                why = "emitter_model";
                return false;
            }
            continue;
        }
        if (name.rfind("family ", 0) != 0 || c.families.size() >= 16) {
            why = "section";
            return false;
        }
        Family f;
        f.model = trim(name.substr(7));
        if (!resref(f.model)) {
            why = "family_model";
            return false;
        }
        for (auto& old : c.families)
            if (old.model == f.model) {
                why = "duplicate_family";
                return false;
            }
        uint32_t count = 0;
        if (!integer(m["part_count"], count) || !count || count > 8) {
            why = "part_count";
            return false;
        }
        std::set<std::string> keys = {"part_count", "saber_only"};
        std::set<uint32_t> limbs;
        const auto style = m.find("saber_only");
        if (style != m.end() && !flag(style->second, f.saber_only)) {
            why = "family_saber_only";
            return false;
        }
        for (uint32_t i = 0; i < count; ++i) {
            auto key = "part_" + std::to_string(i);
            keys.insert(key);
            auto it = m.find(key);
            if (it == m.end()) {
                why = "part_missing";
                return false;
            }
            std::string value = it->second;
            std::replace(value.begin(), value.end(), ',', ' ');
            std::istringstream row(value);
            Part p;
            std::string limb, x, y, z, extra;
            if (!(row >> p.name >> limb >> x >> y >> z) || (row >> extra) || !kja_dism2::node_name_ok(p.name) ||
                !integer(limb, p.limb) || p.limb < 1 || p.limb > 6 || !limbs.insert(p.limb).second ||
                !number(x, p.anchor.x) || !number(y, p.anchor.y) || !number(z, p.anchor.z) ||
                std::abs(p.anchor.x) > 5 || std::abs(p.anchor.y) > 5 || std::abs(p.anchor.z) > 5) {
                why = "part_value";
                return false;
            }
            f.parts.push_back(p);
        }
        for (auto& kv : m)
            if (!keys.count(kv.first)) {
                why = "family_key";
                return false;
            }
        c.families.push_back(f);
    }
    result = std::move(c);
    why = "ok";
    return true;
}
// Never deploy an unreviewed profile: a part is usable only when its (model,limb) resolves to a DISM04 profile that is
// built. Returns the qualified part count; each part keeps its reason.
inline unsigned qualify(Config& c, const kja_dism4::Config& d4, bool (*legacy_model)(const char*) = nullptr) {
    unsigned n = 0;
    for (auto& f : c.families)
        for (auto& p : f.parts) {
            p.qualified = false;
            const auto* pr = legacy_model && legacy_model(f.model.c_str())
                                 ? kja_dism4::resolve_legacy(d4, "", f.model, p.limb)
                                 : kja_dism4::resolve(d4, "", f.model, p.limb);
            if (!d4.enabled)
                p.why = "dism04_disabled";
            else if (!pr)
                p.why = "no_profile";
            else if (!pr->built)
                p.why = "not_built";
            else if (!pr->reviewed)
                p.why = "not_reviewed";
            else if (!pr->mechanical)
                p.why = "not_mechanical";
            else {
                p.qualified = true;
                p.why = "ok";
                p.pivot = pr->pivot;
                p.joint = pr->joint;
                ++n;
            }
        }
    return n;
}
inline const Family* family(const Config& c, const std::string& model) {
    auto m = lower(model);
    for (auto& f : c.families)
        if (f.model == m) return &f;
    return nullptr;
}
// model space ----
inline Q conjugate(Q q) {
    return {-q.x, -q.y, -q.z, q.w};
}
inline V to_model(V world, V origin, Q rot) {
    return rotate(conjugate(rot), world - origin);
}
inline V to_world(V local, V origin, Q rot) {
    return origin + rotate(rot, local);
}
// JA limb -> hint limb on this family. Head/waist (humanoid proxy only) go to the arm on the struck side.
inline uint32_t hint_limb(uint32_t ja, float local_x) {
    if (ja >= KJA_CUT_LEFT_ARM && ja <= KJA_CUT_RIGHT_LEG) return ja;
    if (ja == KJA_CUT_HEAD || ja == KJA_CUT_WAIST)
        return local_x < 0 ? uint32_t(KJA_CUT_LEFT_ARM) : uint32_t(KJA_CUT_RIGHT_ARM);
    return 0;
}
inline uint32_t mix(uint32_t a, uint32_t b) {
    uint32_t h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u + (a << 6) + (a >> 2));
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    return h;
}
struct Pick {
    const Part* part = nullptr;
    float score = 0;
    uint32_t hint = 0, candidates = 0, blocked = 0;
};
// Score (lower wins): |dx| + 0.5|dz| + 0.25|dy| - 0.3 hint - 0.1 attacker side. Only qualified, unblocked parts.
// blocked: joints carrying an attached item (DISM04 attach refuses them; a failed cut consumes the receipt).
inline Pick select(const Family& f, V contact, V attacker, uint32_t ja_limb, const std::set<std::string>& blocked,
                   uint32_t tiebreak) {
    Pick out;
    out.hint = hint_limb(ja_limb, contact.x);
    std::vector<std::pair<float, const Part*>> scored;
    for (auto& p : f.parts) {
        if (!p.qualified) continue;
        if (blocked.count(p.joint)) {
            ++out.blocked;
            continue;
        }
        const V d = contact - p.anchor;
        float s = std::abs(d.x) + .5f * std::abs(d.z) + .25f * std::abs(d.y);
        if (out.hint && p.limb == out.hint) s -= .3f;
        if (std::abs(attacker.x) > .05f && ((attacker.x < 0) == (p.anchor.x < 0))) s -= .1f;
        if (std::isfinite(s)) scored.push_back({s, &p});
    }
    out.candidates = uint32_t(scored.size());
    if (scored.empty()) return out;
    float best = scored[0].first;
    for (auto& x : scored) best = std::min(best, x.first);
    std::vector<const Part*> ties;
    for (auto& x : scored)
        if (x.first <= best + 1e-4f) ties.push_back(x.second);
    out.part = ties[tiebreak % ties.size()];
    out.score = best;
    return out;
}
// K2-origin receipts ----
struct Pending {
    bool active = false, ranged = false;
    uint32_t session = 0, epoch = 0, sequence = 0, target = 0, generation = 0, attacker = 0, weapon = 0, area = 0,
             ticks = 0;
    uint64_t observed = 0;
    V point;
};
struct Queue {
    Pending items[32]{};
    uint32_t observed = 0, overflow = 0;
    // Called right after Gate::record for the same event. Only player blows on a target that was alive and is now dead.
    bool observe(const Config& c, uint32_t session, const kja_cb_event& e, const kja_dism::Gate::Receipt& r,
                 uint32_t player, uint32_t area, uint64_t now) {
        if (!c.enabled || !c.k2_origin || e.attacker != player || r.session != session || r.sequence != e.sequence ||
            r.target != e.target)
            return false;
        const Style s = style_for(e.weapon_class);
        bool ranged = false;
        if (r.lethal) {
            if (s != Style::Cut && !(s == Style::Break && c.blunt_break)) return false;
        } // blunt_break=0 never queues (no consume, no ledger)
        else if (s == Style::Blast && c.ranged_break && r.why == kja_dism::WHY_WEAPON && r.lat_ms < 100)
            ranged = true; // all other Gate terms passed
        else
            return false;
        Pending* slot = nullptr;
        for (auto& p : items)
            if (!p.active) {
                slot = &p;
                break;
            }
        if (!slot) {
            ++overflow;
            return false;
        }
        *slot = Pending{true,
                        ranged,
                        session,
                        r.epoch,
                        r.sequence,
                        r.target,
                        r.generation,
                        e.attacker,
                        e.weapon_class,
                        area,
                        0,
                        now,
                        {e.point.x, e.point.y, e.point.z}};
        ++observed;
        return true;
    }
    // One call per bridge tick. fn(p) runs for each receipt whose window closed (ticks OR milliseconds).
    template <class Fn> void expire(uint64_t now, uint64_t freq, const Config& c, Fn fn) {
        for (auto& p : items) {
            if (!p.active) continue;
            ++p.ticks;
            const uint64_t ms = freq && now >= p.observed ? (now - p.observed) * 1000 / freq : 0;
            if (p.ticks >= c.window_ticks || ms >= c.window_ms) {
                Pending copy = p;
                p.active = false;
                fn(copy);
            }
        }
    }
    void clear() {
        for (auto& p : items) p.active = false;
    }
    unsigned active() const {
        unsigned n = 0;
        for (auto& p : items) n += p.active ? 1u : 0u;
        return n;
    }
};
// Consume the exact receipt once. Returns kja_dism::WHY_OK or the refusal. A JA proposal accepted first leaves
// consumed=true.
template <class Gate> uint8_t consume(Gate& gate, const Pending& p) {
    auto& r = gate.hits[p.sequence % KJA_CB_EVENTS];
    if (r.session != p.session || r.epoch != p.epoch || r.sequence != p.sequence || r.target != p.target ||
        r.generation != p.generation || r.attacker != p.attacker)
        return kja_dism::WHY_NO_RECEIPT;
    if (r.consumed) return kja_dism::WHY_CONSUMED;
    if (p.ranged) {
        if (r.lethal || r.why != kja_dism::WHY_WEAPON || r.lat_ms >= 100) return kja_dism::WHY_RECEIPT_MISMATCH;
    } else if (!r.lethal)
        return r.why ? r.why : uint8_t(kja_dism::WHY_NOT_LANDED);
    r.consumed = true;
    return kja_dism::WHY_OK;
}
// The ledger/visual record for a K2-origin cut. Flags stay 0 (protocol), limb 0 = chosen on the K2 model.
inline kja_cut_event synth(const Pending& p, V normal) {
    kja_cut_event c{};
    c.sequence = p.sequence;
    c.host_epoch = p.epoch;
    c.target_generation = p.generation;
    c.attacker = p.attacker;
    c.target = p.target;
    c.hit_sequence = p.sequence;
    c.limb = KJA_CUT_NONE;
    c.flags = 0;
    c.kind = KJA_CB_DISMEMBER;
    c.normal = {normal.x, normal.y, normal.z};
    c.velocity = {0, 0, 0};
    c.point = {p.point.x, p.point.y, p.point.z};
    c.qpc = p.observed;
    return c;
}
// debris ----
struct Piece {
    V pos, vel, spawn, dir0, axis;
    float age = 0, spin = 0, rate = 0, ground = 0;
    bool resting = false, bounced = false, stopped = false;
    uint32_t clamped_air = 0;
};
inline float jitter(uint32_t seed, unsigned k) {
    return .8f + .4f * float(mix(seed, k) & 0xffff) / 65535.f;
} // +-20%
inline V normalize(V v, V fallback) {
    float n = std::sqrt(dot(v, v));
    return n > 1e-5f && std::isfinite(n) ? v * (1 / n) : fallback;
}
// Seconds of horizontal motion on flat ground for a piece leaving `height` above it with vertical speed vz, in units of
// the launch speed: first arc + the one bounce hop (horizontal x.6) + the friction slide (speed/6).
inline float path_time(float vz, float height, const Config& c) {
    const float g = std::max(c.gravity, .1f);
    const float vi = std::sqrt(vz * vz + 2 * g * std::max(height, 0.f));
    const float t1 = (vz + vi) / g;
    if (vi <= 1.f) return t1 + 1.f / 6.f; // too slow to bounce: slides at full speed
    return t1 + .6f * (2 * vi * c.debris_restitution / g) + .6f / 6.f;
}
// ground: the walkmesh height under the spawn point (the native adapter never spawns without one).
inline Piece spawn(V at, V outward, V push, float ground, uint32_t seed, const Config& c) {
    Piece p;
    p.pos = p.spawn = at;
    p.ground = std::min(ground, at.z);
    outward = normalize({outward.x, outward.y, 0}, {1, 0, 0});
    push = normalize({push.x, push.y, 0}, outward);
    const float a = float(mix(seed, 7) & 0xffff) / 65535.f * 6.2831853f * .25f -
                    .3927f; // +-22.5 deg spread around the outward direction
    const V o{outward.x * std::cos(a) - outward.y * std::sin(a), outward.x * std::sin(a) + outward.y * std::cos(a), 0};
    p.vel = o * (c.debris_speed * jitter(seed, 1)) + V{0, 0, c.debris_up * jitter(seed, 2)} +
            push * (c.debris_push * jitter(seed, 3));
    // Budget the horizontal speed so the whole flat-ground path ends inside .8*travel; the piece lands and settles on
    // its own instead of hitting the travel clamp in mid-air and dropping straight down.
    const float hv = std::sqrt(p.vel.x * p.vel.x + p.vel.y * p.vel.y), T = path_time(p.vel.z, at.z - p.ground, c);
    if (hv > 1e-5f && T > 0 && std::isfinite(T)) {
        const float s = std::min(1.f, .8f * c.debris_travel / (hv * T));
        p.vel.x *= s;
        p.vel.y *= s;
    }
    p.dir0 = normalize(p.vel, {1, 0, 0});
    p.axis = normalize(cross(p.dir0, {0, 0, 1}), {0, 1, 0});
    p.rate = 6 + 6 * float(mix(seed, 4) & 0xffff) / 65535.f;
    return p;
}
// The position step moves to this tick, travel clamp applied. The native adapter probes the walkmesh at exactly this
// XY, so the ground height step lands on is the height under the piece.
inline V predict(const Piece& p, float dt, const Config& c) {
    dt = std::isfinite(dt) ? std::min(std::max(dt, 0.f), .05f) : 0.f;
    V n = p.pos + p.vel * dt;
    const float hx = n.x - p.spawn.x, hy = n.y - p.spawn.y, h = std::sqrt(hx * hx + hy * hy);
    if (h > c.debris_travel) {
        const float s = c.debris_travel / h;
        n.x = p.spawn.x + hx * s;
        n.y = p.spawn.y + hy * s;
    }
    return n;
}
// ground_ok=false (no walkable face under the new XY) or a step up of more than .5 m stops horizontal motion; the piece
// then lands on the last walkable height it crossed, never below it. ground_z must be probed at predict(p,dt,c).
inline bool step(Piece& p, float dt, bool ground_ok, float ground_z, const Config& c, bool paused) {
    if (!std::isfinite(dt) || dt < 0 || !kja_dism2::finite(p.pos) || !kja_dism2::finite(p.vel)) return false;
    if (paused) return true;
    dt = std::min(dt, .05f);
    p.age += dt;
    if (p.age >= c.debris_life) return false;
    if (p.resting) return true;
    const V before = p.pos, free = p.pos + p.vel * dt;
    p.pos = predict(p, dt, c);
    p.vel.z -= c.gravity * dt;
    p.spin += p.rate * dt;
    if (p.pos.x != free.x || p.pos.y != free.y) {
        p.vel.x = p.vel.y = 0;
        p.stopped = true;
        if (free.z > p.ground + 1e-3f) ++p.clamped_air;
    } // backstop; tests require 0 airborne
    if (!ground_ok || !std::isfinite(ground_z) || ground_z > before.z + .5f) {
        p.pos.x = before.x;
        p.pos.y = before.y;
        p.vel.x = p.vel.y = 0;
        p.stopped = true;
        ground_z = p.ground;
    } else
        p.ground = ground_z;
    if (p.pos.z <= ground_z) {
        p.pos.z = ground_z;
        if (!p.bounced && p.vel.z < -1.f) {
            p.vel.z = -p.vel.z * c.debris_restitution;
            p.vel.x *= .6f;
            p.vel.y *= .6f;
            p.bounced = true;
            p.rate *= .5f;
        } else {
            p.vel.z = 0;
            const float f = std::max(0.f, 1 - 6 * dt);
            p.vel.x *= f;
            p.vel.y *= f;
            p.rate *= f;
            if (std::sqrt(p.vel.x * p.vel.x + p.vel.y * p.vel.y) < .3f) {
                p.vel = {};
                p.resting = true;
            }
        }
    }
    return true;
}
// Facing for the native direction call: tumbling while airborne, flat (z=0) once resting.
inline V facing(const Piece& p) {
    V d = p.dir0 * std::cos(p.spin) + cross(p.axis, p.dir0) * std::sin(p.spin);
    if (p.resting) d = normalize({d.x, d.y, 0}, {p.dir0.x, p.dir0.y + 1e-3f, 0});
    return normalize(d, {1, 0, 0});
}
// Recycle: index of the oldest piece when the cap is reached (never refuse a kill), or -1 when there is room.
template <class T> int recycle_index(const std::vector<T>& pieces, uint32_t cap) {
    if (pieces.size() < cap) return -1;
    int oldest = 0;
    for (size_t i = 1; i < pieces.size(); ++i)
        if (pieces[i].born < pieces[size_t(oldest)].born) oldest = int(i);
    return oldest;
}
}

// Pure, pointer-free 13m dismemberment policy shared by combat_runtime_CB01_v002.h and dism_native_DISM04_v004.h. No
// native reads, no hooks, no K2 state ownership: K2 still owns the lethal roll; this header only decides presentation
// (which limb, whether a carried weapon may travel with it, how the piece flies) and carries values between the two
// units. F1 classify: an attachment distal to the cut joint is accepted only when its child Gob IS the victim's own
// equipped right/left weapon item at the native rhand/lhand hook; the weapon's own LEAF sub-Gobs (the native lightsaber
// blade Gob at ref_hilt, 13l live.log attachpt lines 557-558) go with it; anything deeper, or more than 4 sub-Gobs,
// stays refused. F5 contact_pick: the limb whose cut joint is an ancestor-or-self of the MESHCOLL contact bone wins
// before any distance rule (deepest such joint). F6 launch: outward along the hit side (victim origin -> contact, JKA),
// hands 5.0 / arms+head 3.8 / legs+waist 2.5 m/s plus 1.5 m/s up, spin 200-400 deg/s (hands, arms, head) or 100-200
// deg/s (legs, waist). head_reserved: a head cut on a big creature (size category >= 4 or HB01 radius >= 1.0 m) needs a
// finisher (TOPSTAB01 stab from on top).
#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include <vector>
namespace kja_dism13m {
struct Config {
    bool weapon_limbs = true;        // [kja] dismember_weapon_limbs F1
    bool ledger_after_visual = true; // [kja] dismember_ledger_after_visual (corpse ledger keyed on the DISM04 result)
    bool piece_motion = true;        // [kja] dismember_piece_motion F6
    unsigned speed_pct = 100;        // [kja] dismember_piece_speed_pct F6 scale (25..200)
    bool contact_bone = true;        // [kja] dismember_contact_bone_select F5-lite
    unsigned finisher_head_size =
        4; // [kja] dismember_finisher_head_size 0 = off; appearance size category 4 = large, 5 = huge
    unsigned finisher_head_radius_cm =
        100; // [kja] dismember_finisher_head_radius_cm 0 = off; HB01 body radius (boma 120, zakkeg 180, rancor 306)
    bool tex_noop = true;      // [kja] dismember_tex_noop F2 zero-write route
    bool tex_pristine = false; // [kja] dismember_tex_pristine F2 pristine-lineage route (default OFF)
    bool throw_kills = true;   // [kja] dismember_throw_kills THROWNATIVE02 lethal returns -> K2 kill-path decision
    bool detail_log = true;    // [kja] dismember_detail_log F8 telemetry lines
};
inline Config config;

// F1: attachment classifier (values observed by the native walk; nothing here dereferences) ----
struct AttachObs {
    bool distal = false;                         // the attach Part has the cut joint as an ancestor-or-self
    bool hook_rhand = false, hook_lhand = false; // attach Part node name is exactly "rhand" / "lhand" (K2 weapon hooks)
    bool child_right_item = false,
         child_left_item = false; // child Gob == Gob of the victim's equipped slot 0x10 / 0x20 item
    bool child_deep_attachments =
        false; // the child carries > 4 sub-Gobs, a sub-Gob that carries Gobs, or an unreadable list
};
enum class Verdict : uint8_t { Proximal, CarryRight, CarryLeft, Unqualified };
constexpr Verdict classify(const AttachObs& a, bool weapon_limbs) {
    return !a.distal                              ? Verdict::Proximal
           : !weapon_limbs                        ? Verdict::Unqualified
           : a.child_deep_attachments             ? Verdict::Unqualified
           : (a.hook_rhand && a.child_right_item) ? Verdict::CarryRight
           : (a.hook_lhand && a.child_left_item)  ? Verdict::CarryLeft
                                                  : Verdict::Unqualified;
}
inline const char* verdict_name(Verdict v) {
    switch (v) {
        case Verdict::Proximal: return "proximal";
        case Verdict::CarryRight: return "carry_right";
        case Verdict::CarryLeft: return "carry_left";
        default: return "unqualified";
    }
}
// Aggregate rule over every attachment of the source Gob: safe iff nothing is unqualified and each hand carries at most
// one Gob.
struct Guard {
    bool safe = true;
    unsigned carry_right = 0, carry_left = 0, unqualified = 0;
};
inline void add(Guard& g, Verdict v) {
    if (v == Verdict::CarryRight)
        ++g.carry_right;
    else if (v == Verdict::CarryLeft)
        ++g.carry_left;
    else if (v == Verdict::Unqualified)
        ++g.unqualified;
    g.safe = !g.unqualified && g.carry_right <= 1 && g.carry_left <= 1;
}
static_assert(classify(AttachObs{}, true) == Verdict::Proximal, "proximal attachments are never the cut's business");
static_assert(classify(AttachObs{true, true, false, true, false, false}, true) == Verdict::CarryRight,
              "own right weapon at rhand travels");
static_assert(classify(AttachObs{true, false, true, false, true, false}, true) == Verdict::CarryLeft,
              "own left weapon at lhand travels");
static_assert(classify(AttachObs{true, true, false, true, false, false}, false) == Verdict::Unqualified,
              "switch off = v002 guard");
static_assert(classify(AttachObs{true, false, true, true, false, false}, true) == Verdict::Unqualified,
              "right item at the left hook is not the native case");
static_assert(classify(AttachObs{true, true, false, false, false, false}, true) == Verdict::Unqualified,
              "unknown Gob at rhand stays refused");
static_assert(classify(AttachObs{true, true, false, true, false, true}, true) == Verdict::Unqualified,
              "a weapon carrying a deep Gob tree stays refused");

// F5-lite: contact bone ancestry. Parents[i] = parent index (-1 root), DFS order not required. ----
inline int depth(const std::vector<int>& parents, int i) {
    int d = 0;
    while (i >= 0 && i < int(parents.size()) && d < 512) {
        i = parents[size_t(i)];
        ++d;
    }
    return d;
}
inline bool ancestor_or_self(const std::vector<int>& parents, int joint, int bone) {
    for (int i = bone, n = 0; i >= 0 && i < int(parents.size()) && n < 512; i = parents[size_t(i)], ++n)
        if (i == joint) return true;
    return false;
}
// joints[k] = live node index of candidate k's cut joint. Returns k of the deepest joint that is an ancestor-or-self of
// bone, else -1.
inline int contact_pick(const std::vector<int>& parents, int bone, const std::vector<int>& joints) {
    int best = -1, best_depth = -1;
    if (bone < 0 || bone >= int(parents.size())) return -1;
    for (size_t k = 0; k < joints.size(); ++k) {
        const int j = joints[k];
        if (j < 0 || !ancestor_or_self(parents, j, bone)) continue;
        const int d = depth(parents, j);
        if (d > best_depth) {
            best = int(k);
            best_depth = d;
        }
    }
    return best;
}

// head cuts on big creatures are finisher-only. Big = appearance size category >= size_min, or HB01 body radius >= radius_min.
constexpr bool big_body(int size_category, unsigned radius_cm, unsigned size_min, unsigned radius_min) {
    return (size_min != 0 && size_category >= int(size_min)) || (radius_min != 0 && radius_cm >= radius_min);
}
constexpr bool head_reserved(uint32_t limb, bool creature_family, int size_category, unsigned radius_cm,
                             unsigned size_min, unsigned radius_min, bool finisher) {
    return limb == 1 && creature_family && big_body(size_category, radius_cm, size_min, radius_min) && !finisher;
}
static_assert(head_reserved(1, true, 4, 180, 4, 100, false) && !head_reserved(1, true, 4, 180, 4, 100, true),
              "zakkeg head: finisher only");
static_assert(head_reserved(1, true, 3, 120, 4, 100, false), "boma beast (category 3, radius 120 cm): finisher only");
static_assert(!head_reserved(1, true, 3, 70, 4, 100, false), "kath hound / cannok / small boma (70 cm): every kill");
static_assert(!head_reserved(2, true, 5, 306, 4, 100, false) && !head_reserved(1, false, 5, 306, 4, 100, false),
              "limbs and humanoids unchanged");
static_assert(!head_reserved(1, true, 5, 306, 0, 0, false), "both thresholds 0 = off");
// Finisher flag of every dispatched K2 contact (TOPSTAB01 stab from on top), keyed by session + hit sequence.
struct Finisher {
    uint32_t session = 0, sequence = 0;
    bool top_stab = false, used = false;
};
inline Finisher finishers[32]{};
inline void note_finisher(uint32_t session, uint32_t sequence, bool top_stab) {
    finishers[sequence % 32] = {session, sequence, top_stab, true};
}
inline bool finisher(uint32_t session, uint32_t sequence) {
    const auto& f = finishers[sequence % 32];
    return f.used && f.session == session && f.sequence == sequence && f.top_stab;
}

// F6: launch velocity and spin (deterministic per cut) ----
constexpr uint32_t mix(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
enum : uint32_t { LimbHand = 7 }; // no hand profile exists in the DISM01 limb enum yet; kept for the table
inline float launch_speed(uint32_t limb) {
    return limb == LimbHand ? 5.0f : (limb >= 1 && limb <= 3) ? 3.8f : 2.5f;
}
inline void spin_range(uint32_t limb, float& lo, float& hi) {
    if (limb == LimbHand || (limb >= 1 && limb <= 3)) {
        lo = 200.f;
        hi = 400.f;
    } else {
        lo = 100.f;
        hi = 200.f;
    }
}
struct Launch {
    float vx = 0, vy = 0, vz = 0;
    float ax = 0, ay = 0, az = 1;
    float spin_rad = 0;
    float spin_deg = 0;
    bool fallback_dir = false;
};
// (dx,dy): victim origin -> contact point; (fx,fy): victim origin -> posed cut joint (used when the contact is on the
// axis).
inline Launch launch(uint32_t limb, float dx, float dy, float fx, float fy, uint32_t seed, unsigned pct) {
    Launch l;
    float n = std::sqrt(dx * dx + dy * dy);
    if (!(n > .05f) || !std::isfinite(n)) {
        dx = fx;
        dy = fy;
        n = std::sqrt(dx * dx + dy * dy);
        l.fallback_dir = true;
    }
    if (!(n > 1e-4f) || !std::isfinite(n)) {
        const float a = float(mix(seed) % 360u) * 0.0174532925f;
        dx = std::cos(a);
        dy = std::sin(a);
        n = 1;
    }
    dx /= n;
    dy /= n;
    const float s = launch_speed(limb) * float(pct < 25 ? 25 : pct > 200 ? 200 : pct) * .01f;
    l.vx = dx * s;
    l.vy = dy * s;
    l.vz = 1.5f;
    float lo, hi;
    spin_range(limb, lo, hi);
    const uint32_t r = mix(seed ^ 0x5bd1e995u);
    l.spin_deg = lo + (hi - lo) * float(r % 1001u) * .001f;
    l.spin_rad = l.spin_deg * 0.0174532925f;
    // Tumble outward: axis = up x outward, with a small deterministic roll component.
    float ax = -dy, ay = dx, az = (float(int(r >> 12) % 201) - 100.f) * .0025f; // |az| <= .25
    if (r & 0x10000u) {
        ax = -ax;
        ay = -ay;
    }
    const float an = std::sqrt(ax * ax + ay * ay + az * az);
    l.ax = ax / an;
    l.ay = ay / an;
    l.az = az / an;
    return l;
}

enum class Outcome : uint8_t { None, Cut, Refused };
struct Result {
    uint32_t target = 0, generation = 0;
    Outcome outcome = Outcome::None;
    char why[48]{}, joint[65]{};
};
inline Result last;
inline void reset_result() {
    last = Result{};
}
inline void set_result(uint32_t target, uint32_t generation, Outcome o, const char* why) {
    last = Result{};
    last.target = target;
    last.generation = generation;
    last.outcome = o;
    if (why) {
        const size_t n = strnlen(why, sizeof(last.why) - 1);
        memcpy(last.why, why, n);
        last.why[n] = 0;
    }
}
inline Outcome result(uint32_t target, uint32_t generation, const char*& why) {
    why = "-";
    if (last.outcome == Outcome::None || last.target != target || last.generation != generation) return Outcome::None;
    why = last.why;
    return last.outcome;
}
// status counters (DISM13M status line, logged on change only) ----
struct Stats {
    unsigned cuts = 0, refused = 0, carried = 0, copies = 0, copy_failed = 0, weapon_hidden = 0, weapon_changed = 0,
             skip_attachment = 0, skip_finisher = 0, contact_bone = 0, nearest = 0, tex_noop = 0, tex_pristine = 0,
             tex_refused = 0, ledger_skipped = 0, throw_seen = 0, throw_cut = 0, throw_refused = 0;
    bool operator==(const Stats& o) const { return std::memcmp(this, &o, sizeof(Stats)) == 0; }
};
inline Stats stats, stats_logged;
}

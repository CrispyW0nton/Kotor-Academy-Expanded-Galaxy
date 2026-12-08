#pragma once
#include "fpcut01_resume_v001.h"
#include "fp_retry_FPLAPTOP356_v001.h"
#include <cstdint>
#include <cstring>
#include "fp_viewmodel_core_FPVM01_v001.h"
#include "fp_rifle_motion_FPRIFLE01_v001.h"
#include "fp_weapon_actions_FPACTION01_v001.h"
#include "fp_run_observation_FPRUN01_v001.h"
#include "fp_authored_actions_FPACTION03_v002.h"
#include "fp_hand_shot_FPACTION03_v001.h"
#include "fp_family_intake_FPFAMILY01_v001.h"
#include "fp_feel_FP6_v001.h"
#include "fp_inputs_FP7_v001.h"
namespace kja_fpweapon {
constexpr uint32_t no_item = 0x7f000000;
inline bool present(uint32_t n) {
    return n && n != no_item;
}
inline uint32_t normalized(uint32_t n) {
    return present(n) ? n : 0;
}
inline bool resref_ok(const char* s) {
    size_t i = 0;
    for (; i < 17 && s[i]; ++i)
        if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '_')) return false;
    return i > 0 && i <= 16;
}
struct Item {
    uint32_t id = 0, base_item = 0;
    uintptr_t native_identity = 0;
    char model[17]{};
    uint8_t variation = 0, gender = 0;
    bool operator==(const Item& b) const {
        return id == b.id && base_item == b.base_item && native_identity == b.native_identity &&
               variation == b.variation && gender == b.gender && !std::memcmp(model, b.model, 17);
    }
    bool valid() const {
        return present(id) ? native_identity && resref_ok(model) : id == 0 && !native_identity && !model[0];
    }
};
struct Snapshot {
    uint64_t poll = 0, load = 0, resources = 0, appearance = 0;
    uint32_t actor = 0, area = 0;
    uintptr_t client = 0, creature = 0;
    Item hands[2]{};
    bool identity_valid() const {
        return poll && load && actor && area && client && creature && hands[0].valid() && hands[1].valid() &&
               (!present(hands[0].id) || hands[0].id != hands[1].id);
    }
    bool valid() const { return resources && identity_valid(); }
    bool same_content(const Snapshot& b) const {
        return load == b.load && resources == b.resources && appearance == b.appearance && actor == b.actor &&
               area == b.area && client == b.client && creature == b.creature && hands[0] == b.hands[0] &&
               hands[1] == b.hands[1];
    }
};
struct Frame {
    uint64_t flourish_request = 0;
    bool flourish_stationary = false;
    const kja_fpintake::Row* intake = nullptr;
    uint64_t intake_resources = 0, intake_appearance = 0;
    unsigned weapon_class[2]{};
    kja_fpaction::Input action{};
    kja_fpauthored::Event authored_draw{};
    unsigned motion_hand = 0;
    kja_fprun::Movement movement{};
    kja_fp6::Observation feel_observation{};
    kja_fp7::Observation next_observation{};
    kja_fpvm::Frame arms{};
    Snapshot equipment{};
    uint64_t poll = 0, resources = 0;
    bool drawn = false, holstered_presentation = false;
    uint64_t motion_shot = 0;
    bool motion_fresh_shot = false;
    kja_fprifle::Aim motion_aim = kja_fprifle::Aim::unavailable;
    bool visible() const {
        const auto& i = arms.id;
        return arms.visible() && (drawn || holstered_presentation) && equipment.valid() && poll == equipment.poll &&
               resources == equipment.resources && i.load == equipment.load && i.appearance == equipment.appearance &&
               i.actor == equipment.actor && i.area == equipment.area &&
               normalized(i.main_item) == equipment.hands[0].id && normalized(i.off_item) == equipment.hands[1].id;
    }
};
// Exact authored human-male pilots only. Resources and current world binding are independently qualified by the
// adapter; no family-wide/dual admission.
inline bool single_pistol_study(const Snapshot& s) {
    return s.valid() && present(s.hands[0].id) && s.hands[0].base_item == 12 &&
           !std::strcmp(s.hands[0].model, "w_blstrpstl_001") && !present(s.hands[1].id);
}
inline bool pilot_grip(const Snapshot& s) {
    return s.valid() && !present(s.hands[1].id) && present(s.hands[0].id) &&
           ((!std::strcmp(s.hands[0].model, "w_blstrrfl_001")) || single_pistol_study(s));
}
inline bool world_model_matches(const Snapshot& s, const char* name) {
    if (!pilot_grip(s) || !name) return false;
    for (unsigned i = 0; i < 17; ++i) {
        char a = s.hands[0].model[i], b = name[i];
        if (b >= 'A' && b <= 'Z') b += 32;
        if (a != b) return false;
        if (!a) return true;
    }
    return false;
}
inline void qualify_handling(const Snapshot& s, kja_fpaction::Input& in) {
    if (single_pistol_study(s)) {
        in.heat_verified = false;
        in.overheated = false;
    }
}
inline const char* handling_clip(const char* clip, bool pistol) {
    if (!clip) return nullptr;
    if (!pistol) return clip;
    if (!std::strcmp(clip, "fp_inspect")) return "fp_pst_inspect";
    if (!std::strcmp(clip, "fp_heat_in")) return "fp_pst_heat_in";
    if (!std::strcmp(clip, "fp_heat")) return "fp_pst_heat";
    if (!std::strcmp(clip, "fp_heat_out")) return "fp_pst_heat_out";
    return nullptr;
}
// Deliberately empty admission until the animator's complete native asset and contact/clip/muzzle evidence are
// hash-sealed. Filename presence is not proof. Do not bypass pilot_grip, native loaded witnesses, or the species/body
// gate.
inline bool admitted_asset(const Frame& f) {
    const auto* r = f.intake;
    return r && kja_fpintake::valid(*r) && f.equipment.valid() && kja_fpintake::matches(*r, f.equipment) &&
           f.arms.id.asset_revision == r->asset_revision && f.intake_resources &&
           f.intake_resources == f.equipment.resources && f.intake_appearance &&
           f.intake_appearance == f.equipment.appearance && f.arms.id.appearance == f.intake_appearance &&
           f.weapon_class[0] == r->weapon_class[0] && f.weapon_class[1] == r->weapon_class[1];
}
inline bool qualified_grip(const Frame& f) {
    return f.intake ? admitted_asset(f) : pilot_grip(f.equipment);
}
inline bool grip_resource(const Snapshot& s, const kja_fpintake::Row* r) {
    return r ? (kja_fpintake::valid(*r) && kja_fpintake::matches(*r, s)) : pilot_grip(s);
}
inline kja_fprun::Binding run_binding(const Frame& f) {
    if (!admitted_asset(f)) return {};
    const auto& r = *f.intake;
    return {r.family,
            {r.model[0], r.model[1]},
            {r.base[0], r.base[1]},
            r.asset_revision,
            f.equipment.resources,
            false,
            kja_fpintake::clip(r, kja_fpauthored::Action::run)};
}
// Empty until exact native, contact, species and cache evidence is sealed.
inline kja_fpauthored::Binding authored_binding(const Frame& f) {
    if (!admitted_asset(f)) return {};
    const auto& r = *f.intake;
    kja_fpauthored::Binding b;
    b.equipment = run_binding(f);
    b.revision = r.binding_revision;
    b.production_states = r.production && r.clips[unsigned(kja_fpauthored::Action::fidget)].native_verified;
    for (unsigned n = 0; n < unsigned(kja_fpauthored::Action::count); ++n) {
        b.clips[n] = r.clips[n];
        if (r.production && b.clips[n].native_verified) b.clips[n].reviewed = true;
    } // compatibility bit = available production clip.
    for (unsigned n = 0; n < unsigned(kja_fpauthored::Action::count); ++n)
        if (r.runtime.disabled_actions & (1u << n)) b.clips[n].reviewed = false;
    // Presentation durations match the native playback rate, never gameplay windows.
    for (auto a : {kja_fpauthored::Action::draw, kja_fpauthored::Action::holster})
        if (!r.runtime.authored_clock && b.clips[unsigned(a)].seconds > 0)
            b.clips[unsigned(a)].seconds = kja_fp6::handling_seconds(r.family, a, b.clips[unsigned(a)].seconds);
    b.holster_lifecycle_verified = r.holster_lifecycle;
    b.unarmed_lifecycle_verified = r.unarmed_lifecycle;
    return b;
}
inline kja_fprun::Equipment run_equipment(const Frame& f) {
    return {f.action.owner,
            {f.equipment.hands[0].model, f.equipment.hands[1].model},
            {f.equipment.hands[0].base_item, f.equipment.hands[1].base_item},
            f.arms.id.asset_revision,
            f.equipment.resources};
}
enum class Result { hidden, created, drawn, deferred, fault, prepared };
template <class Ops> class Owner {
    Ops& ops;
    Frame key{};
    bool held = false, poisoned = false;
    Frame failed_create_{};
    bool create_blocked_ = false, recovered_create_ = false;
    uint64_t create_failed_frame_ = 0;
    template <class T> static auto retryable(T& o, int) -> decltype(o.retryable_create(), bool()) {
        return o.retryable_create();
    }
    template <class T> static bool retryable(T&, long) { return false; }

public:
    explicit Owner(Ops& o) : ops(o) {}
    Owner(const Owner&) = delete;
    Owner& operator=(const Owner&) = delete;
    bool faulted() const { return poisoned; }
    bool owns_storage() const { return held; }
    Result hide() {
        if (poisoned) return Result::fault;
        if (!held) return Result::hidden;
        auto r = ops.destroy();
        if (r == kja_fpvm::Cleanup::deferred) return Result::deferred;
        if (r == kja_fpvm::Cleanup::fault) {
            poisoned = true;
            return Result::fault;
        }
        held = false;
        key = {};
        return Result::hidden;
    }
    bool matches(const Frame& f) const {
        return !poisoned && held && f.visible() && qualified_grip(f) && key.intake == f.intake &&
               key.arms.id == f.arms.id && key.equipment.same_content(f.equipment);
    }
    // Preparation must happen before native world traversal. It never renders.
    uint64_t recovered_create_frame() const { return recovered_create_ ? create_failed_frame_ : 0; }
    Result prepare(const Frame& f, uint64_t simulation_frame = 0) {
        recovered_create_ = false;
        if (poisoned) return Result::fault;
        if (!f.visible() || !qualified_grip(f)) return hide();
        if (held &&
            (key.intake != f.intake || !(key.arms.id == f.arms.id) || !key.equipment.same_content(f.equipment))) {
            auto r = hide();
            if (r != Result::hidden) return r;
        }
        bool same_failed_identity = false;
        if (create_blocked_) {
            // The adapter already proved disposal of the empty scene. Only a new simulation frame may reattempt this identity.
            const auto& a = failed_create_.equipment;
            const auto& b = f.equipment;
            same_failed_identity = failed_create_.arms.id == f.arms.id && a.client == b.client &&
                                   a.creature == b.creature && a.hands[0] == b.hands[0] && a.hands[1] == b.hands[1];
            if (same_failed_identity && !kja_fpcut01::next_clean_create_frame(create_failed_frame_, simulation_frame))
                return Result::deferred;
            create_blocked_ = false;
        }
        if (!held) {
            held = true;
            key = f;
            if (!ops.create(f)) {
                if (retryable(ops, 0)) {
                    held = false;
                    key = {};
                    failed_create_ = f;
                    create_blocked_ = true;
                    create_failed_frame_ = simulation_frame;
                    return Result::deferred;
                }
                poisoned = true;
                return Result::fault;
            }
            recovered_create_ = same_failed_identity;
            return Result::created;
        }
        return Result::prepared;
    }
    // The downstream HUD consumer cannot create a scene after world masking.
    Result draw_prepared(const Frame& f) {
        if (poisoned) return Result::fault;
        if (!matches(f)) return hide();
        if (!ops.draw(f, f.arms.paused ? 0.f : (f.arms.dt > .1f ? .1f : f.arms.dt))) {
            poisoned = true;
            return Result::fault;
        }
        return Result::drawn;
    }
    Result tick(const Frame& f) {
        const auto p = prepare(f);
        if (p != Result::created && p != Result::prepared) return p;
        const auto d = draw_prepared(f);
        return d == Result::drawn && p == Result::created ? Result::created : d;
    }
};
// Portable execution-order fixture also used by the native adapter. Once any create/attach/detach/delete call fails, do
// not retry or destroy the parent.
template <class API> class Pair {
    API& api;
    uintptr_t gob[2]{};
    bool poisoned = false, started = false;

public:
    explicit Pair(API& a) : api(a) {}
    Pair(const Pair&) = delete;
    Pair& operator=(const Pair&) = delete;
    bool faulted() const { return poisoned; }
    uintptr_t owned(unsigned n) const { return !poisoned && n < 2 ? gob[n] : 0; }
    bool create(const Snapshot& s) {
        if (poisoned || started || !s.valid()) return false;
        started = true;
        for (unsigned n = 0; n < 2; ++n)
            if (present(s.hands[n].id)) {
                gob[n] = api.add(s.hands[n].model);
                if (!gob[n] || !api.attach(gob[n], n ? "lhand" : "rhand")) {
                    poisoned = true;
                    return false;
                }
            }
        return true;
    }
    kja_fpvm::Cleanup clear() {
        if (poisoned) return kja_fpvm::Cleanup::fault;
        for (int n = 1; n >= 0; --n)
            if (gob[n]) {
                if (!api.detach(gob[n]) || !api.remove(gob[n])) {
                    poisoned = true;
                    return kja_fpvm::Cleanup::fault;
                }
                gob[n] = 0;
            }
        started = false;
        return kja_fpvm::Cleanup::done;
    }
    void quarantine() { poisoned = true; }
};
}

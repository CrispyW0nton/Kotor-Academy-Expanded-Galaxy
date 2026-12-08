#pragma once
// No hides or rollback.
#include <array>
#include <cstdint>
#include <set>
#include <map>
#include <string>
#include <vector>
#include <sstream>
#include <limits>
namespace kja_race_bmin {
struct Package {
    std::string species, variant, marker_label;
    int marker = -1;
    std::array<int, 6> attributes{};
    std::array<int, 8> skills{};
    std::vector<int> feats;
    bool enabled = false;
};
struct Binding {
    std::string label, species, sex, model, source, revision;
    bool approved = false, retired = false;
};
struct BindingPolicy {
    std::map<std::string, std::set<std::string>> allowed_revisions, shipping_sexes;
    std::set<std::string> sources, refused_models;
};
struct Data {
    BindingPolicy policy;
    std::vector<Package> packages;
    std::vector<Binding> bindings;
    std::set<std::string> armed_species;
    // Must come from independent integrator qualification, never packet claims.
    bool digests_verified = false, allocations_qualified = false;
};
struct Snapshot {
    uint32_t actor = 0, area = 0;
    int row = -1, hp = 0, max_hp = 0, level = 0, fp = 0;
    std::string label, variant;
    bool controlled = false; // integrator also proves row is PC-only
    std::array<int, 6> attributes{};
    std::array<int, 8> skills{};
};
struct Frame {
    uint64_t epoch = 0;
    bool game_thread = false, exact_exe = false;
    std::string module;
};
struct Config {
    bool enabled = false, native_ready = false;
};
struct Step {
    std::string kind;
    int index = 0, expected = 0, observed = 0;
    bool observed_valid = false, attempted = false, already_owned = false;
};
struct Telemetry {
    std::string action = "skip", result = "refused", reason = "disabled", species, variant, marker_label, row_label;
    uint64_t epoch = 0;
    int row = -1, marker = -1, vm_depth = -1;
    std::array<int, 6> expected_attrs{}, observed_attrs{};
    std::array<int, 8> expected_skills{}, observed_skills{};
    bool delta_observed = false, marker_attempted = false, marker_observed = false;
    int hp_before = 0, hp_after = 0, max_hp_before = 0, max_hp_after = 0, fp_before = 0, fp_after = 0;
    std::vector<Step> steps;
};
inline std::string format(const Telemetry& t) {
    std::ostringstream s;
    s << "RACE01-PKG " << t.action << " epoch=" << t.epoch << " row=" << t.row << ":" << t.row_label
      << " species=" << t.species << " variant=" << t.variant << " marker=" << t.marker_label << ":" << t.marker
      << " result=" << t.result << " reason=" << t.reason << " vm_depth=" << t.vm_depth
      << " marker_attempted=" << t.marker_attempted << " marker_observed=" << t.marker_observed;
    s << " attrs_expected=";
    for (int n : t.expected_attrs) s << n << ",";
    s << " attrs_observed=";
    if (t.delta_observed) {
        for (int n : t.observed_attrs) s << n << ",";
    } else
        s << "unknown";
    s << " skills_expected=";
    for (int n : t.expected_skills) s << n << ",";
    s << " skills_observed=";
    if (t.delta_observed) {
        for (int n : t.observed_skills) s << n << ",";
    } else
        s << "unknown";
    if (t.delta_observed)
        s << " hp=" << t.hp_before << ":" << t.hp_after << " max_hp=" << t.max_hp_before << ":" << t.max_hp_after
          << " fp=" << t.fp_before << ":" << t.fp_after;
    else
        s << " hp=unknown max_hp=unknown fp=unknown";
    s << " spell_uses=unobserved(native_833)";
    for (const auto& x : t.steps)
        s << " step=" << x.kind << ":" << x.index << ":expected=" << x.expected
          << ":observed=" << (x.observed_valid ? std::to_string(x.observed) : "unknown") << ":attempted=" << x.attempted
          << ":already_owned=" << x.already_owned;
    return s.str();
}
struct Engine {
    virtual ~Engine() = default;
    virtual bool idle(int& depth) = 0;
    virtual bool snapshot(Snapshot&) = 0;
    virtual bool has_feat(uint32_t, int, bool&) = 0;
    virtual bool grant(uint32_t, int) = 0;
    virtual bool adjust(uint32_t, bool /*skill*/, int, int) = 0;
};
inline bool valid_data(const Data& d) {
    if (!d.digests_verified || !d.allocations_qualified || d.packages.size() != 69) return false;
    std::set<int> markers;
    std::set<std::string> labels, keys;
    for (const auto& p : d.packages) {
        if (p.marker < 0 || p.marker > 32767 || !markers.insert(p.marker).second ||
            p.marker_label != "kja_race_" + p.species + "_" + p.variant ||
            !keys.insert(p.species + "/" + p.variant).second ||
            (p.variant != "guardian" && p.variant != "sentinel" && p.variant != "consular"))
            return false;
    }
    for (const auto& p : d.packages) {
        std::set<int> feats;
        for (int f : p.feats)
            if (f < 0 || f > 32767 || markers.count(f) || !feats.insert(f).second) return false;
        for (const char* v : {"guardian", "sentinel", "consular"})
            if (!keys.count(p.species + "/" + v)) return false;
    }
    for (const auto& b : d.bindings) {
        const auto revisions = d.policy.allowed_revisions.find(b.species);
        const auto sexes = d.policy.shipping_sexes.find(b.species);
        if (b.label.empty() || !labels.insert(b.label).second || !b.approved || b.retired ||
            (b.sex != "M" && b.sex != "F") || !d.policy.sources.count(b.source) || b.model.empty() ||
            b.model == "kja_dv_hf01" || d.policy.refused_models.count(b.model) ||
            d.policy.refused_models.count(b.label) || b.revision.empty() || !keys.count(b.species + "/guardian") ||
            revisions == d.policy.allowed_revisions.end() || !revisions->second.count(b.revision) ||
            sexes == d.policy.shipping_sexes.end() || !sexes->second.count(b.sex))
            return false;
    }
    for (const auto& k : d.armed_species) {
        bool enabled = false;
        for (const auto& p : d.packages)
            if (p.species == k) enabled = enabled || p.enabled;
        const auto sexes = d.policy.shipping_sexes.find(k);
        if (!enabled || k == "human" || sexes == d.policy.shipping_sexes.end() || sexes->second.empty()) return false;
        for (const auto& sex : sexes->second) {
            bool bound = false;
            if (sex != "M" && sex != "F") return false;
            for (const auto& b : d.bindings)
                if (b.species == k && b.sex == sex) bound = true;
            if (!bound) return false;
        }
    }
    return true;
}
inline bool same_actor(const Snapshot& a, const Snapshot& b) {
    return a.controlled && b.controlled && a.actor == b.actor && a.area == b.area && a.row == b.row &&
           a.label == b.label && a.variant == b.variant;
}
inline int modifier(int x) {
    return x >= 10 ? (x - 10) / 2 : -((11 - x) / 2);
}
class Runtime {
    bool busy_ = false, poisoned_ = false;

public:
    bool poisoned() const { return poisoned_; }
    Telemetry apply(const Config& cfg, const Data& data, const Frame& frame, Engine& e) {
        Telemetry t;
        t.epoch = frame.epoch;
        auto end = [&](const char* why, const char* action = "skip", const char* result = "refused") {
            t.reason = why;
            t.action = action;
            t.result = result;
            return t;
        };
        if (!cfg.enabled) return end("disabled");
        if (poisoned_ || busy_) return end("quarantined", "refuse");
        if (!cfg.native_ready) return end("native_not_ready", "refuse");
        if (!frame.game_thread || !frame.exact_exe || !frame.epoch || frame.module != "101per")
            return end("context", "refuse");
        if (!valid_data(data)) return end("bindings", "refuse");
        struct Guard {
            bool& b;
            Guard(bool& v) : b(v) { b = true; }
            ~Guard() { b = false; }
        } guard(busy_);
        try {
            if (!e.idle(t.vm_depth) || t.vm_depth != 0) return end("vm_busy");
            Snapshot initial;
            if (!e.snapshot(initial) || !initial.controlled || !initial.actor) return end("identity", "refuse");
            t.row = initial.row;
            t.row_label = initial.label;
            t.variant = initial.variant;
            const Binding* binding = nullptr;
            for (const auto& b : data.bindings)
                if (b.label == initial.label) binding = &b;
            if (!binding) return end("unbound");
            t.species = binding->species;
            if (t.species == "human") return end("human");
            if (!data.armed_species.count(t.species)) return end("species_off");
            const Package* package = nullptr;
            for (const auto& p : data.packages)
                if (p.species == t.species && p.variant == initial.variant) package = &p;
            if (!package) return end("class");
            if (!package->enabled) return end("species_off");
            t.marker = package->marker;
            t.marker_label = package->marker_label;
            t.expected_attrs = package->attributes;
            t.expected_skills = package->skills;
            // Every persistent marker, including disabled species and other classes.
            for (const auto& p : data.packages) {
                bool owned = false;
                if (!e.has_feat(initial.actor, p.marker, owned)) return end("ownership", "refuse");
                if (owned) return end("marker", "skip", "ok");
            }
            Snapshot desired = initial;
            for (size_t i = 0; i < 6; ++i) {
                const int64_t x = int64_t(initial.attributes[i]) + package->attributes[i];
                if (initial.attributes[i] < 3 || initial.attributes[i] > 30 || x < 3 || x > 30)
                    return end("range", "refuse");
                desired.attributes[i] = int(x);
            }
            for (size_t i = 0; i < 8; ++i) {
                const int64_t x = int64_t(initial.skills[i]) + package->skills[i];
                if (initial.skills[i] < -20 || initial.skills[i] > 29 || x < -20 || x > 29)
                    return end("range", "refuse");
                desired.skills[i] = int(x);
            }
            const int con_mod = modifier(desired.attributes[2]) - modifier(initial.attributes[2]);
            if (initial.level < 1 || initial.level > 255 || initial.hp < 1 ||
                (con_mod < 0 && int64_t(initial.hp) <= -int64_t(con_mod) * initial.level))
                return end("hp");
            Snapshot before;
            if (!e.snapshot(before) || !same_actor(initial, before) || before.attributes != initial.attributes ||
                before.skills != initial.skills || before.hp != initial.hp || before.level != initial.level)
                return end("changed", "refuse");
            t.hp_before = initial.hp;
            t.max_hp_before = initial.max_hp;
            t.fp_before = initial.fp;
            // Allocate telemetry before the commit marker; retain attempted steps even if an adapter throws.
            t.steps.reserve(14 + package->feats.size());
            auto observe = [&](const Snapshot& s) {
                t.delta_observed = true;
                t.hp_after = s.hp;
                t.max_hp_after = s.max_hp;
                t.fp_after = s.fp;
                for (size_t i = 0; i < 6; ++i) t.observed_attrs[i] = s.attributes[i] - initial.attributes[i];
                for (size_t i = 0; i < 8; ++i) t.observed_skills[i] = s.skills[i] - initial.skills[i];
            };
            auto failed = [&](const char* why) {
                poisoned_ = true;
                return end(why, "apply", "partial");
            };
            // A dispatch failure may already have mutated. Never retry, never invert.
            t.marker_attempted = true;
            bool marker_dispatch = e.grant(initial.actor, package->marker), owned = false;
            bool marker_read = e.has_feat(initial.actor, package->marker, owned);
            t.marker_observed = marker_read && owned;
            if (!marker_dispatch || !t.marker_observed) return failed("marker_readback");
            Snapshot expected = initial;
            for (int kind = 0; kind < 2; ++kind) {
                const int count = kind ? 8 : 6;
                for (int i = 0; i < count; ++i) {
                    const int delta = kind ? package->skills[size_t(i)] : package->attributes[size_t(i)];
                    if (!delta) continue;
                    Snapshot pre;
                    if (!e.snapshot(pre) || !same_actor(initial, pre) || pre.attributes != expected.attributes ||
                        pre.skills != expected.skills)
                        return failed("changed");
                    Step pending;
                    pending.kind = kind ? "skill" : "attribute";
                    pending.index = i;
                    pending.expected = delta;
                    pending.attempted = true;
                    t.steps.push_back(pending);
                    Step& step = t.steps.back();
                    const bool ok = e.adjust(initial.actor, kind != 0, i, delta);
                    Snapshot after;
                    const bool read = e.snapshot(after) && same_actor(initial, after);
                    if (read) {
                        step.observed_valid = true;
                        step.observed = kind ? after.skills[size_t(i)] - pre.skills[size_t(i)]
                                             : after.attributes[size_t(i)] - pre.attributes[size_t(i)];
                        observe(after);
                    } else
                        t.delta_observed = false;
                    if (kind)
                        expected.skills[size_t(i)] += delta;
                    else
                        expected.attributes[size_t(i)] += delta;
                    if (!ok || !read || after.attributes != expected.attributes || after.skills != expected.skills)
                        return failed("delta_readback");
                    if (!kind && i == 2 && int64_t(after.hp) != int64_t(pre.hp) + after.max_hp - pre.max_hp)
                        return failed("hp_readback");
                }
            }
            for (int feat : package->feats) {
                Snapshot pre;
                if (!e.snapshot(pre) || !same_actor(initial, pre) || pre.attributes != expected.attributes ||
                    pre.skills != expected.skills)
                    return failed("changed");
                bool has = false;
                Step pending;
                pending.kind = "feat";
                pending.index = feat;
                pending.expected = 1;
                t.steps.push_back(pending);
                Step& step = t.steps.back();
                if (!e.has_feat(initial.actor, feat, has)) return failed("feat_query");
                step.already_owned = has;
                bool ok = true;
                if (!has) {
                    step.attempted = true;
                    ok = e.grant(initial.actor, feat);
                }
                step.observed_valid = e.has_feat(initial.actor, feat, has);
                step.observed = has ? 1 : 0;
                if (!ok || !step.observed_valid || !has) return failed("feat_readback");
            }
            Snapshot final;
            if (!e.snapshot(final) || !same_actor(initial, final) || final.attributes != desired.attributes ||
                final.skills != desired.skills) {
                t.delta_observed = false;
                return failed("final_readback");
            }
            observe(final);
            if (!e.idle(t.vm_depth) || t.vm_depth != 0) return failed("vm_cleanup");
            return end("complete", "apply", "ok");
        } catch (...) {
            if (t.marker_attempted) {
                poisoned_ = true;
                return end("exception", "apply", "partial");
            }
            return end("exception", "refuse");
        }
    }
};
// Read-only MODRT observer. Area/load boundary invalidates pending work, even in 101PER.
struct Scheduler {
    uint32_t seen = 0, area = 0;
    uint64_t epoch = 0;
    bool pending = false, initialized = false;
    bool observe(uint32_t engages, uint32_t current_area, uint64_t current_epoch, const std::string& module,
                 bool loading, bool& dropped) {
        dropped = false;
        if (!initialized) {
            initialized = true;
            area = current_area;
        }
        if (loading || current_area != area || module != "101per") {
            dropped = pending;
            pending = false;
            area = current_area;
        }
        if (engages != seen) {
            seen = engages;
            if (!loading && module == "101per") {
                pending = true;
                epoch = current_epoch;
            }
        }
        return pending;
    }
};
} // namespace kja_race_bmin

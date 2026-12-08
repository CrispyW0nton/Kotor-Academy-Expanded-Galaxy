#pragma once
// Preserve the signed no-head sentinel for fullbody identities. Distinguish stable loaded saves from an active load at
// training. Original SOURCE-ONLY policy. No offsets, hooks, native class writes or wire ABI. Requires
// EGPROFILE01_v002's actual policy header in the private build candidate.
#include "campaign_profile_EGPROFILE01_v001.h"
#include <array>
#include <string>
#include <algorithm>
#include <cstdint>
#include <vector>

namespace kja_k1cc {
enum class BaseClass : unsigned { Soldier = 0, Scout = 1, Scoundrel = 2 };
struct Context {
    std::string campaign, profile, module, area, original_module, protagonist, new_game_token;
    bool loaded = false, vm_idle = false, load_in_progress = false;
};
inline bool selected(const kja_egprofile::Profile& p, const Context& c) {
    return p.bound() && p.campaign() == "k1" && c.campaign == p.campaign() && c.profile == p.profile_hash() &&
           !c.protagonist.empty();
}
inline bool creation(const kja_egprofile::Profile& p, const Context& c) {
    return selected(p, c) && !c.loaded && !c.new_game_token.empty() && c.module == "001ebo" && c.area == "m01aa" &&
           c.original_module == "end_m01aa";
}
// This guard requires readback from a separate, qualified PRE-calculation seed adapter. It does not claim that such an
// adapter has been supplied.
inline bool seed_readback(const kja_egprofile::Profile& p, const Context& c, unsigned selected_class,
                          unsigned actual_class, unsigned level, bool calculations_started) {
    return creation(p, c) && !calculations_started && selected_class <= 2 && actual_class == selected_class &&
           level == 1;
}
struct Identity {
    unsigned version = 1, sex = 0;
    std::string campaign, profile, catalog, logical_recipe, species, head_model, hair_key;
    std::array<unsigned char, 8> choices{};
    int appearance = -1, head = -1, portrait = -1;
    bool fullbody = false;
};
inline bool identity_bound(const kja_egprofile::Profile& p, const Identity& i, const std::string& catalog) {
    return i.version == 1 && p.bound() && i.campaign == "k1" && p.campaign() == i.campaign &&
           i.profile == p.profile_hash() && kja_egprofile::hex64(i.catalog) && i.catalog == catalog &&
           !i.logical_recipe.empty() && !i.species.empty() && i.sex <= 1 && i.appearance >= 0 && i.appearance < 32768 &&
           i.portrait >= 0 && (i.fullbody ? i.head == -1 : i.head >= 0 && i.head < 1024);
}
inline bool reveal_actor(const std::string& tag) {
    // Tag membership is only one check; captured-spawn/site authentication is mandatory.
    return tag == "DarthRevan";
}
struct ClassEntry {
    unsigned id = 0, level = 0;
};
struct TrainingIntent {
    std::string owner = "K1FIX01_v002", operation;
    unsigned jedi = 0;
    uint64_t xp_before = 0, xp_target = 0;
    // Intent only: K1FIX01 owns the one journaled native award/readback path.
};
inline bool training_intent(const kja_egprofile::Profile& p, const Context& c, const std::string& actor,
                            const std::vector<ClassEntry>& classes, unsigned path, uint64_t xp, uint64_t threshold,
                            const std::string& operation, TrainingIntent& result) {
    if (!selected(p, c) || c.load_in_progress || !c.vm_idle || actor != c.protagonist || c.module != "danm13" ||
        c.original_module != "danm13" || path < 1 || path > 3 || operation.empty())
        return false;
    if (classes.size() != 1 || classes[0].id > 2 || !classes[0].level) return false;
    bool base = false;
    for (const auto& k : classes) {
        if (k.id >= 3 && k.id <= 5) return false;
        if (k.id <= 2 && k.level) base = true;
    }
    if (!base) return false;
    TrainingIntent draft;
    draft.operation = operation;
    draft.jedi = path == 1 ? 3 : path == 2 ? 5 : 4;
    draft.xp_before = xp;
    draft.xp_target = std::max(xp, threshold);
    result = draft;
    return true;
}
// Integrator obligations: full logical-identity resolver, atomic native seed, persistent save transaction,
// hair/C4/body/portrait/costume readback. Never set EGPROFILE QualifiedAdapterMask merely because this header compiles.

// Bridges to qualified native owners, not native implementations. These hosts deliberately have no default
// implementation or capability switch.
enum class SeedResult { refused, ready, quarantined };
struct SeedHost {
    virtual ~SeedHost() = default;
    // Must authenticate exact EXE/whole hook set, UI thread, fresh creator token, protagonist, effective K1 rules and
    // BEFORE ANY ability/skill/feat calculation.
    virtual bool pre_calculation(const kja_egprofile::Profile&, const Context&) = 0;
    // Own a whole native transaction (class + all dependent creation state).
    virtual bool seed_atomic(BaseClass) = 0;
    virtual bool readback(std::vector<ClassEntry>&, bool& calculations_started) = 0;
    virtual void quarantine() = 0; // abort this creator; never continue a partial seed
};
inline SeedResult seed_native_class(const kja_egprofile::Profile& p, const Context& c, unsigned choice,
                                    SeedHost& host) {
    // Context.module/area/original_module here are the VERIFIED creation target, not a claim that Endar has already
    // loaded at the class screen.
    if (!kja_k1cc::creation(p, c) || choice > 2 || !host.pre_calculation(p, c)) return SeedResult::refused;
    if (!host.seed_atomic(static_cast<BaseClass>(choice))) {
        host.quarantine();
        return SeedResult::quarantined;
    }
    std::vector<ClassEntry> actual;
    bool started = true;
    if (!host.readback(actual, started) || actual.size() != 1 ||
        !kja_k1cc::seed_readback(p, c, choice, actual[0].id, actual[0].level, started)) {
        host.quarantine();
        return SeedResult::quarantined;
    }
    return SeedResult::ready;
}
struct RevealIdentity {
    Identity identity;
    std::string outfit_key;
};
struct RevealSite {
    std::string target, source, tag, spawn_template;
    std::uint64_t spawn_generation = 0;
};
inline bool same_reveal_identity(const RevealIdentity& a, const RevealIdentity& b) {
    const auto& x = a.identity;
    const auto& y = b.identity;
    return a.outfit_key == b.outfit_key && x.version == y.version && x.sex == y.sex && x.campaign == y.campaign &&
           x.profile == y.profile && x.catalog == y.catalog && x.logical_recipe == y.logical_recipe &&
           x.species == y.species && x.head_model == y.head_model && x.hair_key == y.hair_key &&
           x.choices == y.choices && x.appearance == y.appearance && x.head == y.head && x.portrait == y.portrait &&
           x.fullbody == y.fullbody;
}
struct RevealHost {
    virtual ~RevealHost() = default;
    // Resolve captured CreateObject result from this exact k_scene_start call, not GetObjectByTag alone; verify
    // module/script/callsite, lifetime, source protagonist/save/profile/catalog and generation, before conversation.
    virtual bool authenticate(const kja_egprofile::Profile&, const Context&, const RevealSite&) = 0;
    virtual bool apply_atomic(const RevealSite&, const RevealIdentity&) = 0;
    virtual bool readback(const RevealSite&, RevealIdentity&) = 0;
    virtual void quarantine(const RevealSite&) = 0;
};
inline bool reveal_native_identity(const kja_egprofile::Profile& p, const Context& c, const std::string& catalog,
                                   const RevealSite& site, const RevealIdentity& identity, RevealHost& host) {
    if (!kja_k1cc::selected(p, c) || c.load_in_progress || site.target.empty() || site.source != c.protagonist ||
        site.target == site.source || !site.spawn_generation || !kja_k1cc::reveal_actor(site.tag) ||
        site.spawn_template != (identity.identity.sex == 0 ? "n_darthrevan001" : "n_darthrevan003") ||
        identity.outfit_key.empty() || !kja_k1cc::identity_bound(p, identity.identity, catalog) ||
        !host.authenticate(p, c, site))
        return false;
    RevealIdentity observed;
    if (!host.apply_atomic(site, identity) || !host.readback(site, observed) ||
        !kja_k1cc::same_reveal_identity(identity, observed)) {
        host.quarantine(site);
        return false;
    }
    return true;
}
struct TrainingKey {
    std::string campaign, profile, save, protagonist, operation;
    unsigned path = 0;
};
enum class TrainingRecovery { absent, complete, refused };
struct TrainingHost {
    virtual ~TrainingHost() = default;
    // Requires a verified campaign/save/protagonist-bound durable journal and exact K2 AddMultiClass/XP/party ABI.
    // Reject alternate/competing award owners.
    virtual bool authenticate(const TrainingKey&, const Context&) = 0;
    // Consult the bound journal BEFORE the fresh non-Jedi guard. A pending award may already have added the Jedi class,
    // even at level zero. Complete means reconciled/read back/committed, not merely found a row.
    virtual TrainingRecovery recover(const TrainingKey&, unsigned expected_jedi) = 0;
    // Must journal pending BEFORE dispatch; native readback/interrupt recovery, replay detection and exclusion of the
    // standalone unjournaled route live here.
    virtual bool dispatch_journaled(const TrainingKey&, const TrainingIntent&, const char*) = 0;
};
inline bool train_native_once(const kja_egprofile::Profile& p, const Context& c, const TrainingKey& key,
                              const std::vector<ClassEntry>& classes, unsigned path, std::uint64_t xp,
                              std::uint64_t threshold, TrainingHost& host) {
    if (!kja_k1cc::selected(p, c) || c.load_in_progress || !c.vm_idle || c.module != "danm13" ||
        c.original_module != "danm13" || path < 1 || path > 3 || key.path != path || key.campaign != c.campaign ||
        key.profile != c.profile || key.protagonist != c.protagonist || key.save.empty() || key.operation.empty() ||
        !host.authenticate(key, c))
        return false;
    const unsigned jedi = path == 1 ? 3u : path == 2 ? 5u : 4u;
    const auto recovered = host.recover(key, jedi);
    if (recovered == TrainingRecovery::complete) return true;
    if (recovered != TrainingRecovery::absent) return false;
    TrainingIntent intent;
    if (!kja_k1cc::training_intent(p, c, key.protagonist, classes, path, xp, threshold, key.operation, intent))
        return false;
    return host.dispatch_journaled(key, intent, "k_pdan_makejedi");
}
// No grants/filter for K1 are added here. K2 native learned powers and forms remain owned by force_DROIDWHEEL01, FORM02
// and SABERFORMS01. Effective providers and legitimate learning progression still require native/profile verification.

} // namespace kja_k1cc

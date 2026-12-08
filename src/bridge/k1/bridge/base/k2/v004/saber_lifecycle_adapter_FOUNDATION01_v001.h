#pragma once
// Integrator-owned RACE lifecycle composition. No hook, native address, engine call, catalog acceptance or
// qualification is created by this adapter.
#include "chargen_lifecycle_RACE01UI_v001.h"

namespace kja_saber_lifecycle {
namespace cc = kja_chargen_choices;
namespace life = kja_chargen_lifecycle;
struct Qualification {
    uint64_t serial = 0;
    bool accepted = false;
};
using CompetingWriter = bool (*)(void*);

// Consumer is the existing SABER01b Consumer/PersistenceIO pair. Its native backend retains exact-image, VM, resources,
// globalcat and marker readbacks. The legacy SABERGUI02 g_apply writer must be inactive for the entire lifetime of a
// dispatch. Callbacks and this binding must outlive Lifecycle.
template <class Consumer> class Binding {
    Consumer& consumer_;
    life::Lifecycle* owner_ = nullptr;
    Qualification qualification_{};
    void* legacy_context_ = nullptr;
    CompetingWriter legacy_ = nullptr;
    cc::SaberDesign external_{};
    uint64_t external_epoch_ = 0, prepared_epoch_ = 0, prepared_token_ = 0;
    uint32_t prepared_player_ = 0x7f000000u;
    bool ready_ = false;
    bool allowed() const {
        return ready_ && qualification_.accepted && qualification_.serial && owner_ && owner_->qualified() && legacy_ &&
               !legacy_(legacy_context_);
    }
    void clear() {
        external_ = {};
        external_epoch_ = prepared_epoch_ = prepared_token_ = 0;
        prepared_player_ = 0x7f000000u;
    }
    static bool pre(void* p, const life::FinalSnapshot& final, cc::ChargenChoices& draft) {
        auto& s = *static_cast<Binding*>(p);
        if (!s.allowed()) return false;
        if (draft.saber.valid) return true;  // another accepted field owner already supplied this tuple
        if (!s.external_.valid) return true; // no design is an optional choice, not an invented default
        if (s.external_epoch_ != final.epoch || draft.session_epoch != final.epoch) return false;
        auto candidate = draft;
        candidate.saber = s.external_;
        if (!cc::well_formed(candidate)) return false;
        draft = candidate;
        return true;
    }
    static void before(void* p, const life::EngageContext& c) {
        auto& s = *static_cast<Binding*>(p);
        s.prepared_epoch_ = s.prepared_token_ = 0;
        s.prepared_player_ = 0x7f000000u;
        if (!s.allowed() || !c.session_epoch || !c.token || c.loaded_save || !c.safe || !c.protagonist ||
            c.module != "101per" || !c.player_id || c.player_id == 0x7f000000u)
            return;
        s.prepared_epoch_ = c.session_epoch;
        s.prepared_token_ = c.token;
        s.prepared_player_ = c.player_id;
    }
    static bool receive(void* p, const cc::ChargenChoices& choices) {
        auto& s = *static_cast<Binding*>(p);
        const auto current = s.owner_ ? s.owner_->current_engage() : nullptr;
        if (!s.allowed() || !current || !s.prepared_epoch_ || !s.prepared_token_ ||
            choices.session_epoch != s.prepared_epoch_ || current->session_epoch != s.prepared_epoch_ ||
            current->token != s.prepared_token_ || current->player_id != s.prepared_player_ || current->loaded_save ||
            !current->safe || !current->protagonist || current->module != "101per")
            return false;
        return s.consumer_.apply(choices);
    }
    static void after(void* p, const cc::Delivery&) { static_cast<Binding*>(p)->clear(); }
    static void drop(void* p, const char*) { static_cast<Binding*>(p)->clear(); }

public:
    explicit Binding(Consumer& consumer) : consumer_(consumer) {}
    Binding(const Binding&) = delete;
    Binding& operator=(const Binding&) = delete;
    bool attach(life::Lifecycle& owner, const Qualification& q, void* legacy_context, CompetingWriter legacy) {
        if (!q.accepted || !q.serial || !owner.qualified() || owner.owner().armed() || !legacy ||
            legacy(legacy_context))
            return false;
        if (owner_ && (owner_ != &owner || legacy_ != legacy || legacy_context_ != legacy_context ||
                       q.serial < qualification_.serial))
            return false;
        if (!owner.owner().subscribe(cc::Consumer::saber, this, &receive)) return false;
        owner_ = &owner;
        qualification_ = q;
        legacy_ = legacy;
        legacy_context_ = legacy_context;
        ready_ = false;
        ready_ = owner.add_pre_arm(this, &pre, cc::Consumer::saber) && owner.add_before_engage(this, &before) &&
                 owner.add_after_engage(this, &after) && owner.add_invalidate(this, &drop);
        return ready_;
    }
    // The external GUI's owner supplies a value-only design bound to the exact final RACE epoch. Never infer this epoch
    // from a module or GUI pointer.
    bool stage_external(uint64_t epoch, const cc::SaberDesign& design) {
        if (!allowed() || !epoch || owner_->owner().epoch() != epoch || owner_->owner().armed()) return false;
        cc::ChargenChoices probe;
        probe.valid = true;
        probe.session_epoch = epoch;
        probe.saber = design;
        if (!design.valid || !cc::well_formed(probe)) return false;
        external_ = design;
        external_epoch_ = epoch;
        return true;
    }
    void revoke() {
        qualification_.accepted = false;
        ready_ = false;
        clear();
    }
    bool ready() const { return allowed(); }
    bool has_external() const { return external_.valid; }
};
}

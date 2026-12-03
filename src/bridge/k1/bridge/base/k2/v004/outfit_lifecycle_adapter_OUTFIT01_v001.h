#pragma once
// OUTFIT01a S3. C010-CUT: PARTIAL until Claude's live pass.
// No engine observer, hook, provenance minting, finish call or per-frame grant.
#include "outfit_grant_OUTFIT01_v005.h"
#include "chargen_axis_outfit_OUTFIT01_v004.h"
#include "chargen_lifecycle_RACE01UI_v001.h"

namespace kja_outfit_lifecycle {
namespace cc = kja_chargen_choices;
namespace grant = kja_outfit_grant;

// These are EXTERNAL attestations, not an INI flag or a MODRT epoch. RACE01-UI
// owns their issuance/revocation. The adapter cannot establish native provenance.
enum class Contract { full_lifecycle, c010_owner_polled };
struct Qualification {
    Contract contract = Contract::full_lifecycle;
    uint64_t serial = 0;
    bool accepted = false;
};
// Transient value snapshot of the owner's current_engage(). No native pointers.
// token belongs to the producer; the adapter neither creates nor increments it.
struct Dispatch {
    uint64_t epoch = 0, token = 0;
    uint32_t player = grant::invalid_object;
    const char* module = "";
    bool protagonist = false, safe = false, loaded_save = false;
};
enum class Drop { load, new_game, abort, menu, refused, qualification_lost, delivered };

// Service must expose the existing grant-v005 contract: subscribe(owner,bool),
// prepare(Event), after_dispatch(), subsequent_engage(Event), cancel_or_load().
// Both registered objects must outlive the producer. No copying or moving.
template<class Service> class Adapter {
    Service& service_;
    cc::ChoiceHandoff* owner_ = nullptr;
    Qualification qualification_{};
    grant::Mode mode_ = grant::Mode::off;
    uint64_t staged_epoch_ = 0;
    bool subscribed_ = false, prepared_ = false;

    bool matches(const Qualification& q) const {
        return subscribed_ && qualification_.accepted && q.accepted && q.serial &&
            q.serial == qualification_.serial && q.contract == qualification_.contract;
    }
    static grant::Event event(const Dispatch& d) {
        return {true,d.loaded_save,d.protagonist,d.safe,d.epoch,d.player,d.module};
    }
public:
    explicit Adapter(Service& service) : service_(service) {}
    Adapter(const Adapter&) = delete;
    Adapter& operator=(const Adapter&) = delete;
    Adapter(Adapter&&) = delete;
    Adapter& operator=(Adapter&&) = delete;

    // Binding ruling LIFECYCLE-OWNER v002 section 3 overrides the old requested
    // "finish then subscribe" order: ChoiceHandoff refuses subscriptions armed.
    // Call on a qualified game-thread frame BEFORE finish; never from DllMain.
    // configuration is the same frozen config used by the grant service.
    bool subscribe(cc::ChoiceHandoff& owner, const Qualification& q,
                   const grant::Config& configuration) {
        if (!q.accepted || !q.serial || !configuration.enabled ||
            (configuration.mode != grant::Mode::wake && configuration.mode != grant::Mode::ebonhawk) || owner.armed()) return false;
        if (q.contract != Contract::full_lifecycle && q.contract != Contract::c010_owner_polled) return false;
        // Explicit reduced c010 mode: the owner implements the finish wrapper,
        // save-load poll, VM-idle deferral and L1-L9. Pending Ebon Hawk is forbidden.
        if (q.contract == Contract::c010_owner_polled && configuration.mode != grant::Mode::wake) return false;
        if (subscribed_) {
            if (owner_ != &owner || mode_ != configuration.mode || q.contract != qualification_.contract) return false;
            if (!qualification_.accepted && q.serial > qualification_.serial) {
                qualification_ = q; return true; // external owner requalified, same retained subscription
            }
            return matches(q);
        }
        if (!service_.subscribe(owner, true)) return false;
        owner_ = &owner; qualification_ = q; mode_ = configuration.mode; subscribed_ = true;
        return true;
    }

    // Called by add_pre_arm AFTER final validation and identity binding. Writes
    // only an empty outfit field; never edits appearance/head allocation or saber.
    // The owner stages draft under the same epoch, calls native finish, then
    // owner.finish(epoch, external_token). This adapter does none of those calls.
    kja_outfit_axis::LegacyResult pre_arm(cc::ChargenChoices& draft,
                                        const kja_outfit_axis::LegacyFinal& final,
                                        const Qualification& q) {
        staged_epoch_ = 0;
        service_.after_dispatch(); prepared_ = false;
        if (!matches(q) || !owner_ || owner_->armed() || owner_->epoch() != draft.session_epoch)
            return kja_outfit_axis::LegacyResult::rejected;
        // Work transactionally so refusal cannot publish a partially filled tuple.
        auto candidate = draft;
        const auto result = kja_outfit_axis::stage_legacy_outfit(candidate, final);
        if (result == kja_outfit_axis::LegacyResult::rejected || !grant::fallback_id(candidate.outfit_id))
            return kja_outfit_axis::LegacyResult::rejected;
        draft = candidate; staged_epoch_ = draft.session_epoch;
        return result;
    }

    // add_before_engage: only inside the owner's eligible, VM-idle dispatch.
    // A false result leaves this consumer unprepared; the producer can still
    // dispatch the other consumers. Native safe/identity checks remain in v005.
    bool before_engage(const Dispatch& d, const Qualification& q) {
        service_.after_dispatch(); prepared_ = false;
        if (!matches(q) || !owner_ || !owner_->armed() || !d.epoch || !d.token ||
            d.epoch != staged_epoch_ || owner_->staged().session_epoch != d.epoch ||
            d.loaded_save || !d.safe || !d.protagonist || !grant::object_valid(d.player) ||
            !grant::module_is(d.module,"101per")) return false;
        prepared_ = service_.prepare(event(d));
        return prepared_;
    }

    // add_after_engage: MUST run even when a consumer refuses or throws. The
    // producer clears its epoch before callbacks; do not read owner.epoch here.
    // Owner delivery invalidation must follow callbacks, not erase preparation
    // between before_engage and ChoiceHandoff::engage's receive callback.
    void after_dispatch() {
        service_.after_dispatch(); prepared_ = false; staged_epoch_ = 0;
        // Wake-only c010 never keeps even a refused consumer's pending choice.
        if (qualification_.contract == Contract::c010_owner_polled) service_.cancel_or_load();
    }

    // add_later_engage: actual edges only, never every frame. The producer carries
    // the saved generation separately, because ChoiceHandoff consumed its epoch.
    void subsequent_engage(const Dispatch& d, const Qualification& q) {
        service_.after_dispatch(); prepared_ = false;
        if (d.loaded_save) { invalidate(Drop::load); return; }
        if (!matches(q) || !d.epoch || !d.token) return;
        service_.subsequent_engage(event(d));
    }

    // add_invalidate for EVERY owner drop. RACE01-UI invalidates ChoiceHandoff;
    // this clears ONLY outfit state. No menu/load observer belongs in this file.
    void invalidate(Drop reason) {
        service_.cancel_or_load(); prepared_ = false; staged_epoch_ = 0;
        if (reason == Drop::qualification_lost) qualification_.accepted = false;
    }
    bool subscribed() const { return subscribed_; }
    bool prepared() const { return prepared_; }
};

// Concrete binding to the actual RACE01-UI lifecycle ABI that landed during S3.
// It never calls prepare_finish/finish_returned/tick or set_qualified: those are
// the lifecycle owner's responsibility. Registration failures leave callbacks
// inert and are retryable BEFORE arming; the owner's List::add is idempotent.
template<class Service> class Binding {
    Adapter<Service> adapter_;
    kja_chargen_lifecycle::Lifecycle* lifecycle_ = nullptr;
    Qualification qualification_{};
    bool ready_ = false;
    Qualification current() const {
        auto q = qualification_;
        q.accepted = ready_ && q.accepted && lifecycle_ && lifecycle_->qualified();
        return q;
    }
    static Dispatch context(const kja_chargen_lifecycle::EngageContext& c) {
        return {c.session_epoch,c.token,c.player_id,c.module.c_str(),c.protagonist,c.safe,c.loaded_save};
    }
    static bool pre(void* p, const kja_chargen_lifecycle::FinalSnapshot& f, cc::ChargenChoices& draft) {
        auto& b = *static_cast<Binding*>(p);
        if (!b.ready_) return true;
        // Unowned native rows have no outfit selection; they must not prevent
        // SABER01b's independently valid field from being handed off.
        if (!draft.outfit_id && (!f.recipe_owned || f.body_type != 'B')) return true;
        const auto sex = f.sex == 0 ? kja_outfit::Sex::male :
            (f.sex == 1 ? kja_outfit::Sex::female : kja_outfit::Sex::unsupported);
        if(!draft.outfit_id && !kja_outfit_axis::legacy_id(f.recipe_modelb,sex)) {
            // Keep the selected appearance and independent saber field. This
            // grant path cannot yet supply this wardrobe item; expose that gap.
            b.unresolved_epoch_=f.epoch;b.unresolved_model_=f.recipe_modelb;
            if(b.log){char text[256];std::snprintf(text,sizeof text,
                "OUTFIT01 selected grant pending epoch=%llu modelb=%s reason=resolver_unqualified appearance_retained=1",
                static_cast<unsigned long long>(f.epoch),f.recipe_modelb.c_str());b.log(text);}
            return true;
        }
        kja_outfit_axis::LegacyFinal final{f.epoch,f.exported_row,f.recipe_row,
            f.recipe_owned,f.committable,f.final_validated,f.body_type,sex,f.recipe_modelb,f.loaded_modelb};
        return b.adapter_.pre_arm(draft,final,b.current()) != kja_outfit_axis::LegacyResult::rejected;
    }
    static void before(void* p, const kja_chargen_lifecycle::EngageContext& c) {
        auto& b = *static_cast<Binding*>(p);
        if (b.ready_) b.adapter_.before_engage(context(c),b.current());
    }
    static void after(void* p, const cc::Delivery&) { static_cast<Binding*>(p)->adapter_.after_dispatch(); }
    static void later(void* p, const kja_chargen_lifecycle::EngageContext& c) {
        auto& b = *static_cast<Binding*>(p);
        if (b.ready_) b.adapter_.subsequent_engage(context(c),b.current());
    }
    static void drop(void* p, const char*) {
        // Ordinary owner invalidation does not revoke the process qualification.
        // Native external qualification withdrawal uses revoke(), below.
        static_cast<Binding*>(p)->adapter_.invalidate(Drop::abort);
    }
public:
    void(*log)(const char*)=nullptr;
    uint64_t unresolved_epoch_=0;std::string unresolved_model_;
    explicit Binding(Service& service) : adapter_(service) {}
    Binding(const Binding&) = delete; Binding& operator=(const Binding&) = delete;
    bool attach(kja_chargen_lifecycle::Lifecycle& owner, const Qualification& q, const grant::Config& config) {
        if (q.contract != Contract::c010_owner_polled || !owner.qualified() || !q.accepted || !q.serial ||
            (lifecycle_ && lifecycle_ != &owner)) return false;
        if (!adapter_.subscribe(owner.owner(),q,config)) return false;
        lifecycle_ = &owner; qualification_ = q; ready_ = false;
        ready_ = owner.add_pre_arm(this,&pre) && owner.add_before_engage(this,&before) &&
            owner.add_after_engage(this,&after) && owner.add_later_engage(this,&later) && owner.add_invalidate(this,&drop);
        return ready_;
    }
    void revoke() { ready_ = false; adapter_.invalidate(Drop::qualification_lost); }
    bool ready() const { return ready_; }
};

#if defined(_MSC_VER) && defined(_M_IX86) && !defined(OUTFIT01_PURE_ONLY)
// Ready to bind to RACE01-UI's listeners when its native lifecycle lands.
// Inclusion alone performs no registration, resource lookup or game call.
inline Adapter<kja_outfit_grant_native::Service> adapter{kja_outfit_grant_native::service};
// Choose this concrete binding OR the manual adapter, never both registrations.
inline Binding<kja_outfit_grant_native::Service> binding{kja_outfit_grant_native::service};
#endif
} // namespace kja_outfit_lifecycle

#pragma once
// UI lifecycle ABI 1. Game-thread, synchronous, process-local only. PARTIAL until integrator L1-L9. No hooks, native
// pointers dereferenced, global/save writes, or consumer implementation here.
#include "chargen_choices_RACE01UI_v001.h"
#include <cstdio>
#include <utility>

namespace kja_chargen_lifecycle {
using namespace kja_chargen_choices;
constexpr unsigned abi_version = 1;
struct IdentityKey {
    uintptr_t creature = 0, stats = 0, descriptor = 0;
    uint32_t actor = 0;
    bool same(const IdentityKey& b) const {
        return creature == b.creature && stats == b.stats && descriptor == b.descriptor && actor == b.actor;
    }
    bool valid() const { return creature && stats && descriptor && actor != 0x7f000000u; }
};
struct Binding {
    IdentityKey key;
    int row = -1, portrait = -1;
    bool same(const Binding& b) const { return key.same(b.key) && row == b.row && portrait == b.portrait; }
};
// Value-only superset of OUTFIT01a LegacyFinal. Sex: native 0 male, 1 female, otherwise unsupported. No dependency on
// the consumer's headers.
struct FinalSnapshot {
    uint64_t epoch = 0;
    Binding binding;
    int exported_row = -1, recipe_row = -1, sex = -1;
    bool recipe_owned = false, committable = false, final_validated = false;
    char body_type = 0;
    std::string recipe_modelb, loaded_modelb;
};
struct EngageContext {
    uint64_t session_epoch = 0, token = 0;
    uint32_t player_id = 0x7f000000u;
    std::string module;
    bool protagonist = false, safe = false, loaded_save = false;
};
struct Frame {
    uint32_t engages_before = 0, engages_after = 0, player_id = 0x7f000000u;
    std::string module;
    bool qualified = false, save_load = false, vm_idle = false, protagonist = false, safe = false;
};
using PreArmFn = bool (*)(void*, const FinalSnapshot&, ChargenChoices&);
using EngageFn = void (*)(void*, const EngageContext&);
using AfterFn = void (*)(void*, const Delivery&);
using InvalidateFn = void (*)(void*, const char*);
using PreviewFn = void (*)(void*, const PreviewContext&);
template <class Fn> class List {
    struct Entry {
        void* context = nullptr;
        Fn fn = nullptr;
    };
    std::array<Entry, 8> entries_{};
    unsigned count_ = 0;

public:
    bool add(void* context, Fn fn) {
        if (!fn) return false;
        for (unsigned i = 0; i < count_; ++i)
            if (entries_[i].context == context && entries_[i].fn == fn) return true;
        if (count_ == entries_.size()) return false;
        entries_[count_++] = {context, fn};
        return true;
    }
    template <class... Args> void fire(Args&&... args) const {
        const auto copy = entries_;
        const auto n = count_;
        for (unsigned i = 0; i < n; ++i) copy[i].fn(copy[i].context, std::forward<Args>(args)...);
    }
};
class Lifecycle {
    ChoiceHandoff& choices_;
    Binding staged_binding_{}, last_binding_{};
    ChargenChoices last_committed_{};
    struct Value {
        std::string key;
        int value = 0;
    };
    std::vector<Value> last_values_;
    uint64_t counter_ = 0, token_ = 0, prepared_epoch_ = 0;
    bool qualified_ = false, pending_ = false, save_seen_ = false, loaded_since_ = false, dispatching_ = false;
    unsigned wait_frames_ = 0;
    EngageContext current_{};
    struct ArmEntry {
        void* context = nullptr;
        PreArmFn fn = nullptr;
        Consumer field = Consumer::outfit;
    };
    std::array<ArmEntry, 8> pre_arm_{};
    unsigned arms_ = 0;
    List<EngageFn> before_, later_;
    List<AfterFn> after_;
    List<InvalidateFn> invalidates_;
    List<PreviewFn> rebuild_;
    static bool same_saber(const SaberDesign& a, const SaberDesign& b) {
        return a.form == b.form && a.hilt1 == b.hilt1 && a.hilt2 == b.hilt2 && a.colour1 == b.colour1 &&
               a.colour2 == b.colour2 && a.valid == b.valid;
    }
    void clear_commit() {
        last_committed_ = {};
        last_binding_ = {};
        last_values_.clear();
    }
    void drop(const char* reason, bool keep_commit = false) {
        const auto epoch = choices_.epoch();
        choices_.invalidate();
        staged_binding_ = {};
        token_ = prepared_epoch_ = 0;
        pending_ = false;
        wait_frames_ = 0;
        if (!keep_commit) clear_commit();
        invalidates_.fire(reason);
        if (epoch && log) {
            char b[256];
            std::snprintf(b, sizeof(b), "RACE01-UI choices dropped epoch=%llu reason=%s",
                          static_cast<unsigned long long>(epoch), reason);
            log(b);
        }
    }

public:
    void (*log)(const char*) = nullptr;
    explicit Lifecycle(ChoiceHandoff& choices) : choices_(choices) {}
    Lifecycle(const Lifecycle&) = delete;
    Lifecycle& operator=(const Lifecycle&) = delete;
    ChoiceHandoff& owner() { return choices_; }
    bool qualified() const { return qualified_; }
    bool pending_dispatch() const { return pending_; }
    uint64_t token() const { return token_; }
    const EngageContext* current_engage() const { return dispatching_ ? &current_ : nullptr; }
    const Binding& staged_binding() const { return staged_binding_; }
    bool add_pre_arm(void* p, PreArmFn fn, Consumer field = Consumer::outfit) {
        if (dispatching_ || choices_.armed() || !fn || field == Consumer::race) return false;
        for (unsigned i = 0; i < arms_; ++i)
            if (pre_arm_[i].context == p && pre_arm_[i].fn == fn) return pre_arm_[i].field == field;
        if (arms_ == pre_arm_.size()) return false;
        pre_arm_[arms_++] = {p, fn, field};
        return true;
    }
    bool add_before_engage(void* p, EngageFn fn) { return !dispatching_ && !choices_.armed() && before_.add(p, fn); }
    bool add_after_engage(void* p, AfterFn fn) { return !dispatching_ && !choices_.armed() && after_.add(p, fn); }
    bool add_later_engage(void* p, EngageFn fn) { return !dispatching_ && !choices_.armed() && later_.add(p, fn); }
    bool add_invalidate(void* p, InvalidateFn fn) {
        return !dispatching_ && !choices_.armed() && invalidates_.add(p, fn);
    }
    bool add_before_rebuild(void* p, PreviewFn fn) { return !dispatching_ && !choices_.armed() && rebuild_.add(p, fn); }
    void before_rebuild(const PreviewContext& c) { rebuild_.fire(c); }
    void invalidate(const char* reason) { drop(reason); }
    // Native SEH can leave the synchronous dispatcher before its normal cleanup. Close the eligibility window
    // explicitly; never expose a stale current_engage.
    void abort_dispatch(const char* reason) {
        dispatching_ = false;
        current_ = {};
        qualified_ = false;
        drop(reason);
    }
    void set_qualified(bool q) {
        qualified_ = q;
        if (!q && (choices_.armed() || prepared_epoch_)) drop("unqualified");
    }
    uint64_t portrait_begin(const Binding& b) {
        drop("portrait_begin", true);
        if (!last_binding_.same(b)) clear_commit();
        return choices_.begin();
    }
    void restore_provider_values(ExtraAxisHost& host, const RowChoice& row) {
        if (!last_committed_.valid) return;
        // Registration order is significant: Saber Form changes later domains.
        for (int i = 0; i < host.size(); ++i) {
            auto p = host.provider(row_axis_count + i);
            for (const auto& v : last_values_)
                if (v.key == p->key() && host.count(row_axis_count + i) > v.value && v.value >= 0) {
                    p->set(v.value);
                    host.sync(row);
                    break;
                }
        }
    }
    bool committed(const Binding& b, const ExtraAxisHost& host) {
        if (!choices_.staged().valid || !b.key.valid()) return false;
        staged_binding_ = last_binding_ = b;
        last_committed_ = choices_.staged();
        last_values_.clear();
        for (int i = 0; i < host.size(); ++i) {
            auto p = host.provider(row_axis_count + i);
            last_values_.push_back({p->key(), p->current()});
        }
        return true;
    }
    bool portrait_restore(const Binding& b, const char* reason) {
        drop(reason, true);
        if (!last_committed_.valid || !last_binding_.same(b)) {
            clear_commit();
            return false;
        }
        auto c = last_committed_;
        c.session_epoch = choices_.begin();
        if (!choices_.stage(c)) {
            drop("restore_failed");
            return false;
        }
        staged_binding_ = b;
        return true;
    }
    // Called after final native validation and before original FinishCharacterGeneration.
    bool prepare_finish(const FinalSnapshot& f) {
        if (dispatching_) {
            drop("refinish");
            return false;
        }
        if (choices_.armed()) {
            drop("refinish");
            return false;
        }
        clear_commit();
        if (!qualified_) {
            drop("unqualified");
            return false;
        }
        if (!f.final_validated) {
            drop("finish_refusal");
            return false;
        }
        if (!choices_.staged().valid || !f.epoch || f.epoch != choices_.epoch() || !staged_binding_.same(f.binding)) {
            drop("creature_mismatch");
            return false;
        }
        ChargenChoices draft = choices_.staged();
        for (unsigned i = 0; i < arms_; ++i) {
            const auto prior = draft;
            const auto& e = pre_arm_[i];
            if (!e.fn(e.context, f, draft)) {
                drop("pre_arm_refusal");
                return false;
            }
            const bool common = draft.version == prior.version && draft.session_epoch == prior.session_epoch &&
                                draft.valid == prior.valid && draft.variant == prior.variant;
            const bool owned =
                e.field == Consumer::outfit
                    ? ((!prior.outfit_id || draft.outfit_id == prior.outfit_id) && same_saber(draft.saber, prior.saber))
                    : (draft.outfit_id == prior.outfit_id &&
                       (!prior.saber.valid || same_saber(draft.saber, prior.saber)));
            if (!common || !owned || !well_formed(draft)) {
                drop("pre_arm_ownership");
                return false;
            }
        }
        if (!choices_.stage(draft)) {
            drop("restage_failed");
            return false;
        }
        prepared_epoch_ = f.epoch;
        return true;
    }
    bool finish_returned(bool normal, bool probes_ok, bool saved) {
        clear_commit();
        if (!prepared_epoch_) return false;
        if (!normal || !probes_ok || !qualified_) {
            drop(normal ? "probe_fault" : "finish_fault");
            return false;
        }
        save_seen_ = saved;
        loaded_since_ = saved;
        if (saved) {
            drop("save_load");
            return false;
        }
        if (counter_ == std::numeric_limits<uint64_t>::max()) {
            drop("token_exhausted");
            return false;
        }
        token_ = ++counter_;
        const auto epoch = prepared_epoch_;
        prepared_epoch_ = 0;
        if (!choices_.finish(epoch, token_)) {
            drop("arm_failed");
            return false;
        }
        if (log) {
            char b[256];
            std::snprintf(b, sizeof(b), "RACE01-UI choices armed epoch=%llu token=%llu row=%d creature=%u",
                          static_cast<unsigned long long>(epoch), static_cast<unsigned long long>(token_),
                          staged_binding_.row, staged_binding_.key.actor);
            log(b);
        }
        return true;
    }
    Delivery tick(const Frame& f) {
        Delivery d;
        if (dispatching_) return d;
        set_qualified(f.qualified);
        if (!qualified_) return d;
        if (f.save_load && !save_seen_) {
            loaded_since_ = true;
            drop("save_load");
        }
        save_seen_ = f.save_load;
        const bool edge = f.engages_before != f.engages_after;
        if (pending_ && f.module != "101per") {
            drop("module_boundary");
            return d;
        }
        if (choices_.armed() && !f.module.empty() && f.module != "001ebo" && f.module != "101per") {
            const std::string why = "module=" + f.module;
            drop(why.c_str());
            return d;
        }
        if (edge) {
            if (choices_.armed()) {
                if (f.module == "101per" && !loaded_since_ && !f.save_load)
                    pending_ = true;
                else if (f.module != "001ebo") {
                    const std::string why = "module=" + f.module;
                    drop(why.c_str());
                    return d;
                }
            } else {
                EngageContext c{0, 0, f.player_id, f.module, f.protagonist, f.safe, loaded_since_ || f.save_load};
                later_.fire(c);
                return d;
            }
        }
        if (!pending_ || !choices_.armed()) return d;
        if (!f.vm_idle || !f.safe || !f.protagonist || f.player_id == 0x7f000000u) {
            ++wait_frames_;
            return d;
        }
        current_ = {choices_.epoch(), token_, f.player_id, "101per", true, true, false};
        dispatching_ = true;
        before_.fire(current_);
        // A before listener may invalidate. Never hand a replaced tuple to consumers.
        if (choices_.armed() && choices_.epoch() == current_.session_epoch)
            d = choices_.engage("101per", token_, true, false);
        if (d.handed) {
            after_.fire(d);
            if (log) {
                char b[768];
                const auto& c = d.choices;
                std::snprintf(
                    b, sizeof(b),
                    "RACE01-UI choices handed epoch=%llu variant=%s outfit=%u saber=%u.%s.%u.%s.%u attempted=0x%02x succeeded=0x%02x wait_frames=%u",
                    static_cast<unsigned long long>(c.session_epoch), c.variant.c_str(), c.outfit_id,
                    unsigned(c.saber.form), c.saber.hilt1.c_str(), unsigned(c.saber.colour1), c.saber.hilt2.c_str(),
                    unsigned(c.saber.colour2), unsigned(d.attempted), unsigned(d.succeeded), wait_frames_);
                log(b);
            }
        }
        dispatching_ = false;
        current_ = {};
        drop("delivery");
        return d;
    }
};
} // namespace kja_chargen_lifecycle

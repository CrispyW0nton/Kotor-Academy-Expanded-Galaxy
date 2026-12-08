#pragma once
// Quest editor and persist-only transaction. Reuses SABERGUI02's actual UI model/catalog. Does not
// create/consume/destroy items or change original design. Native ShowUpgradeScreen/carrier adapter and finalizer remain
// required.
#include "saber_gui_core_SABERGUI02_v001.h"
#include <new>

namespace kja_sbr2 {
using kja_sabergui::Catalog;
using kja_sabergui::Design;
using kja_sabergui::StepModel;
using kja_sabergui::StepView;
using kja_sabergui::GlobalValue;

enum class State : int {
    idle = 0,
    requested = 1,
    acknowledged = 2,
    editing = 3,
    committed = 4,
    cancelled = 5,
    built = 6,
    closed = 7
};
enum class Disposition { unresolved, keep, retire, destroy };
enum class Result {
    ready,
    disabled,
    invalid_state,
    stale_session,
    missing_parts,
    missing_carrier,
    decision_pending,
    invalid_design,
    io_failed,
    staged,
    cancelled,
    finalize_required,
    already_built
};
struct Snapshot {
    // valid includes expected globalcat Name/type declarations for ALL SBR2 rows, retail handler pins, the exact owned
    // carrier, and an idle VM session.
    bool valid = false, enabled = false, parts = false, carrier_owned = false;
    State state = State::idle;
    // Host load_generation changes on every PrepareSaveLoad, not just module change.
    uint64_t load_generation = 0;
    uint32_t pc = 0, carrier = 0;
    Disposition disposition = Disposition::unresolved;
};
inline bool editable(State s) {
    return s == State::requested || s == State::acknowledged || s == State::editing;
}
inline Result eligibility(const Snapshot& s) {
    if (!s.valid || !s.enabled) return Result::disabled;
    if (s.state == State::built || s.state == State::closed) return Result::already_built;
    if (s.state == State::committed) return Result::finalize_required;
    if (!editable(s.state)) return Result::invalid_state;
    if (!s.parts) return Result::missing_parts;
    if (!s.pc || !s.carrier || !s.carrier_owned) return Result::missing_carrier;
    return Result::ready;
}
inline bool same_session(const Snapshot& a, const Snapshot& b) {
    return a.load_generation == b.load_generation && a.pc == b.pc && a.carrier == b.carrier;
}
// Positive-only write list. Never forwards global_plan's original KJA_SBR_* or 003EBO_PC_* entries: only the numeric
// mirror is copied to the NEW namespace.
inline bool design_plan(const Catalog& cat, const Design& d, std::vector<GlobalValue>& out) {
    std::vector<GlobalValue> old;
    out.clear();
    if (!kja_sabergui::global_plan(cat, d, old)) return false;
    static const char* source[5] = {"KJA_SBR_TYPE", "KJA_SBR_H1", "KJA_SBR_H2", "KJA_SBR_COL1", "KJA_SBR_COL2"};
    static const char* target[5] = {"KJA_SBR2_TYPE", "KJA_SBR2_H1", "KJA_SBR2_H2", "KJA_SBR2_COL1", "KJA_SBR2_COL2"};
    for (int i = 0; i < 5; ++i) {
        bool found = false;
        for (const auto& v : old)
            if (v.name == std::string(source[i])) {
                if (v.is_string || v.number < 0 || v.number > 127) return false;
                out.push_back({target[i], false, v.number, {}});
                found = true;
                break;
            }
        if (!found) {
            out.clear();
            return false;
        }
    }
    return true;
}
// Adapter requirements: read_snapshot, set_number(name,value), get_number(name,out). Calls must execute on the idle
// retail VM within one frame, with no save/load or script dispatch interleaving. A successful setter alone never counts
// as success.
template <class IO> bool verified(IO& io, const char* name, int value) {
    int read = -1;
    return io.set_number(name, value) && io.get_number(name, read) && read == value;
}
class Editor {
    const Catalog& cat_;
    StepModel model_;
    Snapshot opened_{};
    bool active_ = false;

public:
    explicit Editor(const Catalog& cat) : cat_(cat), model_(cat) {}
    template <class IO> Result open(IO& io, const Design& old_design) {
        const Snapshot s = io.read_snapshot();
        const Result r = eligibility(s);
        if (r != Result::ready) return r;
        // The adapter acknowledges the exact carrier before creating the panel.
        if (s.state == State::requested && !verified(io, "KJA_SBR2_STATE", int(State::acknowledged)))
            return Result::io_failed;
        if (!verified(io, "KJA_SBR2_STATE", int(State::editing))) return Result::io_failed;
        opened_ = s;
        opened_.state = State::editing;
        // Reconstruct the model so cancel from a previous save cannot seed this one.
        model_.~StepModel();
        new (&model_) StepModel(cat_);
        std::vector<kja_sabergui::Item> items;
        if (old_design.valid && kja_sabergui::resolve(cat_, old_design, items)) model_.seed(old_design);
        model_.open(-1);
        active_ = true;
        return Result::ready;
    }
    StepModel* controls() { return active_ ? &model_ : nullptr; }
    StepView view() const { return model_.view(); }
    bool active() const { return active_; }
    void load_reset() {
        active_ = false;
        opened_ = Snapshot{};
    }
    template <class IO> Result cancel(IO& io) {
        if (!active_) return Result::invalid_state;
        const Snapshot now = io.read_snapshot();
        if (!same_session(opened_, now)) {
            load_reset();
            return Result::stale_session;
        }
        if (now.state != State::editing) return Result::invalid_state;
        // State 5 requests the NSS cancellation path to remove ONLY its carrier; no inventory mutation here, and no
        // completed design marker is written.
        if (!verified(io, "KJA_SBR2_STATE", int(State::cancelled))) return Result::io_failed;
        model_.cancel();
        active_ = false;
        return Result::cancelled;
    }
    template <class IO> Result accept(IO& io) {
        if (!active_) return Result::invalid_state;
        const Snapshot now = io.read_snapshot();
        if (!same_session(opened_, now)) {
            load_reset();
            return Result::stale_session;
        }
        const Result r = eligibility(now);
        if (r != Result::ready) return r;
        if (now.state != State::editing) return Result::invalid_state;
        if (now.disposition == Disposition::unresolved) return Result::decision_pending;
        std::vector<GlobalValue> plan;
        if (!design_plan(cat_, model_.current(), plan)) return Result::invalid_design;
        // Partial new-design writes remain state3; safe retry writes all five again. No consumer may act until the
        // final marker4 verifies. If its write result is uncertain, do not auto-retry: next read returns
        // finalize_required.
        for (const auto& v : plan)
            if (!verified(io, v.name, v.number)) return Result::io_failed;
        if (!verified(io, "KJA_SBR2_STATE", int(State::committed))) return Result::io_failed;
        model_.ok();
        active_ = false;
        return Result::staged;
    }
};
} // namespace kja_sbr2

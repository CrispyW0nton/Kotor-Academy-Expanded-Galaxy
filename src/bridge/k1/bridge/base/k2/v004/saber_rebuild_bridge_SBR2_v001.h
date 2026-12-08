#pragma once
// Connect native panel results to the verified new-design transaction at an idle frame. No default invocation: full
// quest/VM adapter and finalizer are prerequisites.
#include "saber_rebuild_core_SBR2_v001.h"
#include "saber_rebuild_route_SBR2_v001.h"
namespace kja_sbr2 {
template <class IO> Result apply_preview_result(IO& io, const Catalog& cat, const kja_sbr2_route::Result& draft) {
    const Snapshot s = io.read_snapshot();
    const auto& r = draft.request;
    if (!s.valid || !s.enabled) return Result::disabled;
    if (s.load_generation != r.load_generation || s.pc != r.pc || s.carrier != r.carrier) return Result::stale_session;
    if (s.state == State::committed) return Result::finalize_required;
    if (s.state == State::built || s.state == State::closed) return Result::already_built;
    if (s.state != State::acknowledged && s.state != State::editing) return Result::invalid_state;
    if (draft.outcome == kja_sbr2_route::Outcome::cancelled) {
        // Cancel still works if the player no longer has all required parts.
        if (!s.carrier_owned) return Result::missing_carrier;
        return verified(io, "KJA_SBR2_STATE", int(State::cancelled)) ? Result::cancelled : Result::io_failed;
    }
    if (draft.outcome != kja_sbr2_route::Outcome::accepted) return Result::invalid_state;
    if (s.disposition == Disposition::unresolved) return Result::decision_pending;
    const Result allowed = eligibility(s);
    if (allowed != Result::ready) return allowed;
    std::vector<GlobalValue> plan;
    if (!design_plan(cat, draft.design, plan)) return Result::invalid_design;
    Editor editor(cat);
    const Result opened = editor.open(io, draft.design);
    if (opened != Result::ready) return opened;
    return editor.accept(io);
}
} // namespace kja_sbr2

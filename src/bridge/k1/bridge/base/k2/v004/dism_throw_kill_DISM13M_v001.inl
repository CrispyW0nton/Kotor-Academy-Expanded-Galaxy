// Saber-throw kills into the K2 kill-path decision. Included by native/bridge_root_registration_JR01_v001.cpp right
// after throw_trace_native_THROWNATIVE02_v001.h (same anonymous namespace); called on the game thread immediately
// BEFORE kja_throw_trace::tick, which retires completed records (13l: the record of a return at frame N is retired at
// frame N+1, live.log trace=1 21933 -> 21934). Read-only on the diagnostic ledger (needs [kja] throw_trace=1, as 13l
// ships); every decision happens later in combat_stream.throw_tick. [kja] dismember_throw_kills=0 turns it off. A
// return counts only when K2's own OnApplyDamage took the target from hp > 0 to hp <= 0 and the effect creator is the
// record's caster (the player at queue time).
inline void dism13m_harvest_throw_kills() {
    if (!kja_dism13m::config.throw_kills || !kja_throw_trace::enabled || kja_throw_trace::faulted) return;
    for (const auto& r : kja_throw_trace::ledger.records) {
        if (!r.used) continue;
        for (unsigned i = 0; i < r.scheduled && i < 3; ++i) {
            const auto& h = r.hits[i];
            if (h.returned && h.hp_valid && h.hp_before > 0 && h.hp_after <= 0 && h.creator == r.caster)
                combat_stream.note_throw_kill(r.token, h.effect, r.caster, h.target, r.area);
        }
    }
}

// Included inside kja_throwfix02_host after grant admission and before frame().
kja_throwfix06::Button right_button;
kja_throwfix06::DrainClock held_drain;

bool start_held() {
    if (active() || !suitable(grant.player, grant.area) ||
        kja_force02::busy_ms || kja_throw::yielding()) return false;
    __try {
        const auto srv = kja_cb_native::server();
        const auto pc = srv ? kja_cb_native::creature(srv, grant.player) : 0;
        if (!pc) return false;
        using namespace kja_cb_native;
        const auto stats = field<uintptr_t>(pc, 0x1198);
        if (!stats) return false;
        uint32_t flags = 0, spell = 0;
        if (!kja_throw::read_caps(true, flags, spell) || !(flags & KJA_THROW_CASTABLE)) return false;
        const auto row = kja_throw::spell_row(spell);
        if (!row) return false;
        const auto so = kja_interact::vcast(pc, 0x10);
        if (!so || reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x7a1720)(so + 0x100)) return false;
        const auto server_area = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(pc);
        if (!server_area || field<int>(server_area, 0x2e4)) return false;
        if (!reinterpret_cast<int(__thiscall*)(uintptr_t,int,uint32_t)>(0x6b8840)(stats, 0, spell)) return false;
        const auto items = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x58ad80)(pc);
        if ((!kja_force02::ignore_armor && (items & field<uint32_t>(row, 0x198))) ||
            (items & field<uint32_t>(row, 0x19c)) != field<uint32_t>(row, 0x19c)) return false;
        kja_force02::Entry entry{};
        entry.spell = spell;
        entry.cls = kja_throw::class_index(stats, spell);
        entry.target = invalid;
        kja_force02::cost(pc, stats, row, entry.cost, entry.hp_cost);
        return admit_rank(pc, entry, spell == KJA_THROW_SPELL_ADVANCED ?
                     kja_throwfix06::advanced_rank : kja_throwfix06::basic_rank);
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}


// K2's normal spell payment spends temporary FP first (006b91b0).
// Both counters belong to the same stats incarnation and game thread.
bool debit_held(unsigned requested, int& before, int& after) {
    __try {
        const auto srv = kja_cb_native::server();
        const auto pc = srv ? kja_cb_native::creature(srv, grant.player) : 0;
        if (!pc || field<uint32_t>(pc, 0x90) != grant.area ||
            kja_cb_native::hp(pc) <= 0 || field<int>(pc, 0x1068)) return false;
        const auto stats = field<uintptr_t>(pc, 0x1198);
        if (!stats) return false;
        const auto current = field<int16_t>(stats, 0x130);
        const auto temporary = field<int16_t>(stats, 0x132);
        before = after = kja_enemy_native::fp_current_raw(stats);
        if (current < 0 || temporary < 0 || before <= 0 || !requested) return false;
        const auto debit = requested < unsigned(before) ? requested : unsigned(before);
        const auto use_temporary = debit < unsigned(temporary) ? debit : unsigned(temporary);
        const auto next_temporary = uint16_t(unsigned(temporary) - use_temporary);
        const auto next_current = uint16_t(unsigned(current) - (debit - use_temporary));
        field<uint32_t>(stats, 0x130) = uint32_t(next_current) | (uint32_t(next_temporary) << 16);
        after = kja_enemy_native::fp_current_raw(stats);
        return after == before - int(debit);
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}

void update_held(uint64_t now) {
    if (echo.token != grant.token || !echo.outbound || grant.stop) return;
    grant.expires = now + flight_ms;
    if (grant.rank != kja_throwfix06::advanced_rank) return;
    const unsigned due = held_drain.take(now);
    if (!due) return;
    int before = 0, after = 0;
    const bool exact = debit_held(due, before, after);
    if (!active()) return;
    log("THROWFIX06 drain token=%u due=%u fp_before=%d fp_after=%d exact=%d",
        grant.token, due, before, after, int(exact));
    if (!exact || after <= 0) grant.stop = 1;
}

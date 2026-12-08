bool fpc_owner_now(uintptr_t cc, kja_fpcont01::Owner& o) {
    o = {};
    o.module = cam_module();
    o.creature = cc;
    o.actor = polled_equipment.player_id;
    o.area = uint32_t(kja_target02::area);
    if (!o.valid()) return false;
    return (*reinterpret_cast<uint32_t*>(cc + 4) & 0x7fffffffu) == o.actor;
}
uintptr_t fpcont01_anchor_body(uintptr_t cc) {
    if (!fpc_on || !fpc_anchor_on || !fpc_anchor.ready) return 0;
    __try {
        kja_fpcont01::Owner cur{};
        if (!fpc_owner_now(cc, cur) || !fpc_anchor.usable(cur)) return 0;
        uintptr_t g = 0;
        if (!rd(cc + fpc_anchor.o1, g) || g < 0x10000 || (g & 3)) return 0;
        if (fpc_anchor.o2 >= 0 && (!rd(g + fpc_anchor.o2, g) || g < 0x10000 || (g & 3))) return 0;
        const auto model = *reinterpret_cast<uintptr_t*>(g + 0x84), root = *reinterpret_cast<uintptr_t*>(g + 0x98);
        if (!model || !root || *reinterpret_cast<uintptr_t*>(root + 0x40) != g) return 0;
        if (!gob_match_tolerance(g, *reinterpret_cast<kja_vec3*>(cc + 0x24), fpc_anchor.tolerance())) return 0;
        ++fpc_anchor_uses;
        return g;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++fpc_faults;
        return 0;
    }
}
void fpcont01_anchor_note() {
    if (!fpc_on || !fpc_anchor_on || gob_o1 < 0 || !gob_cc) return;
    __try {
        kja_fpcont01::Owner o{};
        if (fpc_owner_now(gob_cc, o)) {
            const bool changed = !fpc_anchor.usable(o) || fpc_anchor.o1 != gob_o1 || fpc_anchor.o2 != gob_o2;
            fpc_anchor.note(o, gob_o1, gob_o2, GetTickCount64());
            if (changed && fpc_trace)
                log("FPCONT01 anchor set actor=%08x area=%08x o1=%x o2=%x", o.actor, o.area, gob_o1, gob_o2);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++fpc_faults;
    }
}

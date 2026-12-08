// Inside the existing bridge namespace, after existing native helpers.
#include "barrel_state_FPPOLISH1_v001.h"
#include "heavy_tipup_HVYFLR13L_v001.h"
bool barrel1_enabled = true;
kja_barrel1::State barrel1;
void barrel1_configure(const wchar_t* ini) {
    barrel1.reset();
    barrel1_enabled = GetPrivateProfileIntW(L"kja", L"fp_polish_barrels", 1, ini) != 0;
    log("FPPOLISH1 barrels enabled=%d own_node=Barrels accepted_shots=1 hold_ms=350 ramp_up_ms=120 ramp_down_ms=250 native_kotor=unchanged",
        int(barrel1_enabled));
}
bool barrel1_owner(kja_barrel1::Owner& o) {
    if (!barrel1_enabled || !control.active || output.player_owner != KJA_OWNER_JA || kja_script_blocked(&output) ||
        host.gui || !host.foreground || !input02_drawn || !kja_valid_loadout(&polled_equipment))
        return false;
    const auto& e = polled_equipment;
    if (e.right.weapon_class != KJA_W_HEAVY && e.right.weapon_class != KJA_W_REPEATER) return false;
    const uintptr_t c = kja_vfx_native::client(), pc = c ? kja_vfx_native::creature(c) : 0, b = pc ? gob_from(pc) : 0;
    if (!b) return false;
    o = {combat_stream.cursor.session, module_rt.epoch, vfx01.area, e.player_id, e.revision, e.right.object_id, b};
    return true;
}
void barrel1_fire_raw(const kja_vfx_event& e, const kja_loadout& gear) {
    if (host.paused) return;
    const auto match = kja_fpauthored::match_fire(e, gear, vfx01.epoch);
    if (!match.ok() || match.hand) return;
    kja_barrel1::Owner o{};
    if (!barrel1_owner(o)) return;
    barrel1.bind(o);
    barrel1.shot(e.sequence, double(kja::now()) / double(kja::frequency()));
}
void barrel1_fire(const kja_vfx_event& e, const kja_loadout& gear) {
    __try {
        barrel1_fire_raw(e, gear);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        barrel1.reset();
    }
}
void barrel1_skin_raw(uintptr_t gob) {
    if (!barrel1_enabled || !gob) return;
    // Cheap exact family name check before resolving any player tree.
    const auto m = *reinterpret_cast<const uintptr_t*>(gob + 0x84);
    if (!m) return;
    const char* nm = reinterpret_cast<const char*>(m + 8);
    if (_strnicmp(nm, "w_hvrptbltr_00", 14) || nm[15] || nm[14] < '1' || nm[14] > '3') return;
    kja_barrel1::Owner o{};
    if (!barrel1_owner(o)) {
        barrel1.reset();
        return;
    }
    uintptr_t attached[24]{};
    const int n = collect_attachments(o.body, attached, 0, 24, 0);
    bool own = false;
    for (int i = 0; i < n; ++i)
        if (attached[i] == gob) own = true;
    if (!own) return;
    const auto root = *reinterpret_cast<const uintptr_t*>(gob + 0x98);
    const auto part = find_part(root, "Barrels", 0);
    if (!part || *reinterpret_cast<const uintptr_t*>(part + 0x40) != gob ||
        !kja_pose::writable(part + 8, sizeof(kja_pose::PartTRS)))
        return;
    barrel1.bind(o);
    const bool fp_flourish =
        fpv01_render && fpsuper01_lease.active && kja_fpsuper::proc_action == kja_fpsuper::flourish;
    const bool tp_flourish = !fpv01_render && flourish.anim_seen &&
                             (flourish.phase == kja_flourish::blend_in ||
                              flourish.phase == kja_flourish::hold); // confirmed clip only, never a pending X
    // New spin is admitted only by the exact confirmed player clip and live owner.
    double tip_cursor = -1.;
    if (kja_fphuman::heavy_flourish && kja_fphuman::heavy_tipup && polled_equipment.right.weapon_class == KJA_W_HEAVY &&
        polled_equipment.left.weapon_class == KJA_W_NONE) {
        if (fpv01_render && fpsuper01_lease.active && fpsuper01_lease.progressed && fpsuper01_lease.committed &&
            fpsuper01_lease.body == o.body && fpsuper01_lease.actor == o.actor &&
            kja_hvy13l::fp_name(fpsuper01_lease.clip))
            tip_cursor = fpsuper01_lease.cursor;
        else if (!fpv01_render && flourish_direct.active && flourish_direct.revision == o.revision &&
                 kja_hvy13l::tp_name(flourish_direct.name) && kja_flourish::sample_run(flourish_direct, o.body))
            tip_cursor = flourish_direct.cursor;
    }
    const bool tip = std::isfinite(tip_cursor) && tip_cursor >= 0. && tip_cursor <= 2.402;
    barrel1.step(frame, double(kja::now()) / double(kja::frequency()), host.paused,
                 !tip && (fp_flourish || tp_flourish));
    const double draw_angle = barrel1.angle + (tip ? kja_hvy13l::barrel_angle(tip_cursor) : 0.);
    static bool tip_logged = false;
    if (tip != tip_logged) {
        tip_logged = tip;
        log("HVYFLR13L barrel active=%d model=%.16s cursor=%.3f node=Barrels axis=localX turns=2", int(tip), nm,
            tip_cursor);
    } // CHANGE only
    const auto current = *reinterpret_cast<const kja_pose::PartTRS*>(part + 8);
    if (!kja_pose::unit_trs(current)) return;
    // Rest quaternion measured from all three pinned heavy repeater MDLs; sign is immaterial.
    const auto rest = kja_pose::quaternion(.5, -.5, -.5, .5);
    auto posed = kja_pose::mul(rest, kja_pose::axis_angle(kja_pose::V{1, 0, 0}, draw_angle));
    posed.p = {current.p[0], current.p[1], current.p[2]};
    auto value = kja_pose::native(posed, &current);
    value.scale = current.scale;
    memcpy(reinterpret_cast<void*>(part + 8 + 12), value.q,
           sizeof(value.q)); // quaternion only; never move a socket or mesh
    static uint32_t logged_item = 0;
    if (logged_item != o.item) {
        logged_item = o.item;
        log("FPPOLISH1 barrel bound model=%.16s node=Barrels fp_and_tp=1 native_review=pending", nm);
    }
}
void barrel1_skin(uintptr_t gob) {
    __try {
        barrel1_skin_raw(gob);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        barrel1.reset();
    }
}

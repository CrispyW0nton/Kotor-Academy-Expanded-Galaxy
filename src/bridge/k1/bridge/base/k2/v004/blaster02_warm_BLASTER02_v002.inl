// Included inside kja_vfx_native::Runtime. All calls are covered by tick SEH.
bool blaster02_warm_enabled = false;
struct Warm {
    uint32_t item = KJA_ITEM_NONE, base = KJA_BASE_NONE;
    bool loaded = false;
    uint32_t bolt = 0, muzzle = 0;
    kja_vfx_ammo ammo{};
} warm[2];
uint32_t warm_epoch = 0, warm_revision = ~0u;
void (*blaster02_fire)(const kja_vfx_event&, const kja_loadout&) = nullptr;
void (*blaster02_phase)(int, unsigned) = nullptr;
void warm_release(bool same_area) {
    for (auto& w : warm) {
        if (same_area) {
            destroy(w.bolt);
            destroy(w.muzzle);
        }
        w = {};
    }
}
void prewarm(const kja_loadout& e) {
    if (!blaster02_warm_enabled) return;
    if (warm_epoch == epoch && warm_revision == e.revision) {
        for (const auto& w : warm)
            for (uint32_t id : {w.bolt, w.muzzle})
                if (id)
                    if (auto p = projectile(id)) at<uint32_t>(p, 0x120) = 1000;
        return;
    }
    warm_release(true);
    warm_epoch = epoch;
    warm_revision = e.revision;
    warm[0] = {};
    warm[1] = {};
    if (blaster02_phase) blaster02_phase(3, (e.right.weapon_class == KJA_W_NONE ? e.left : e.right).weapon_class);
    // Timed, damage-free native visuals outside the visible/audio scene. Native sound submission is positional; this is
    // resource warming, not a shot. Offscreen warming cannot certify driver upload/draw cost; live measure it.
    const kja_vec3 hidden{0, 0, -10000}, zero{};
    for (unsigned h = 0; h < 2; ++h) {
        const auto& w = h ? e.left : e.right;
        if (w.weapon_class < KJA_W_PISTOL || w.weapon_class > KJA_W_HEAVY) continue;
        auto& entry = warm[h];
        entry.item = w.object_id;
        entry.base = w.base_item;
        entry.loaded = ammo(w.base_item, 0, entry.ammo);
        if (!entry.loaded) {
            if (diag) diag("BLASTER02 warm side=k2 hand=%u item=%08x base=%u lookup=0", h, w.object_id, w.base_item);
            continue;
        }
        const auto& a = entry.ammo;
        const uint32_t bolt = entry.bolt = make(a.model, hidden, zero, 1, 1000);
        {
            kja_vfx_ammo pb{};
            if (ammo(w.base_item, 1, pb) && kja_vfx_resref(pb.model)) {
                make(pb.model, hidden, zero, 1, 1000);
                if (kja_vfx_resref(pb.shot)) sound(pb.shot, hidden);
            } // Power Blast bolt + sound
            if (kja_vfx_resref(mode_sniper_bolt)) make(mode_sniper_bolt, hidden, zero, 1, 1000);
            if (kja_vfx_resref(mode_sniper_shot)) sound(mode_sniper_shot, hidden);
        }
        const uint32_t muzzle_model = entry.muzzle =
            kja_vfx_resref(a.muzzle) ? make(a.muzzle, hidden, zero, 0, 1000) : 0;
        const bool hit = impactEffect(hidden, false), deflect = impactEffect(hidden, true);
        const bool shot = kja_vfx_resref(a.shot) ? sound(a.shot, hidden) : true;
        const bool impact = kja_vfx_resref(a.impact) ? sound(a.impact, hidden, 14) : true;
        if (diag)
            diag(
                "BLASTER02 warm side=k2 hand=%u item=%08x base=%u model=%s bolt=%d muzzle=%d impact=%d deflect=%d shot_sound=%d impact_sound=%d",
                h, w.object_id, w.base_item, a.model, bolt != 0, muzzle_model != 0, hit, deflect, shot, impact);
    }
}
bool warmed_ammo(const kja_vfx_event& e, kja_vfx_ammo& a) {
    if (e.owner == actor)
        for (const auto& w : warm)
            if (w.loaded && w.item == e.item_id && w.base == e.base_item) {
                a = w.ammo;
                return true;
            }
    return ammo(e.base_item, 0, a);
}

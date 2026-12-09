#pragma once
// KOTOR melee feats as Z modes in Live Combat (CLASH57). Included in JR01 right after combat_runtime_CB01_v002.h
// (global scope). step runs on the game thread inside the CB01 publication; input / hud run on the bridge input /
// render path and only read a few plain fields (same pattern as RMODE01 + bn::modes).
namespace kja_meleefeat57 {
inline bool enabled = true, hud_on = true,
            flurry_ready = false; // flurry_ready=false only with patch --no-flurry (JA style half held)
inline volatile int pub_mode =
    0; // 1 Power Attack, 2 Critical Strike, 3 Flurry while it rides the roll -> kja_cb_k2.flags bits 21-22 (JA style)
inline void (*say)(const char*, ...) = nullptr;
inline const char* const fam_name[4] = {"Standard", "Power Attack", "Critical Strike", "Flurry"};
inline const char* const fam_key[4] = {"standard", "power_attack", "critical_strike", "flurry"};
inline const char* const tier_name[4] = {"-", "base", "improved", "master"};
inline const uint16_t feat_id[4][3] = {{0, 0, 0}, {28, 17, 83}, {8, 19, 81}, {11, 91, 53}}; // base, Improved, Master
// input side (written by RMODE's sample, read by step)
inline volatile bool key_down = false, key_active = false;
inline volatile uint32_t key_actor = 0;
inline volatile uint64_t key_ms = 0;
// published state (written by step, read by hud)
inline volatile int sel = 0, tier = 0;
inline volatile unsigned mask = 0;
inline volatile bool live = false, melee = false;
inline volatile uint32_t actor = 0;
inline uint64_t banner_until = 0, mask_ms = 0;
inline int tiers[4]{};
inline bool prev_key = false;
inline uint32_t roll_seen = 0, roll_logs = 0, roll_area = 0;
inline bool is_melee(uint32_t wc) {
    return wc == KJA_W_SABER || wc == KJA_W_STAFF || wc == KJA_W_SHORT || wc == KJA_W_MELEE || wc == KJA_W_MELEE_STAFF;
}
inline bool has(uintptr_t st, uint16_t f) {
    return reinterpret_cast<int(__thiscall*)(uintptr_t, uint16_t)>(0x6b83f0)(st, f) != 0;
} // as kja_blaster_native::has
inline void input(bool active, bool down, uint32_t player) {
    key_active = active;
    key_down = down;
    key_actor = player;
    key_ms = GetTickCount64();
}
inline void configure(const wchar_t* ini, void (*logger)(const char*, ...)) {
    say = logger;
    enabled = GetPrivateProfileIntW(L"meleefeat57", L"enabled", 1, ini) != 0;
    hud_on = GetPrivateProfileIntW(L"meleefeat57", L"hud", 1, ini) != 0;
    sel = 0;
    tier = 0;
    mask = 0;
    actor = 0;
    prev_key = false;
    mask_ms = 0;
    if (say)
        say("MELEEFEAT57 config v002 enabled=%d hud=%d flurry=%d (Dueling Off: the fire-mode key cycles Standard / Power Attack / Critical Strike / Flurry with a melee weapon or saber drawn; feat tier rides the KOTOR roll; mode -> JA style bits 0x00600000)",
            int(enabled), int(hud_on), int(flurry_ready));
}
inline void publish(uint16_t f, uint32_t player) {
    kja_cb_native::meleefeat57_feat = f;
    kja_cb_native::meleefeat57_player = player;
}
// Game thread, CB01 publication, combat active: p = the player's server creature, id = its object id.
inline void step(uintptr_t p, uint32_t id, uint32_t area) {
    if (!enabled || !p) {
        publish(0, 0);
        pub_mode = 0;
        live = false;
        return;
    }
    __try {
        kja_loadout g{};
        const bool got = kja_equip::read(p, id, g);
        const uint32_t wc = !got                                 ? KJA_W_NONE
                            : g.right.weapon_class != KJA_W_NONE ? g.right.weapon_class
                                                                 : g.left.weapon_class;
        const bool lv = kja_clash57_hook && kja_clash57_hook(), ml = is_melee(wc);
        if (id != actor) {
            actor = id;
            sel = 0;
            mask_ms = 0;
        }
        const uint64_t now = GetTickCount64();
        if (now >= mask_ms) {
            mask_ms = now + 500;
            unsigned m = 0;
            const uintptr_t st = *reinterpret_cast<const uintptr_t*>(p + 0x1198);
            for (int f = 1; f <= 3; ++f) {
                if (f == 3 && !flurry_ready) {
                    tiers[f] = 0;
                    continue;
                }
                int t = 0;
                for (int k = 2; k >= 0 && !t; --k)
                    if (st && has(st, feat_id[f][k])) t = k + 1;
                tiers[f] = t;
                if (t) m |= 1u << f;
            }
            mask = m;
            if (sel && !(m & (1u << sel))) sel = 0;
        }
        const bool key = key_actor == id && key_active && key_down && now - key_ms < 250;
        if (key && !prev_key && lv && ml) {
            banner_until = now + 1500;
            if (!mask) {
                if (say) say("MELEEFEAT57 press owned=0 (no melee feats: Power Attack, Critical Strike or Flurry)");
            } else {
                int n = sel;
                for (int k = 0; k < 4; ++k) {
                    n = (n + 1) % 4;
                    if (!n || (mask & (1u << n))) break;
                }
                sel = n;
                if (say)
                    say("MELEEFEAT57 mode=%s tier=%s feat=%u class=%u owned=0x%x", fam_key[sel],
                        tier_name[sel ? tiers[sel] : 0], unsigned(sel ? feat_id[sel][tiers[sel] - 1] : 0), unsigned(wc),
                        unsigned(mask));
            }
        }
        prev_key = key;
        live = lv;
        melee = ml;
        tier = sel ? tiers[sel] : 0;
        const uint16_t f = (lv && ml && sel && tiers[sel]) ? feat_id[sel][tiers[sel] - 1] : 0;
        publish(f, id);
        pub_mode = f ? sel : 0;
        // roll log: CB01 records every native roll in kja_cb_native::last_roll
        const auto& r = kja_cb_native::last_roll;
        if (area != roll_area) {
            roll_area = area;
            roll_logs = 0;
        }
        if (r.count != roll_seen) {
            roll_seen = r.count;
            if (f && r.attacker == id && !r.incoming && roll_logs < 40) {
                ++roll_logs;
                if (say)
                    say("MELEEFEAT57 roll feat=%u mode=%s tier=%s d20=%d bonus=%d def=%d result=%d target=%08x",
                        unsigned(f), fam_key[sel], tier_name[tier], r.natural, r.bonus, r.defense, r.result,
                        unsigned(r.target));
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        publish(0, 0);
        pub_mode = 0;
        enabled = false;
        if (say) say("MELEEFEAT57 fault; latched off");
    }
}
// CB01 publication (game thread): the Z mode riding the roll, for the JA style bits.
inline int style() {
    return enabled ? pub_mode : 0;
}
// Render path: the HUD line, or false when nothing to show.
inline bool hud(char* out, size_t n, const char* key, uint32_t player) {
    if (!enabled || !hud_on || !live || !melee || actor != player) return false;
    const int s = sel, t = tier;
    if (!mask)
        snprintf(out, n, "[%s] Melee feat: Standard (learn Power Attack, Critical Strike or Flurry)", key);
    else if (!s)
        snprintf(out, n, "[%s] Melee feat: Standard", key);
    else
        snprintf(out, n, "[%s] Melee feat: %s%s", key, fam_name[s], t == 3 ? " (Master)" : t == 2 ? " (Improved)" : "");
    return true;
}
} // namespace kja_meleefeat57

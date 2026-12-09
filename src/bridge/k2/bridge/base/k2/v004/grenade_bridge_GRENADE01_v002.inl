// G release fires the ready inventory row; Left Alt+G opens the picker. Native retail launcher ammunition keeps its
// target action. The hosted wrist row enters the existing Calo/BH native payment and physical JA missile path.
struct Grenade01Cfg {
    bool on = true, hud = true, arc = false, ctrl_stealth = true, target = false;
    int dik = 0x22;
    unsigned hold_ms = 220, ramp_ms = 600;
    float tap_power = .8f;
};
Grenade01Cfg grenade01_cfg;
struct Bh13mCfg {
    bool launcher = true, tap_target = true, no_ready_pose = true;
    float max_range_m = kja_bh13m::DefaultMaxRangeM;
};
Bh13mCfg bh13m_cfg;
bool bh13m_ready = false, bh13m_ready_known = false;
int bh13m_rows_logged = -1;
unsigned bh13m_fires = 0, bh13m_refused = 0, bh13m_magsling = 0;
struct Grenade01Row {
    uint16_t spell = 0, count = 0;
    uint32_t item = KJA_ITEM_NONE;
    uint8_t property = 0;
};
constexpr int grenade01_stock_cap = 32, grenade01_row_cap = grenade01_stock_cap + 5; // + the bolt row
Grenade01Row grenade01_rows[grenade01_row_cap];
int grenade01_nrows = 0;
uint16_t grenade01_selected = 0;
uint64_t grenade01_scan_at = 0, grenade01_toast_until = 0;
char grenade01_note[48]{};
// Aim
bool grenade01_aiming = false;
uint32_t grenade01_revision = 0;
float grenade01_power = .8f;
uint32_t grenade01_cook = 0;
uint32_t grenade01_wheel_consumed = 0;
bool grenade01_wheel_init = false;
HANDLE grenade01_map_handle = nullptr;
kja_grenade::Block* grenade01_map = nullptr;
unsigned grenade01_throws = 0, grenade01_refused = 0, grenade01_cycles = 0, grenade01_swallowed = 0,
         grenade01_stealth_pass = 0;
kja_int03_hud::Overlay grenade01_previous = nullptr;
void grenade01_overlay(uintptr_t mi, float dt);
#include "ordnance243_host_v001.inl"

bool grenade01_launcher(uint16_t spell) {
    return bh13m_cfg.launcher && kja_bh13m::launcher_spell(spell);
}
// Hold G with a HAND grenade = a held charge throw along the crosshair. grenade13n_charged = the Aim published now
// carries a held charge (JA: 900 x strength + 120 lift); grenade13n_token / _cook = the last G throw, for its fuse
// glow.
void grenade13n_draw_glows();
void grenade13n_status(); // grenade13n_bridge_GRENADE13N_v001.inl (after enemy_runtime_ENEMY01_v002.h)
bool grenade13n_charged = false;
uint32_t grenade13n_token = 0, grenade13n_cook = 0;
unsigned grenade13n_throws = 0, grenade13n_quick = 0;
bool grenade13n_charge_hand(uint16_t selected = 0) {
    return kja_g13n::cfg.on && kja_g13n::cfg.hold_charge &&
           kja_grenade::hand_grenade(selected ? selected : grenade01_selected);
} // rockets/darts keep GRENADE03
const char* grenade01_name(uint16_t spell) {
    if (spell == quick_ordnance::stun) return "Wrist Stun Ray";
    if (spell == quick_ordnance::bolt57) return "Wrist Blaster";
    if (spell == quick_ordnance::whip57) return "Whipcord";
    if (spell == quick_ordnance::dart57) return "Toxic Darts";
    if (spell == quick_ordnance::flame) return "Flamethrower"; // (was "Wrist Flame Projector")
    if (spell == quick_ordnance::regular) return "Wrist Rocket";
    if (spell == quick_ordnance::tracking) return "Tracking Wrist Rocket";
    if (const auto* r = grenade01_launcher(spell) ? kja_bh13m::row(spell) : nullptr) return r->name;
    const auto* s = kja_grenade::spec(spell);
    return s ? s->name : "Ordnance";
}
void grenade01_format_count(const Grenade01Row& row, char (&text)[24]) {
    const auto count = row.count;
    if ((row.spell == quick_ordnance::flame || (quick_ordnance::hostedRocket(row.spell) && row.property == 1)) &&
        !count)
        snprintf(text, sizeof(text), "Reloading");
    else if (count)
        snprintf(text, sizeof(text), "x%u", unsigned(count));
    else
        snprintf(text, sizeof(text), "Unlimited");
}
const char* grenade01_kind(uint16_t spell) {
    const auto* r = grenade01_launcher(spell) ? kja_bh13m::row(spell) : nullptr;
    return r ? (r->dart ? "Dart" : "Rocket") : "Grenade";
}
unsigned grenade01_order(uint16_t spell) {
    if (spell == quick_ordnance::stun) return 2003u;
    if (spell == quick_ordnance::whip57) return 2004u;
    if (spell == quick_ordnance::dart57) return 2005u;
    if (spell == quick_ordnance::bolt57) return 2004u;
    if (spell == quick_ordnance::flame) return 2002u;
    if (quick_ordnance::hostedRocket(spell)) return 2000u + (spell - quick_ordnance::regular);
    return kja_grenade::hand_grenade(spell) ? kja_grenade::order(spell) : kja_bh13m::order(spell);
}
int grenade01_index(uint16_t spell) {
    return quick_ordnance::find(grenade01_rows, grenade01_nrows, spell);
}
// Repository walk (same verified APIs as NPCMODES01 nm_scan / DROIDWHEEL01): one row per hand-grenade spell, stacks
// summed. Plus one row per wrist rocket/dart spell (itemtype 49) while the launcher + feat 208 are present.
bool grenade01_scan_unsafe() {
    Grenade01Row rows[grenade01_row_cap]{};
    int n = 0, launcher_rows = 0;
    const auto srv = kja_item_native::server();
    const auto c = srv && polled_equipment.player_id != KJA_ITEM_NONE
                       ? kja_item_native::resolve(srv, polled_equipment.player_id)
                       : 0;
    if (!c) return false;
    bool bagRocket = false;
    ordnance_host::hint = "No usable ordnance";
    const bool ready = bh13m_cfg.launcher && kja_item_native::launcher_ready(c);
    const auto repo = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x58a2c0)(c, 1);
    const int count = repo ? kja_item_native::field<int>(repo, 0x10) : 0;
    if (count < 0 || count > 4096) return false;
    for (int i = 0; i < count; ++i) {
        const auto it = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x606100)(repo, i);
        if (!it) continue;
        const auto base = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x6d6e30)(it);
        const uint8_t type = base ? kja_item_native::field<uint8_t>(base, 0xac) : 0xff;
        const char* tag = kja_item_native::field<const char*>(it, 0x28);
        const auto itemBase = kja_item_native::field<uint32_t>(it, 0x0c);
        if (tag && itemBase == 117 && !_stricmp(tag, "kja_bhrocket")) bagRocket = true;
        const bool rocket = ready && type == kja_bh13m::ItemtypeRocket;
        if (type != 6 && !rocket)
            continue; // native grenade category (IT01 grenade_item), BH13M: + worn-launcher rockets
        for (unsigned p = 0; p < 16; ++p) {
            const auto prop = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x604260)(it, int(p));
            if (!prop) break;
            if (kja_item_native::field<uint16_t>(prop, 0) != 10) continue;
            const uint16_t spell = kja_item_native::field<uint16_t>(prop, 2);
            if (rocket ? !kja_bh13m::launcher_spell(spell) : !kja_grenade::hand_grenade(spell)) continue;
            const uint16_t uses = reinterpret_cast<uint16_t(__thiscall*)(uintptr_t, uint8_t)>(0x603b50)(it, uint8_t(p));
            if (!uses) break;
            int k = 0;
            while (k < n && rows[k].spell != spell) ++k;
            if (k == n) {
                if (n == grenade01_stock_cap) break;
                rows[n] = {};
                rows[n].spell = spell;
                ++n;
                if (rocket) ++launcher_rows;
            }
            rows[k].count = uint16_t(std::min(9999, rows[k].count + int(uses)));
            if (rows[k].item == KJA_ITEM_NONE) {
                rows[k].item = kja_item_native::field<uint32_t>(it, 0x14);
                rows[k].property = uint8_t(p);
            }
            break; // one grenade property per item
        }
    }
    const auto inv = kja_cb_native::field<uintptr_t>(c, 0x1150);
    const auto right = inv ? ordnance_host::worn(inv, 256) : 0;
    if (bagRocket || (right && kja_cb_native::field<uint32_t>(right, 0x0c) == 117))
        ordnance_host::hint = bhgear02_host::rocketHint361(c);
    for (const uint16_t kind : {quick_ordnance::regular, quick_ordnance::tracking}) {
        uint32_t item = 0;
        uint16_t uses = 0;
        if (bhgear02_host::ordnance243_row(c, kind, item, uses)) {
            const auto flag = uint8_t(uses == 0xffffu ? 1 : 0);
            rows[n++] = {kind, uint16_t(flag ? 0 : uses), item, flag};
            ordnance_host::hint = flag ? "Reloading" : "";
        }
    }
    uint32_t flameItem = 0;
    uint16_t flameUses = 0;
    const bool flameWorn = bhgear02_host::ordnance243_row(c, quick_ordnance::flame, flameItem, flameUses);
    if (flameWorn) rows[n++] = {quick_ordnance::flame, flameUses, flameItem, 0};
    if (bhgear02_host::stun361(c)) rows[n++] = {quick_ordnance::stun, 0, KJA_ITEM_NONE, 0};
    if (n < grenade01_row_cap && bhgear02_host::whip57Row(c)) rows[n++] = {quick_ordnance::whip57, 0, KJA_ITEM_NONE, 0};
    {
        uint16_t d57 = 0;
        if (n < grenade01_row_cap && bhgear02_host::dart57Row(c, d57))
            rows[n++] = {quick_ordnance::dart57, d57, KJA_ITEM_NONE, uint8_t(d57 ? 0 : 1)};
    }
    {
        uint32_t boltItem = 0;
        uint8_t boltProperty = 0; // The wrist blaster row (Classic)
        if (n < grenade01_row_cap && bhgear02_host::bolt57Row(c, boltItem, boltProperty))
            rows[n++] = {quick_ordnance::bolt57, 0, boltItem, boltProperty};
    }
    std::sort(rows, rows + n, [](const Grenade01Row& a, const Grenade01Row& b) {
        return grenade01_order(a.spell) < grenade01_order(b.spell);
    });
    memcpy(grenade01_rows, rows, sizeof(rows));
    grenade01_nrows = n;
    // A talk, menu or console closes the JKA gate for a moment; the chosen wrist gear comes back with it.
    static uint16_t keep355 = 0, fell355 = 0;
    if (keep355 && grenade01_selected != fell355) keep355 = 0;
    const uint16_t valid355 = quick_ordnance::validSelection(rows, n, grenade01_selected);
    if (valid355 != grenade01_selected && !keep355 &&
        (grenade01_selected == quick_ordnance::regular || grenade01_selected == quick_ordnance::tracking ||
         grenade01_selected == quick_ordnance::flame))
        keep355 = grenade01_selected;
    grenade01_selected = fell355 = valid355;
    if (keep355)
        for (int i = 0; i < n; ++i)
            if (rows[i].spell == keep355) {
                grenade01_selected = keep355;
                keep355 = 0;
                break;
            }
    if (bh13m_cfg.launcher &&
        (!bh13m_ready_known || ready != bh13m_ready || launcher_rows != bh13m_rows_logged)) { // on CHANGE only
        bh13m_ready_known = true;
        bh13m_ready = ready;
        bh13m_rows_logged = launcher_rows;
        log("BH13M launcher actor=%08x ready=%d (itemtype48 slot 0x100/0x80 + feat 208) rocket_dart_rows=%d grenade_rows=%d route=GRENADE03_K2_native",
            polled_equipment.player_id, int(ready), launcher_rows,
            n - launcher_rows - int(flameWorn) - int(grenade01_index(quick_ordnance::regular) >= 0) -
                int(grenade01_index(quick_ordnance::tracking) >= 0));
    }
    return true;
}
void grenade01_scan() {
    __try {
        if (!grenade01_scan_unsafe()) grenade01_nrows = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        grenade01_nrows = 0;
    }
}
void grenade01_toast(const char* note, unsigned ms = 1600) {
    strncpy_s(grenade01_note, note ? note : "", _TRUNCATE);
    grenade01_toast_until = GetTickCount64() + ms;
}
void grenade01_publish_aim(bool aiming, uint32_t token, uint16_t chosen = 0) {
    if (!grenade01_map) return;
    // A launcher row never asks JA for the thermal-ready aim pose (JA reads Aim.aiming only for that pose + its arc).
    if (aiming && bh13m_cfg.no_ready_pose && grenade01_launcher(grenade01_selected)) aiming = false;
    kja_grenade::Aim a{};
    a.magic = kja_grenade::Magic;
    a.aiming = aiming;
    a.token = token;
    a.power = grenade01_power;
    a.cook_ms = grenade01_cook;
    a.spell = chosen ? chosen : grenade01_selected;
    a.actor = polled_equipment.player_id;
    a.qpc = kja::now();
    a.revision = grenade01_revision;
    a.reserved[0] = kja_g13n::aim_word(grenade13n_charged);
    a.reserved[1] = kja_g13n::cfg.fuse_ms;
    a.reserved[2] = kja_g13n::cfg.npc_hold_ms; // JA knobs (0 = 13m)
    kja_grenade::publish(grenade01_map->aim, a);
}
void grenade01_configure(const wchar_t* ini) {
    ordnance_host::contextAt(false, GetTickCount64());
    ordnance_host::seeded = false;
    grenade01_cfg = {};
    grenade01_cfg.on = GetPrivateProfileIntW(L"kja", L"grenade_keys", 1, ini) != 0;
    wchar_t text[48];
    GetPrivateProfileStringW(L"kja", L"grenade_key", L"G", text, 48, ini);
    char key[48];
    unsigned i = 0;
    for (; text[i] && i < 47; ++i) key[i] = text[i] < 128 ? char(text[i]) : '?';
    key[i] = 0;
    grenade01_cfg.dik = kja_input::key_code(key);
    grenade01_cfg.hud = GetPrivateProfileIntW(L"kja", L"grenade_hud", 1, ini) != 0;
    grenade01_cfg.target = false; // Hand-grenade ground preview retired.
    grenade01_cfg.arc = false;
    grenade01_cfg.ctrl_stealth = GetPrivateProfileIntW(L"kja", L"grenade_ctrl_passes", 1, ini) != 0;
    grenade01_cfg.hold_ms = std::clamp(GetPrivateProfileIntW(L"kja", L"grenade_hold_ms", 220, ini), 120u, 800u);
    grenade01_cfg.ramp_ms = std::clamp(GetPrivateProfileIntW(L"kja", L"grenade_ramp_ms", 600, ini), 100u, 3000u);
    grenade01_cfg.tap_power =
        std::clamp(int(GetPrivateProfileIntW(L"kja", L"grenade_tap_power_pct", 80, ini)), 30, 100) * .01f;
    // Keyboard keys only; never the saber key, quick-slot digits 2-7, Escape or the console key.
    const int k = grenade01_cfg.dik;
    if (k < 0x0c || k >= 256 || k == 0x29 || k == input01.special("saber") ||
        kja_input::key_name(k).rfind("DIK_", 0) == 0)
        grenade01_cfg.on = false;
    if (grenade01_cfg.on && !grenade01_map) {
        grenade01_map_handle = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                                                  sizeof(kja_grenade::Block), KJA_GRENADE01_MAPPING);
        if (grenade01_map_handle)
            grenade01_map = static_cast<kja_grenade::Block*>(
                switch08::ipc::map_slot(grenade01_map_handle, grenade01_map, FILE_MAP_ALL_ACCESS, 0, 0,
                                        sizeof(kja_grenade::Block), "grenade_bridge_GRENADE01_v002.inl:141", [] {
                                            wchar_t ini[MAX_PATH];
                                            path(ini, L"kja_bridge.ini");
                                            grenade01_configure(ini);
                                            return grenade01_map != nullptr;
                                        }));
        if (grenade01_map) {
            kja_grenade::Aim a{};
            a.magic = kja_grenade::Magic;
            kja_grenade::publish(grenade01_map->aim, a);
        }
    }
    const auto owner =
        input01.valid ? input01.owners[kja_input::Action][std::clamp(k, 0, kja_input::key_count - 1)] : kja_input::K2;
    const std::string displaced =
        input01.valid && k >= 0 && k < 256 ? input01.action[kja_input::Action][k] : std::string();
    if (owner != kja_input::K2) grenade01_cfg.on = false;        // a JA/Bridge binding owns the key: never steal it
    kja_item_runtime::animate_target_grenade = grenade01_cfg.on; // Preserve targeted retail launcher actions.
    log("GRENADE03 config source_v001 target01=%d cone_deg=20 range_m=18 closest=distance hud=TARGET02 throw=K2_native no_target=IT01_forward",
        int(kja_item_runtime::animate_target_grenade));
    if (grenade01_cfg.on && kja_hud02::runtime.overlay != grenade01_overlay) {
        grenade01_previous = kja_hud02::runtime.overlay;
        kja_hud02::runtime.overlay = grenade01_overlay;
    }
    log("GRENADE01 %s key=%s owner=%s displaced_k2_action=%s (Ctrl+%s passes it to K2=%d) hold_ms=%u ramp_ms=%u tap_power=%.2f mapping=%d items_bridge=%d",
        grenade01_cfg.on ? "ready" : "disabled", kja_input::key_name(k).c_str(), kja_input::owner_name(owner),
        displaced.empty() ? "-" : displaced.c_str(), kja_input::key_name(k).c_str(), int(grenade01_cfg.ctrl_stealth),
        grenade01_cfg.hold_ms, grenade01_cfg.ramp_ms, grenade01_cfg.tap_power, int(grenade01_map != nullptr),
        int(kja_item_runtime::enabled));
    bh13m_cfg = {};
    bh13m_cfg.launcher = GetPrivateProfileIntW(L"kja", L"bh13m_launcher", 1, ini) != 0;
    bh13m_cfg.tap_target = GetPrivateProfileIntW(L"kja", L"bh13m_tap_target", 1, ini) != 0;
    bh13m_cfg.no_ready_pose = GetPrivateProfileIntW(L"kja", L"bh13m_no_ready_pose", 1, ini) != 0;
    kja_item_runtime::grenfly53_on = GetPrivateProfileIntW(L"kja", L"grenfly53", 1, ini) != 0;
    kja_item_runtime::grenfly53_sound_on = GetPrivateProfileIntW(L"kja", L"grenfly53_sound", 1, ini) != 0;
    log("GRENFLY53 config on=%d sound=%d name=%s else=k18_click smoothing=one_sample_behind ja_step_ms=50",
        int(kja_item_runtime::grenfly53_on), int(kja_item_runtime::grenfly53_sound_on),
        kja_item_runtime::grenfly53_sound);
    bh13m_cfg.max_range_m =
        float(std::clamp(GetPrivateProfileIntW(L"kja", L"bh13m_max_range_m", 25, ini), 5u, 28u)); // 28 = spells range L
    kja_item_native::launcher_rows = bh13m_cfg.launcher; // Also K2 quick-slot rockets (digits 2-7) with a target
    bh13m_ready_known = false;
    bh13m_rows_logged = -1;
    log("BH13M config v001 launcher=%d tap_target=%d no_ready_pose=%d max_range_m=%.0f rows=185,190-199 itemtype=49 needs=itemtype48(0x100|0x80)+feat208 route=%s no_target=refused it01_forward=never mag_sling=K2_remap_00576430",
        int(bh13m_cfg.launcher), int(bh13m_cfg.tap_target), int(bh13m_cfg.no_ready_pose), double(bh13m_cfg.max_range_m),
        kja_item_runtime::animate_target_grenade ? "GRENADE03_K2_native" : "vanilla(grenade_target01=0)");
    kja_g13n::read(ini); // Hand grenades (grenade13n_core_GRENADE13N_v001.h)
    {
        const auto& g = kja_g13n::cfg;
        log("GRENADE13N config v001 on=%d hold_charge=%d charge_ms=%u min_strength=%.2f tap_quick=%d cook=%d arc=%d bounce=%d fuse_ms=%u glow=%d glow_max_m=%u tumble=%d npc_precheck=%d npc_retry_ms=%u npc_margin_cm=%u npc_windup_sync=%d npc_hold_ms=%u npc_visual_frame=%d ja_knobs=%s",
            int(g.on), int(g.hold_charge), g.charge_ms, double(g.min_strength), int(g.tap_quick), int(g.cook),
            int(g.arc), int(g.bounce), g.fuse_ms, int(g.glow), g.glow_max_m, int(g.tumble), int(g.npc_precheck),
            g.npc_retry_ms, g.npc_margin_cm, int(g.npc_windup_sync), g.npc_hold_ms, int(g.npc_visual_frame),
            grenade01_map ? "GRENADE01_Aim_reserved" : "none(grenade key off: JA keeps 13m)");
    }
    if (grenade01_map) grenade01_publish_aim(false, 0); // The knob words reach JA before the first throw
}
void bh13m_refuse(uint16_t spell, unsigned decision, bool tap) {
    ++bh13m_refused;
    ++grenade01_refused;
    grenade01_toast(decision == kja_bh13m::RefuseTargetOff ? "needs grenade_target01=1"
                    : tap                                  ? "no enemy selected - hold G and face one"
                                                           : "no enemy in front");
    log("BH13M refused kind=%s spell=%u name=%s reason=%s source=%s it01_forward=never", grenade01_kind(spell),
        unsigned(spell), grenade01_name(spell), kja_bh13m::throw_name(decision), tap ? "tap" : "hold");
}
bool grenade01_throw_unsafe(float power, uint32_t cook, uint32_t target = KJA_ITEM_NONE, bool tap = false,
                            const ordnance243::Aim* angle = nullptr, uint16_t chosen = 0) {
    const int i = grenade01_index(chosen ? chosen : grenade01_selected);
    if (i < 0) return false;
    const auto row = grenade01_rows[i];
    const auto srv = kja_item_native::server();
    const auto c = srv ? kja_item_native::resolve(srv, polled_equipment.player_id) : 0;
    if (!c) return false;
    grenade01_power = power;
    grenade01_cook = cook;
    const bool launcher = grenade01_launcher(row.spell);
    if (launcher && target == KJA_ITEM_NONE) { // never reaches IT01 forward
        bh13m_refuse(row.spell, kja_bh13m::RefuseNoTarget, tap);
        return false;
    }
    if (launcher && target != KJA_ITEM_NONE) {
        // A displayed enemy is a native OBJECT target. K2 queues, animates, spends and resolves the throw. Do not
        // consume here, issue an IT01 token, or fall through to a second throw on native refusal.
        const bool ready = kja_item_runtime::authorized(c) && !kja_item_runtime::pending.waiting &&
                           !kja_item_runtime::animation.live() && kja_item_runtime::original_select;
        const auto cl = kja_target02::client();
        const auto enemy = ready ? kja_target02::resolve_hostile(cl, target) : 0;
        const auto native_enemy = srv && enemy ? kja_item_native::resolve(srv, target) : 0;
        kja_item_native::Use use{};
        int selected = 0;
        if (launcher && native_enemy) { // No K2 approach walk under the item lease for a far tap selection
            const kja_vec3 a = kja_item_native::field<kja_vec3>(c, 0x94),
                           b = kja_item_native::field<kja_vec3>(native_enemy, 0x94);
            if (!kja_bh13m::in_range(b.x - a.x, b.y - a.y, b.z - a.z, bh13m_cfg.max_range_m)) {
                ++bh13m_refused;
                ++grenade01_refused;
                grenade01_toast("out of range");
                log("BH13M refused kind=%s spell=%u name=%s reason=out_of_range max_m=%.1f target=%08x source=%s it01_forward=never",
                    grenade01_kind(row.spell), unsigned(row.spell), grenade01_name(row.spell),
                    double(bh13m_cfg.max_range_m), target, tap ? "tap" : "hold");
                return false;
            }
        }
        if (native_enemy && kja_cb_native::hp(native_enemy) > 0 &&
            kja_item_native::read_v002(c, row.item, row.property, target, use)) {
            const kja_vec3 at = kja_item_native::field<kja_vec3>(native_enemy, 0x94);
            selected = kja_item_runtime::select(c, 0, row.item, uint8_t(row.property), 0, target, &at, use.area, 0);
        }
        log("GRENADE03 native_queued actor=%08x target=%08x item=%08x spell=%u accepted=%d stack_before=%u bridge_consume=0",
            polled_equipment.player_id, target, row.item, row.spell, selected, unsigned(row.count));
        if (launcher) {
            if (selected) ++bh13m_fires;
            log("BH13M fire kind=%s spell=%u name=%s target=%08x source=%s accepted=%d stack_before=%u owner=K2 (state 0x28B1, W_rok projectile, k_sup_grenade on the target)",
                grenade01_kind(row.spell), unsigned(row.spell), grenade01_name(row.spell), target,
                tap ? "tap_selection" : "hold_pick", selected, unsigned(row.count));
        } else if (bh13m_cfg.launcher && bh13m_ready) {
            if (selected) ++bh13m_magsling;
            log("BH13M mag_sling spell=%u launched_row=%u target=%08x accepted=%d (K2 remaps inside 005B8000 via 00576430)",
                unsigned(row.spell), kja_bh13m::mag_sling(row.spell), target, selected);
        }
        if (selected) {
            ++grenade01_throws;
            grenade01_toast(launcher ? "fire queued" : "throw queued");
            return true;
        }
        ++grenade01_refused;
        grenade01_toast("K2 refused or busy");
        return false;
    }
    const uint32_t before = kja_item_runtime::accepted_count;
    const int r = kja_item_runtime::route_use(c, row.item, row.property, KJA_ITEM_NONE);
    if (r == 2 && kja_item_runtime::accepted_count != before && kja_item_runtime::pending.waiting) {
        // The IT01 request becomes visible at the next IT01 tick; the aim for its token is already published.
        if (angle && grenade01_map) {
            kja_grenade::Release shot{};
            shot.magic = kja_grenade::Magic;
            shot.token = kja_item_runtime::pending.request.token;
            shot.actor = polled_equipment.player_id;
            shot.spell = row.spell;
            shot.item = row.item;
            shot.qpc = kja::now();
            shot.yaw = angle->yaw;
            shot.pitch = angle->pitch;
            shot.power = power;
            shot.word = kja_g13n::aim_word(grenade13n_charged);
            kja_grenade::publish(grenade01_map->release, shot);
        } else
            grenade01_publish_aim(false, kja_item_runtime::pending.request.token);
        ++grenade01_throws;
        grenade13n_token = kja_item_runtime::pending.request.token;
        grenade13n_cook = cook; // The fuse glow of this token
        if (grenade13n_charged) {
            ++grenade13n_throws;
            log("GRENADE13N throw spell=%u token=%u strength=%.2f cook_ms=%u speed_ja=%.0f+%.0f_lift route=IT01_forward aim=crosshair bounce=%d fuse_ms=%d",
                unsigned(row.spell), grenade13n_token, double(power), cook, double(kja_grenade13n::speed(power, 1.f)),
                double(kja_grenade13n::Lift), int(kja_g13n::cfg.bounce),
                kja_grenade13n::fuse_after_cook(kja_g13n::cfg.fuse_ms, cook));
        }
        log("GRENADE01 throw spell=%u name=%s item=%08x prop=%u token=%u power=%.2f cook_ms=%u stack_before=%u",
            row.spell, grenade01_name(row.spell), row.item, unsigned(row.property),
            kja_item_runtime::pending.request.token, power, cook, unsigned(row.count));
        grenade01_scan();
        grenade01_toast("thrown");
        return true;
    }
    ++grenade01_refused;
    const char* why = r == 1                       ? "grenade in flight"
                      : !kja_item_runtime::enabled ? "items_bridge=0"
                      : !kja_item_runtime::active  ? "JKA mode not live"
                                                   : "K2 refused (CanUse)";
    grenade01_toast(why);
    log("GRENADE01 refused spell=%u route=%d reason=%s", row.spell, r, why);
    return false;
}
#include "ordnance243_runtime_v001.inl"
// World (K2 metres) -> GL viewport pixels through the last rendered K2 camera (pos +0xA8, quat WXYZ +0xB4, vertical fov
// +0x204; local -Z forward, +Y up, +X right - the testcam contract). False = behind the camera.
bool grenade01_project(const kja_vec3& p, int vw, int vh, float& x, float& y) {
    if (!camera_valid) return false;
    const float w = camera_q[0], qx = camera_q[1], qy = camera_q[2], qz = camera_q[3];
    const float dx = p.x - camera_observed.x, dy = p.y - camera_observed.y, dz = p.z - camera_observed.z;
    const float r0 = (1 - 2 * (qy * qy + qz * qz)) * dx + 2 * (qx * qy + w * qz) * dy + 2 * (qx * qz - w * qy) * dz;
    const float r1 = 2 * (qx * qy - w * qz) * dx + (1 - 2 * (qx * qx + qz * qz)) * dy + 2 * (qy * qz + w * qx) * dz;
    const float r2 = 2 * (qx * qz + w * qy) * dx + 2 * (qy * qz - w * qx) * dy + (1 - 2 * (qx * qx + qy * qy)) * dz;
    if (r2 >= -.05f) return false;
    float fov = camera_fov > 3.2f ? camera_fov * 3.14159265f / 180.f : camera_fov;
    if (!(fov > .1f && fov < 3.f)) fov = 1.f;
    const float f = (vh * .5f) / std::tan(fov * .5f);
    x = vw * .5f + r0 / -r2 * f;
    y = vh * .5f + r1 / -r2 * f;
    return std::isfinite(x) && std::isfinite(y);
}
// The arc is now a soft-edged ribbon whose width follows perspective, with a pulse travelling toward the landing; the
// landing marker is a filled blast disc with a glowing rim, a centre mark and a short vertical beacon. Still a HUD-pass
// overlay with no depth test; nothing else changes.
bool grenade01_project_ppm(const kja_vec3& p, int vw, int vh, float& x, float& y, float& ppm) {
    if (!camera_valid) return false;
    const float w = camera_q[0], qx = camera_q[1], qy = camera_q[2], qz = camera_q[3];
    const float dx = p.x - camera_observed.x, dy = p.y - camera_observed.y, dz = p.z - camera_observed.z;
    const float r0 = (1 - 2 * (qy * qy + qz * qz)) * dx + 2 * (qx * qy + w * qz) * dy + 2 * (qx * qz - w * qy) * dz;
    const float r1 = 2 * (qx * qy - w * qz) * dx + (1 - 2 * (qx * qx + qz * qz)) * dy + 2 * (qy * qz + w * qx) * dz;
    const float r2 = 2 * (qx * qz + w * qy) * dx + 2 * (qy * qz - w * qx) * dy + (1 - 2 * (qx * qx + qy * qy)) * dz;
    if (r2 >= -.05f) return false;
    float fov = camera_fov > 3.2f ? camera_fov * 3.14159265f / 180.f : camera_fov;
    if (!(fov > .1f && fov < 3.f)) fov = 1.f;
    const float f = (vh * .5f) / std::tan(fov * .5f);
    x = vw * .5f + r0 / -r2 * f;
    y = vh * .5f + r1 / -r2 * f;
    ppm = f / -r2; // pixels per metre at this depth
    return std::isfinite(x) && std::isfinite(y) && std::isfinite(ppm);
}

#include "ordnance243_hud_v001.inl"
void grenade01_status() {
    log("GRENADE01 status on=%d key=%s types=%d selected=%u(%s) aiming=%d throws=%u refused=%u cycles=%u swallowed=%u ctrl_passed=%u wheel_consumed=%u",
        int(grenade01_cfg.on), kja_input::key_name(grenade01_cfg.dik).c_str(), grenade01_nrows, grenade01_selected,
        grenade01_name(grenade01_selected), int(grenade01_aiming), grenade01_throws, grenade01_refused,
        grenade01_cycles, grenade01_swallowed, grenade01_stealth_pass, grenade01_wheel_consumed);
    log("BH13M status launcher=%d ready=%d fires=%u refused=%u mag_sling=%u it01_guard=%u", int(bh13m_cfg.launcher),
        int(bh13m_ready), bh13m_fires, bh13m_refused, bh13m_magsling, kja_item_runtime::bh13m_guarded);
    grenade13n_status();
}

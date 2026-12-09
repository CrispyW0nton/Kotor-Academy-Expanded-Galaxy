#pragma once
// K2 bridge runtime of the heavy repeater heat feature. Game thread only (called from kja_cb_native::Runtime::tick,
// after BLASTER01's tick). Every native call is SEH-guarded and latches its own feature off.
//   * publishes the HEAT01 cfg block every bridge frame.
//   * the player's Rapid Shot tier (feats 30/92/26, BLASTER01's GetHasFeat 0x6b83f0) every 500 ms; a LOWER reading must
//     repeat 3 times (1.5 s) before it is published (FEATHOLD01: the shared feat query fails for 1-2 frames about every
//     1.1 s live).
//   * the optional vent key (heat01_vent=1, VK heat01_vent_vk, edge while K2 is the foreground process).
//   * reads the JA status block (HUD arc) and its cue ring: overheat / vent / NPC vent+lock -> K2 visualeffects row
//     heat01_vfx_vent at the muzzle (K2 renders; the hidden JA cannot show its own muzzle smoke).
//   * verdict echo (heat01_echo_ms): a TEMPO01 rate-defended heat-family contact is presented as the echo of this
//     attacker's last K2 verdict on that target (echo-hit: blaster impact + ammo impact sound; echo-miss / glance:
//     impact-ground spark; saber defender: deflection spark). No native MISS text, no damage: only rolled contacts show
//     K2's damage number or MISS.
//   * telemetry: "HEAT01 status..." and "TEMPO01 out..." every 5 s while heat-family fire moves (heat01_log).
#include "heat_keys_HEAT01_v001.h"
#include "combat_feedback_FX01_v001.h"
#include "blasters_native_BLASTER01_v001.h"
#include "combat_tempo_TEMPO01_v001.h"
namespace kja_heat_native {
inline bool (*devcon_input_blocked)() = nullptr;
struct Map {
    HANDLE handle = nullptr;
    kja_heat::Shared* data = nullptr;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open() {
        if (!data) {
            char name[128] = KJA_HEAT_NAME, suffix[48]{};
            const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
            if (n) {
                if (n >= sizeof(suffix)) return false;
                for (DWORD i = 0; i < n; ++i)
                    if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
                          (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
                        return false;
                strcat_s(name, ".");
                strcat_s(name, suffix);
            }
            handle =
                CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(kja_heat::Shared), name);
            if (!handle) return false;
            const bool created = GetLastError() != ERROR_ALREADY_EXISTS;
            data = static_cast<kja_heat::Shared*>(
                switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(kja_heat::Shared),
                                        "heat_native_HEAT01_v001.h:31", [this] { return open(); }));
            if (!data) {
                close();
                return false;
            }
            if (created) {
                data->version = kja_heat::Version;
                data->bytes = sizeof(kja_heat::Shared);
                InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), LONG(kja_heat::Magic));
            }
        }
        MemoryBarrier();
        return data->magic == kja_heat::Magic && data->version == kja_heat::Version &&
               data->bytes == sizeof(kja_heat::Shared);
    }
};
struct Counters {
    uint32_t contacts = 0, rolled = 0, hits = 0, dmg = 0, echo_hit = 0, echo_miss = 0, glance = 0, block = 0,
             miss_text = 0, deflect_k2 = 0;
};
struct Funnel {
    uint32_t seen = 0, route = 0, gate = 0, veto = 0, tempo_ok = 0, rolled = 0, echo = 0;
};
struct Runtime {
    Map map;
    kja_heat::Echo echo;
    kja_heat::Groups groups;
    kja_heat::Status status{};
    bool have_status = false;
    uint32_t events_seen = 0;
    bool events_synced = false;
    uint32_t tier = 0, tier_low = 0, tier_low_count = 0;
    uint64_t tier_next = 0;
    bool tier_fault = false;
    uint32_t vent_presses = 0;
    bool vent_down = false;
    Counters out, in, out_w, in_w;
    Funnel funnel, funnel_w;
    kja_heat::Status window{};
    bool window_have = false;
    uint64_t line_next = 0;
    int heat_max_w = 0;
    bool vfx_fault = false;
    uint32_t vfx_played = 0, events_played = 0;
    void (*log)(const char*, ...) = nullptr;
};
inline Runtime rt;
inline double now_ms() {
    return double(kja_cb::now()) * 1000.0 / double(kja_cb::frequency());
}
// Echo/glance presentation applies to heat families, or to every blaster with heat01_glance_families=all.
inline bool echo_family(uint32_t weapon_class) {
    if (kja_heat::family_of(weapon_class) != kja_heat::FamNone) return true;
    return kja_heat_keys::k().glance_all &&
           (weapon_class == KJA_W_PISTOL || weapon_class == KJA_W_RIFLE || weapon_class == KJA_W_SNIPER);
}
// Telemetry coverage is separate from echo/group policy: HEAT02 heats every ranged class.
inline bool count_family(uint32_t weapon_class) {
    return echo_family(weapon_class) || (kja_heat_keys::k().blaster13l_telemetry && kja_blaster::ranged(weapon_class));
}
inline bool area_vfx(uint32_t id, uint32_t row, const kja_vec3& p) {
    if (rt.vfx_fault || !row) return false;
    __try {
        const auto cc = kja_fb::ccreature(id);
        if (!cc) return false;
        const auto area = kja_fb::at<uintptr_t>(cc, 0x20);
        if (!area) return false;
        ++rt.vfx_played;
        return reinterpret_cast<kja_fb::AreaVfx>(0x7a7ac0)(area, row, p.x, p.y, p.z) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        rt.vfx_fault = true;
        if (rt.log) rt.log("HEAT01 vfx fault; HEAT01 visuals latched off");
        return false;
    }
}
inline uint32_t query_tier(uint32_t player) {
    if (rt.tier_fault) return rt.tier;
    __try {
        const auto c = kja_blaster_native::actor(player);
        if (!c) return rt.tier;
        const auto st = kja_blaster_native::at<uintptr_t>(c, 0x1198);
        if (!st) return rt.tier;
        return kja_heat::rapid_tier_of(kja_blaster_native::has(st, 30), kja_blaster_native::has(st, 92),
                                       kja_blaster_native::has(st, 26));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        rt.tier_fault = true;
        if (rt.log) rt.log("HEAT01 feat query fault; Rapid tier held at %u", rt.tier);
        return rt.tier;
    }
}
inline void update_tier(uint32_t player, uint64_t now, uint64_t freq) {
    if (now < rt.tier_next) return;
    rt.tier_next = now + freq / 2;
    const uint32_t q = query_tier(player);
    if (q >= rt.tier) {
        if (q != rt.tier && rt.log && kja_heat_keys::k().log) rt.log("HEAT01 rapid tier %u -> %u", rt.tier, q);
        rt.tier = q;
        rt.tier_low_count = 0;
        return;
    }
    if (q != rt.tier_low) {
        rt.tier_low = q;
        rt.tier_low_count = 0;
    }
    if (++rt.tier_low_count >= 3) {
        if (rt.log && kja_heat_keys::k().log) rt.log("HEAT01 rapid tier %u -> %u (held 1.5 s)", rt.tier, q);
        rt.tier = q;
        rt.tier_low_count = 0;
    }
}
inline bool k2_foreground() {
    const HWND w = GetForegroundWindow();
    DWORD pid = 0;
    if (w) GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}
inline void events(uint32_t player) {
    const auto& K = kja_heat_keys::k();
    const auto& s = rt.status;
    if (!rt.events_synced) {
        rt.events_seen = s.event_head;
        rt.events_synced = true;
        return;
    }
    if (s.event_head - rt.events_seen > kja_heat::EventRing) rt.events_seen = s.event_head - kja_heat::EventRing;
    while (rt.events_seen != s.event_head) {
        const uint32_t seq = ++rt.events_seen;
        if (!seq) continue;
        const kja_heat::Event& e = s.events[(seq - 1u) % kja_heat::EventRing];
        if (e.seq != seq) continue;
        if (e.kind == kja_heat::EV_OVERHEAT || e.kind == kja_heat::EV_VENT || e.kind == kja_heat::EV_NPC_VENT ||
            e.kind == kja_heat::EV_NPC_LOCK) {
            const kja_vec3 p{e.point[0], e.point[1], e.point[2]};
            if (std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z)) {
                area_vfx(player, uint32_t(K.vfx_vent), p);
                ++rt.events_played;
            }
        }
    }
}
// Every bridge frame on the combat game thread.
inline void tick(const kja_cb_k2& s, const kja_loadout& gear, void (*log)(const char*, ...)) {
    rt.log = log;
    const auto& K = kja_heat_keys::k();
    if (!rt.map.open()) return;
    const uint64_t now = kja_cb::now(), freq = kja_cb::frequency();
    if (K.enabled && s.player_id && s.player_id != KJA_ITEM_NONE) update_tier(s.player_id, now, freq);
    if (K.enabled && K.vent) {
        const bool down =
            !(devcon_input_blocked && devcon_input_blocked()) && (GetAsyncKeyState(K.vent_vk) & 0x8000) != 0;
        if (down && !rt.vent_down && k2_foreground() && s.combat_mode == KJA_COMBAT_ACTION &&
            (s.flags & KJA_CB_ENABLED))
            ++rt.vent_presses;
        rt.vent_down = down;
    }
    const auto& w = gear.right.weapon_class == KJA_W_NONE ? gear.left : gear.right;
    kja_heat::Cfg c =
        kja_heat_keys::build_cfg(K, rt.tier, kja_heat::family_of(w.weapon_class), rt.vent_presses, s.host_epoch, now);
    kja_ads57::spread(c); // The player spread while aiming (blended)
    kja_heat::write_block(rt.map.data->cfg, c);
    if (!K.enabled) {
        rt.have_status = false;
        return;
    }
    kja_heat::Status st{};
    if (kja_heat::read_block(rt.map.data->status, st) && st.qpc && st.qpc <= now && now - st.qpc <= freq) {
        rt.status = st;
        rt.have_status = true;
        events(s.player_id);
    } else
        rt.have_status = false;
    if (rt.have_status && rt.status.heat_x100 > rt.heat_max_w) rt.heat_max_w = rt.status.heat_x100;
    // Telemetry window (5 s): JA cumulative counters diffed, K2 counters reset.
    if (now < rt.line_next) return;
    rt.line_next = now + freq * 5;
    if (!rt.window_have && rt.have_status) {
        rt.window = rt.status;
        rt.window_have = true;
    }
    const auto& a = rt.window;
    const auto& b = rt.status;
    const uint32_t shots = b.shots_total - a.shots_total, npc_shots = b.npc_shots - a.npc_shots;
    const bool moved = shots || npc_shots || rt.out.contacts != rt.out_w.contacts || rt.in.contacts != rt.in_w.contacts;
    if (moved && K.log && log) {
        const Counters o{rt.out.contacts - rt.out_w.contacts,   rt.out.rolled - rt.out_w.rolled,
                         rt.out.hits - rt.out_w.hits,           rt.out.dmg - rt.out_w.dmg,
                         rt.out.echo_hit - rt.out_w.echo_hit,   rt.out.echo_miss - rt.out_w.echo_miss,
                         rt.out.glance - rt.out_w.glance,       rt.out.block - rt.out_w.block,
                         rt.out.miss_text - rt.out_w.miss_text, rt.out.deflect_k2 - rt.out_w.deflect_k2};
        log("HEAT01 status fam=%s shots=%u contacts=%u rolled=%u hits=%u dmg=%u echo_hit=%u echo_miss=%u glance=%u block=%u miss_text=%u "
            "deflect_k2=%u locked_ms=%u overheats=%u heat_max=%d dry=%u pulls=%u npc_shots=%u npc_vents=%u npc_locks=%u tier=%u vfx=%u flags=0x%x counter_scope=%s",
            kja_heat::fam_name(b.fam), shots, o.contacts, o.rolled, o.hits, o.dmg, o.echo_hit, o.echo_miss, o.glance,
            o.block, o.miss_text, o.deflect_k2, b.locked_ms_total - a.locked_ms_total, b.overheats - a.overheats,
            rt.heat_max_w / 100, b.dry_fires - a.dry_fires, b.pulls - a.pulls, npc_shots, b.npc_vents - a.npc_vents,
            b.npc_locks - a.npc_locks, rt.tier, rt.events_played, b.flags_seen,
            K.blaster13l_telemetry ? "all_ranged" : "legacy_echo");
        const Funnel& f = rt.funnel;
        const Funnel& g = rt.funnel_w;
        log("TEMPO01 out fam=heat seen=%u route=%u gate=%u veto=%u tempo_ok=%u rolled=%u echo=%u", f.seen - g.seen,
            f.route - g.route, f.gate - g.gate, f.veto - g.veto, f.tempo_ok - g.tempo_ok, f.rolled - g.rolled,
            f.echo - g.echo);
        if (rt.in.contacts != rt.in_w.contacts)
            log("HEAT01 in contacts=%u rolled=%u hits=%u dmg=%u echo_hit=%u echo_miss=%u glance=%u block=%u miss_text=%u",
                rt.in.contacts - rt.in_w.contacts, rt.in.rolled - rt.in_w.rolled, rt.in.hits - rt.in_w.hits,
                rt.in.dmg - rt.in_w.dmg, rt.in.echo_hit - rt.in_w.echo_hit, rt.in.echo_miss - rt.in_w.echo_miss,
                rt.in.glance - rt.in_w.glance, rt.in.block - rt.in_w.block, rt.in.miss_text - rt.in_w.miss_text);
    }
    rt.out_w = rt.out;
    rt.in_w = rt.in;
    rt.funnel_w = rt.funnel;
    rt.heat_max_w = 0;
    if (rt.have_status) rt.window = rt.status;
}
// A rolled K2 verdict on a heat-family blaster contact: remember it for the echo, count it.
inline void note_rolled(const kja_cb::DamageRequest& r, const kja_cb_event& e, int result, int damage, bool incoming) {
    const auto& K = kja_heat_keys::k();
    if (!K.enabled || r.kind != KJA_CB_BLASTER || !count_family(e.weapon_class)) return;
    if (echo_family(e.weapon_class)) rt.echo.note(r.attacker, r.target, result, now_ms());
    Counters& c = incoming ? rt.in : rt.out;
    ++c.contacts;
    ++c.rolled;
    if (result >= 1 && result <= 3) {
        ++c.hits;
        if (damage > 0) c.dmg += uint32_t(damage);
    } else if (result == KJA_CB_MISS)
        ++c.miss_text;
    else if (result == KJA_CB_DEFLECT || result == KJA_CB_REFLECT)
        ++c.deflect_k2;
}
// A TEMPO01 rate-defended contact. True = presented here (echo / glance / block, no text, no damage).
inline bool present_defended(const kja_cb::DamageRequest& r, const kja_cb_event& e, const kja_cb_k2& s,
                             const kja_loadout& gear, bool incoming) {
    const auto& K = kja_heat_keys::k();
    if (K.enabled && K.blaster13l_telemetry && r.kind == KJA_CB_BLASTER && !echo_family(e.weapon_class) &&
        count_family(e.weapon_class))
        ++(incoming ? rt.in : rt.out).contacts;
    if (!K.enabled || K.echo_ms <= 0 || r.kind != KJA_CB_BLASTER || !echo_family(e.weapon_class)) return false;
    // heat01_player_saber_block=1 treats the lightsaber-holding player as a saber defender (P_BLOCK, not echo_hit).
    const bool saber = (r.target_flags & KJA_CB_SABER_DEFENDER) != 0 ||
                       kja_heat::player_saber_block(K.player_saber_block, incoming, r.target, s.player_id, gear);
    const uint32_t p = rt.echo.classify(r.attacker, r.target, now_ms(), double(K.echo_ms), saber);
    Counters& c = incoming ? rt.in : rt.out;
    ++c.contacts;
    if (!incoming && r.attacker == s.player_id) ++rt.funnel.echo;
    int row = 0;
    switch (p) {
        case kja_heat::P_ECHO_HIT:
            ++c.echo_hit;
            row = K.vfx_echo_hit;
            break;
        case kja_heat::P_ECHO_MISS:
            ++c.echo_miss;
            row = K.vfx_echo_miss;
            break;
        case kja_heat::P_BLOCK:
            ++c.block;
            row = K.vfx_block;
            break;
        default:
            ++c.glance;
            row = K.vfx_echo_miss;
            break;
    }
    area_vfx(r.target, uint32_t(row), r.point);
    if (p == kja_heat::P_ECHO_HIT && !rt.vfx_fault) {
        __try {
            const auto& w = r.hand ? gear.left : gear.right;
            const uint32_t src = r.source == KJA_ITEM_NONE ? r.attacker : r.source;
            const uint32_t base =
                src == s.player_id
                    ? w.base_item
                    : (kja_cb_native::enemy.base_item ? kja_cb_native::enemy.base_item(src, r.hand) : KJA_BASE_NONE);
            kja_vfx_ammo ammo{};
            if (base != KJA_BASE_NONE && kja_vfx_native::ammo(base, 0, ammo)) kja_fb::play3d(ammo.impact, r.point);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            rt.vfx_fault = true;
        }
    }
    return true;
}
// Roll groups (outgoing heat-family blaster contacts only; incoming NPC bolts keep per-bolt TEMPO01 charging).
inline bool group_contact(const kja_cb_event& e, const kja_cb::DamageRequest& r, bool incoming) {
    const auto& K = kja_heat_keys::k();
    return K.enabled && !incoming && r.kind == KJA_CB_BLASTER &&
           kja_heat::family_of(e.weapon_class) != kja_heat::FamNone;
}
inline bool group_skip(const kja_cb_event& e, const kja_cb::DamageRequest& r, bool incoming) {
    if (!group_contact(e, r, incoming)) return false;
    const auto& K = kja_heat_keys::k();
    return rt.groups.rolled(r.attacker, now_ms(), double(K.group_ms), double(K.group_max_ms));
}
inline void group_rolled(const kja_cb_event& e, const kja_cb::DamageRequest& r, bool incoming) {
    if (group_contact(e, r, incoming)) rt.groups.mark(r.attacker);
}
// OUT funnel of the player's heat-family blaster contacts (one call per contact, any outcome).
inline void funnel(const kja_cb_event& e, const kja_cb_k2& s, bool route_ok, bool gate_ok, bool veto_ok,
                   bool tempo_defended, bool dispatch, bool rolled) {
    if (!kja_heat_keys::on() || e.kind != KJA_CB_BLASTER || e.attacker != s.player_id || !count_family(e.weapon_class))
        return;
    auto& f = rt.funnel;
    ++f.seen;
    if (route_ok) ++f.route;
    if (gate_ok) ++f.gate;
    if (veto_ok) ++f.veto;
    if (veto_ok && !tempo_defended) ++f.tempo_ok;
    if (dispatch && rolled) ++f.rolled;
}
inline bool status_fresh(uint64_t now, uint64_t freq) {
    return rt.have_status && rt.status.qpc && now >= rt.status.qpc && now - rt.status.qpc <= freq / 2;
}
}

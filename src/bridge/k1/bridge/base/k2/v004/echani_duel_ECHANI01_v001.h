#pragma once
// The K2 half of the Echani duel in JKA mode. Included by bridge_v004.cpp right after enemy_runtime_ENEMY01_v002.h
// (global scope). Pure rules/state live in protocol/kja_echani_ECHANI01_v001.h; this header adds the native
// reads/writes (SEH, game thread, no pointer kept across frames) and the bridge seams.
//   tick after kja_enemy::runtime.tick: session open/close, floors, Min1HP guard, forfeit flags, logs
//   grant_bits kja_enemy::Runtime::grant_filter, inside post_combat before the npc.v2 publish
//   veto kja_cb_native::EnemyHooks::duel_veto, CB01 after routing and before dispatch (no roll, no damage)
//   cast_refused wraps the L3 AddCastSpellActions predicate: bridge-originated player casts under no-Force rules
//   no_force_now kja_fp02::Gate::lockout: FP02 publishes no Force ranks / jump rank to JA under no-Force rules
// Natives (disassembly + originals/swkotor2.exe disassembly, read-only).
//   Min1HP int at CSWSCreature +0x22C (C: ExecuteCommandSetMinOneHP 0x0069xxxx writes it; CSWSCreatureStats save
//              writes "Min1HP" from *(stats+0x24)+0x22C; DISM04 reads the same field as "immortal").
//   PartyTable CServerExoApp::GetPartyTable 0x0051C8D0 = *(server+4)+0x1F0B4 (C: disassembly); forfeit flags +0x250
//              (C: ExecuteCommandSetForfeitConditions 0x00694980), last violation +0x24C (C: GetLastForfeitViolation
//              0x00686C00; written by CSWSMessage::HandleInput 0x0065BE70 for GUI casts and the equip path for weapons).
//   Damage obeys Min1HP natively (I: the vanilla dojo spar relies on it; CB01 applies a native damage effect).
#include <windows.h>
#include <intrin.h>
#include <cstdio>
#include "../../protocol/kja_echani_ECHANI01_v001.h"
#include "huyang_spar_HUYANG04_v001.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;
namespace kja_echani_native {
using namespace kja_echani;
namespace nat = kja_enemy_native;
constexpr uint32_t NONE = 0x7f000000u;
// Built-in copy of patches/kja_echani_ECHANI01_v001.ini (used when <patches>\kja_echani.ini is absent; the tests
// compare them).
inline const char* const kDefaultProfile = "[profile.echani_duel]\n"
                                           "weapons=unarmed\n"
                                           "melee=1\n"
                                           "ranged=0\n"
                                           "tag=KJA_AtrisDuel\n"
                                           "archetype_default=weequay\n"
                                           "archetype_boss=weequay\n"
                                           "rank_floor=lt\n"
                                           "npc_template_floor=0\n"
                                           "force=none\n"
                                           "kicks=0\n"
                                           "regular_jumps=0\n"
                                           "aggression=4\n"
                                           "evasion=4\n"
                                           "intelligence=4\n"
                                           "reactions=4\n"
                                           "move=3\n"
                                           "default_style=fast\n"
                                           "damage_styles=1:1,2:1,4:1\n"
                                           "flurry_feats=11,91\n"
                                           "power_feats=28,17,83\n"
                                           "prefer_power=0\n"
                                           "flurry_style=fast\n"
                                           "power_style=strong\n"
                                           "normal_cadence=1100\n"
                                           "flurry_cadence=1250\n"
                                           "power_cadence=900\n"
                                           "normal_delay_ms=550\n"
                                           "flurry_delay_ms=420\n"
                                           "power_delay_ms=800\n";

struct Config {
    bool enabled = true; // [kja] echani01 (code default 1: inert unless a duel profile is owned or K2 posts rules)
    char profile[24] =
        "echani_duel";   // [kja] echani01_profile: the kja_enemy_ai.ini profile that marks the Echani opponent
    bool generic = true; // [kja] echani01_generic: vanilla forfeit spars (dojo sisters) get the stand-down too
    uint32_t default_rules = NoForce | NoWeapons; // [kja] echani01_default_rules (Echani session without K2 flags)
    bool force_min1hp = true; // [kja] echani01_force_min1hp: Echani session forces Min1HP on both, restores at the end
    int yield_hp = 1, player_yield_hp = 1; // [kja] echani01_yield_hp / echani01_player_yield_hp (1 = the Min1HP floor)
    bool footwork = true;                  // [kja] echani01_footwork: JA side-steps after a strike (presentation only)
    bool notice = true, log = true;        // [kja] echani01_notice / echani01_log
    uint32_t status_frames = 600;          // [kja] echani01_status_frames (0 = no periodic status line)
};

struct Runtime {
    Config cfg;
    DWORD thread = 0;
    void (*log)(const char*, ...) = nullptr;
    void (*show)(const char*) = nullptr;
    Session s;
    bool huyang_spar = false, huyang_garage = false;
    uint32_t serial = 0, frame = 0;
    Rules rules_now;
    uint32_t k2_flags = 0, k2_violation = 0, logged_flags = 0xffffffffu, logged_violation = 0xffffffffu;
    bool flags_ok = false, faulted = false, cast_lock_ready = false;
    uint32_t vetoes[V_COUNT]{}, casts_locked = 0, fp02_locked_frames = 0, sessions = 0, restores = 0, faults = 0;
    bool (*inner_cast)(uintptr_t, uint32_t) = nullptr; // the ENEMY01 L3 predicate this wraps
    uintptr_t image_lo = 0, image_hi = 0;

    bool game_thread() const { return GetCurrentThreadId() == thread; }
    void fail(const char* where) {
        faulted = true;
        ++faults;
        if (log) log("ECHANI01 FAULT in %s; ECHANI01 latched off (sessions restored)", where);
    }

    int profile_index = -1; // index of cfg.profile in kja_enemy::runtime.cfg after load_profile (-1 = none)
    // Appends the Echani profile to the ENEMY01 table (after kja_enemy::runtime.configure parsed kja_enemy_ai.ini).
    void load_profile(const wchar_t* dir) {
        auto& c = kja_enemy::runtime.cfg;
        const int n0 = c.nprofiles;
        const uint32_t u0 = c.unknown_keys, b0 = c.bad_values;
        static char text[8192];
        const char* src = kDefaultProfile;
        const char* from = "built-in";
        wchar_t path[MAX_PATH];
        swprintf_s(path, MAX_PATH, L"%s\\kja_echani.ini", dir ? dir : L".");
        if (FILE* f = _wfopen(path, L"rb")) {
            const size_t n = fread(text, 1, sizeof(text) - 1, f);
            fclose(f);
            text[n] = 0;
            src = text;
            from = "kja_echani.ini";
        }
        kja_enemy_cfg::parse(src, c, false);
        profile_index = -1;
        for (int i = 0; i < c.nprofiles; ++i)
            if (!strcmp(c.profiles[i].name, cfg.profile)) profile_index = i;
        const bool ok = profile_index >= 0 && c.unknown_keys == u0 && c.bad_values == b0;
        if (log)
            log("ECHANI01 profile %s from=%s index=%d profiles=%d->%d unknown=%u bad=%u%s", cfg.profile, from,
                profile_index, n0, c.nprofiles, c.unknown_keys - u0, c.bad_values - b0,
                ok ? "" : " (Echani AI style unavailable; generic duel rules still apply)");
    }
    void configure(const wchar_t* ini, DWORD gt, void (*logger)(const char*, ...)) {
        thread = gt;
        log = logger;
        auto I = [&](const wchar_t* k, int d, int lo, int hi) {
            int v = int(GetPrivateProfileIntW(L"kja", k, d, ini));
            return v < lo ? lo : v > hi ? hi : v;
        };
        cfg.enabled = I(L"echani01", 1, 0, 1) != 0;
        cfg.generic = I(L"echani01_generic", 1, 0, 1) != 0;
        cfg.default_rules = uint32_t(I(L"echani01_default_rules", int(NoForce | NoWeapons), 0, 255));
        cfg.force_min1hp = I(L"echani01_force_min1hp", 1, 0, 1) != 0;
        cfg.yield_hp = I(L"echani01_yield_hp", 1, 1, 50);
        cfg.player_yield_hp = I(L"echani01_player_yield_hp", 1, 1, 50);
        cfg.footwork = I(L"echani01_footwork", 1, 0, 1) != 0;
        cfg.notice = I(L"echani01_notice", 1, 0, 1) != 0;
        cfg.log = I(L"echani01_log", 1, 0, 1) != 0;
        cfg.status_frames = uint32_t(I(L"echani01_status_frames", 600, 0, 100000));
        {
            wchar_t w[24]{};
            GetPrivateProfileStringW(L"kja", L"echani01_profile", L"echani_duel", w, 24, ini);
            int n = 0;
            for (; n < 23 && w[n]; ++n) cfg.profile[n] = w[n] < 128 ? char(w[n]) : '_';
            cfg.profile[n] = 0;
        }
        const auto* dos = &__ImageBase;
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(reinterpret_cast<const char*>(dos) + dos->e_lfanew);
        image_lo = reinterpret_cast<uintptr_t>(dos);
        image_hi = image_lo + nt->OptionalHeader.SizeOfImage;
        if (log)
            log("ECHANI01 config v001 enabled=%d profile=%s generic=%d default_rules=0x%x force_min1hp=%d yield_hp=%d player_yield_hp=%d footwork=%d notice=%d",
                int(cfg.enabled), cfg.profile, int(cfg.generic), cfg.default_rules, int(cfg.force_min1hp), cfg.yield_hp,
                cfg.player_yield_hp, int(cfg.footwork), int(cfg.notice));
    }
    bool live() const { return cfg.enabled && !faulted && game_thread(); }

    // natives (SEH each; a fault latches ECHANI01 off after restoring) ----
    bool read_forfeit(uint32_t& flags, uint32_t& violation) {
        __try {
            const uintptr_t srv = kja_cb_native::server();
            if (!srv) return false;
            const uintptr_t internal = *reinterpret_cast<uintptr_t*>(srv + 4);
            if (!internal) return false;
            const uintptr_t party = internal + 0x1f0b4;
            flags = *reinterpret_cast<uint32_t*>(party + 0x250);
            violation = *reinterpret_cast<uint32_t*>(party + 0x24c);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool read_min1(uint32_t id, int& v) {
        __try {
            const uintptr_t c = nat::creature(id);
            if (!c) return false;
            v = *reinterpret_cast<int*>(c + 0x22c);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool write_min1(uint32_t id, int v) {
        __try {
            const uintptr_t c = nat::creature(id);
            if (!c) return false;
            *reinterpret_cast<int*>(c + 0x22c) = v ? 1 : 0;
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    Observe observe(uint32_t id, uint32_t player) {
        Observe o{};
        if (id == NONE) return o;
        nat::Facts f{};
        if (!nat::facts(id, f, false)) return o;
        o.exists = f.valid;
        o.hp = f.hp;
        o.max_hp = f.max_hp;
        o.area = f.area;
        read_min1(id, o.min1);
        o.hostile = player != NONE && (nat::is_enemy(id, player) || nat::is_enemy(player, id));
        return o;
    }
    static bool huyang_yield(const kja_huyang04::Lesson* lesson, bool garage, int hp, int max_hp) {
        if (!garage) return kja_huyang04::threshold_reached(lesson, hp, max_hp);
        return lesson && hp > 0 && max_hp > 0 && std::int64_t(hp) * 3 <= std::int64_t(max_hp);
    }
    bool huyang_in_garage_ring(uint32_t id, uint32_t area) {
        nat::Facts f{};
        if (!nat::facts(id, f, false) || !f.valid || f.area != area) return false;
        const float dx = f.feet.x - 60.31f, dy = f.feet.y - 33.51f;
        return dx * dx + dy * dy <= 2.50f * 2.50f && f.feet.z >= 1.45f && f.feet.z <= 3.45f;
    }
    void say(Veto v) {
        if (!cfg.notice || !show || v == V_NONE || v >= V_COUNT) return;
        if (s.active) {
            if (s.shown & (1u << v)) return;
            s.shown |= 1u << v;
        }
        show(veto_text(v));
    }

    const kja_huyang04::Lesson* huyang_lesson(uint32_t id, int* hp = nullptr, int* max_hp = nullptr) {
        const char* module = kja_enemy::runtime.module;
        if (strcmp(module, "ebo_m12aa") && strcmp(module, "ebo_m41aa")) return nullptr;
        char tag[32]{};
        kja_companion_native::tag(id, tag);
        if (!kja_huyang04::is_station(module, tag)) return nullptr;
        nat::Facts f{};
        if (!nat::facts(id, f, false) || !f.valid || f.hp <= 0) return nullptr;
        if (hp) *hp = f.hp;
        if (max_hp) *max_hp = f.max_hp;
        return kja_huyang04::lesson(f.form);
    }

    // session ----
    void begin(int slot, uint32_t id, bool echani, uint32_t player, uint32_t area, const Observe& o) {
        s = Session{};
        s.active = true;
        s.echani = echani;
        s.opponent = id;
        s.player = player;
        s.area = area;
        s.serial = ++serial;
        s.began_ms = GetTickCount64();
        ++sessions;
        int pm = 0;
        const bool pk = read_min1(player, pm);
        s.npc_min1.known = true;
        s.npc_min1.original = o.min1;
        s.player_min1.known = pk;
        s.player_min1.original = pm;
        if (echani && cfg.force_min1hp) {
            if (o.min1 == 0 && write_min1(id, 1)) s.npc_min1.forced = true;
            if (pk && pm == 0 && write_min1(player, 1)) s.player_min1.forced = true;
        }
        if (log)
            log("ECHANI01 duel begin serial=%u slot=%d id=%08x echani=%d player=%08x hp=%d/%d min1hp npc=%d->%d player=%d->%d k2_rules=0x%x rules=0x%x",
                s.serial, slot, id, int(echani), player, o.hp, o.max_hp, o.min1, s.npc_min1.forced ? 1 : o.min1, pm,
                s.player_min1.forced ? 1 : pm, k2_flags, kja_echani::rules(k2_flags, echani, cfg.default_rules).flags);
    }
    void end(End why) {
        if (!s.active) return;
        int now_npc = -1, now_player = -1;
        read_min1(s.opponent, now_npc);
        read_min1(s.player, now_player);
        bool rn = false, rp = false;
        if (restore_needed(s.npc_min1, now_npc)) rn = write_min1(s.opponent, s.npc_min1.original);
        if (restore_needed(s.player_min1, now_player)) rp = write_min1(s.player, s.player_min1.original);
        restores += uint32_t(rn) + uint32_t(rp);
        if (log)
            log("ECHANI01 duel end serial=%u id=%08x reason=%s ms=%llu yield=%d player_down=%d restored npc_min1hp=%d player_min1hp=%d vetoes=%u/%u/%u/%u/%u/%u",
                s.serial, s.opponent, end_name(why), static_cast<unsigned long long>(GetTickCount64() - s.began_ms),
                int(s.yield), int(s.player_down), int(rn), int(rp), vetoes[V_WEAPON], vetoes[V_RANGED], vetoes[V_SABER],
                vetoes[V_YIELD], vetoes[V_PLAYER_DOWN], vetoes[V_FORCE]);
        s = Session{};
        huyang_spar = false;
        huyang_garage = false;
    }
    bool profile_is_echani(int profile) const {
        const auto& c = kja_enemy::runtime.cfg;
        return profile >= 0 && profile < c.nprofiles && !strcmp(c.profiles[profile].name, cfg.profile);
    }
    // After kja_enemy::runtime.tick: the owned set and player/area are current for this frame.
    void tick(bool loading) {
        if (!game_thread()) return;
        ++frame;
        if (!cfg.enabled || faulted) {
            if (s.active) end(E_DISABLED);
            rules_now = Rules{};
            return;
        }
        auto& er = kja_enemy::runtime;
        flags_ok = read_forfeit(k2_flags, k2_violation);
        if (!flags_ok) {
            k2_flags = 0;
            k2_violation = 0;
        }
        if (log && cfg.log && flags_ok && (k2_flags != logged_flags || k2_violation != logged_violation)) {
            if (logged_flags != 0xffffffffu || k2_flags || k2_violation)
                log("ECHANI01 forfeit k2 flags=0x%x last_violation=0x%x (SetForfeitConditions / GetLastForfeitViolation)",
                    k2_flags, k2_violation);
            logged_flags = k2_flags;
            logged_violation = k2_violation;
        }
        const uint32_t player = er.player, area = er.area;
        if (s.active) {
            const Observe o = observe(s.opponent, s.player);
            const End why = player != s.player ? E_REPLACED : step_end(s, o, area, loading);
            if (why != E_NONE)
                end(why);
            else {
                const auto* lesson = huyang_spar ? huyang_lesson(s.opponent) : nullptr;
                const bool y =
                    huyang_spar ? huyang_yield(lesson, huyang_garage, o.hp, o.max_hp) : down(o.hp, cfg.yield_hp);
                int php = 0;
                {
                    nat::Facts pf{};
                    if (nat::facts(s.player, pf, false)) php = pf.hp;
                }
                const bool pd = !huyang_garage && down(php, cfg.player_yield_hp);
                if (y != s.yield) {
                    s.yield = y;
                    s.yield_ms = GetTickCount64();
                    if (log)
                        log("ECHANI01 %s serial=%u id=%08x hp=%d/%d min1hp=%d owned=%d", y ? "yield" : "yield cleared",
                            s.serial, s.opponent, o.hp, o.max_hp, o.min1, int(er.owner.find_owning(s.opponent) >= 0));
                    if (y) say(V_YIELD);
                }
                if (pd != s.player_down) {
                    s.player_down = pd;
                    s.down_ms = GetTickCount64();
                    if (log)
                        log("ECHANI01 %s serial=%u player=%08x hp=%d", pd ? "player_down" : "player_down cleared",
                            s.serial, s.player, php);
                    if (pd) say(V_PLAYER_DOWN);
                }
            }
        }
        if (!s.active && !loading && er.live()) {
            for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) {
                if (er.owner.slot[i].state != KJA_NPC_OWNED) continue;
                const auto& g = er.slot[i].grant;
                const uint32_t id = er.owner.slot[i].object_id;
                const bool melee = kja_echani::melee_grant(g);
                if (!melee) continue;
                const bool ech = profile_is_echani(er.slot[i].profile);
                int m1 = 0;
                read_min1(id, m1);
                int pm1 = 0;
                const bool hy = m1 != 0 && huyang_lesson(id) && read_min1(player, pm1) && pm1 != 0;
                if (!hy && !qualifies(ech, cfg.generic, melee, m1, flags_ok ? k2_flags : 0)) continue;
                const Observe o = observe(id, player);
                if (!o.exists || !o.hostile || o.hp <= 0) continue;
                huyang_spar = hy;
                // Capture at admission. Leaving the ring cannot turn the gate off.
                huyang_garage = hy && huyang_in_garage_ring(id, area);
                begin(i, id, ech && !hy, player, area, o);
                if (hy && log) log("HUYANG04 bridge_duel id=%08x serial=%u", id, s.serial);
                break;
            }
        }
        rules_now = kja_echani::rules(flags_ok ? k2_flags : 0, s.active && s.echani, cfg.default_rules);
        if (rules_now.no_force()) ++fp02_locked_frames;
        if (log && cfg.status_frames && s.active && frame % cfg.status_frames == 0)
            log("ECHANI01 status serial=%u id=%08x rules=0x%x k2=%d yield=%d player_down=%d vetoes=%u/%u/%u/%u/%u casts_locked=%u fp02_frames=%u faults=%u",
                s.serial, s.opponent, rules_now.flags, int(rules_now.from_k2), int(s.yield), int(s.player_down),
                vetoes[V_WEAPON], vetoes[V_RANGED], vetoes[V_SABER], vetoes[V_YIELD], vetoes[V_PLAYER_DOWN],
                casts_locked, fp02_locked_frames, faults);
    }
    // seams ----
    void grant_bits(int, kja_npc_grant& g) {
        // Never touch a non-melee grant: ENEMYAI04/AIDROID02 pack bits 6-31 of ranged grants (burst 22-25, cooldown
        // 26-29), allies keep their follow radius in bits 16-31.
        if (!kja_echani::melee_grant(g)) return;
        const bool mine = cfg.enabled && !faulted && s.active && g.object_id == s.opponent;
        g.flags = with_bits(g.flags, mine, mine && s.yield, mine && s.player_down, mine && s.echani && cfg.footwork);
        if (mine && huyang_spar && g.right.weapon_class == KJA_W_SABER) {
            const auto* lesson = huyang_lesson(g.object_id);
            if (lesson) {
                g.saber_style = lesson->style;
                g.styles_known = uint8_t(1u << lesson->style);
            }
        }
    }
    // True = refuse this contact (no roll, no damage). Player OUT: weapon rules + floors; NPC IN: floors.
    bool veto(const kja_cb_event& e, const kja_cb::DamageRequest& req, const kja_loadout& gear, bool incoming) {
        if (!live()) return false;
        const bool pair = (req.attacker == s.opponent && req.target == s.player) ||
                          (req.attacker == s.player && req.target == s.opponent);
        if (huyang_garage && s.active) {
            const bool participant = req.attacker == s.player || req.target == s.player || req.attacker == s.opponent ||
                                     req.target == s.opponent;
            if (participant &&
                (!pair || !huyang_in_garage_ring(s.opponent, s.area) || !huyang_in_garage_ring(s.player, s.area)))
                return true;
        }
        if (huyang_spar && s.active && pair) {
            int hp = 0, max_hp = 0;
            const auto* lesson = huyang_lesson(s.opponent, &hp, &max_hp);
            nat::Facts player{};
            if (nat::facts(s.player, player, false) && down(player.hp, 1)) return true;
            if (huyang_yield(lesson, huyang_garage, hp, max_hp)) return true;
        }
        Veto v = V_NONE;
        if (incoming)
            v = npc_in(s.active && req.attacker == s.opponent, s.yield, s.player_down);
        else if (req.attacker == kja_enemy::runtime.player) {
            const bool kick = e.hand == KJA_NPC_HAND_KICK;
            const uint32_t cls =
                kick ? uint32_t(KJA_W_NONE) : (req.hand ? gear.left.weapon_class : gear.right.weapon_class);
            v = player_out(rules_now, cls, s.active && req.target == s.opponent, s.yield, s.player_down);
        }
        if (v == V_NONE) return false;
        ++vetoes[v];
        say(v);
        if (log && cfg.log && vetoes[v] <= 8)
            log("ECHANI01 veto %s dir=%s attacker=%08x target=%08x hand=%u class=%u rules=0x%x serial=%u", veto_name(v),
                incoming ? "IN" : "OUT", req.attacker, req.target, req.hand,
                incoming ? 0u : (req.hand ? gear.left.weapon_class : gear.right.weapon_class), rules_now.flags,
                s.serial);
        return true;
    }
    // L3 wrapper body. Caller = the return address of the AddCastSpellActions call (kja_cast_gate::last_caller).
    bool cast_refused(uintptr_t creature, uint32_t spell, uintptr_t caller) {
        if (inner_cast && inner_cast(creature, spell)) return true; // ENEMY01 owned-caster refusal first, unchanged
        if (!live() || !rules_now.no_force()) return false;
        const uint32_t id = kja_enemy::Runtime::id_of(creature);
        const bool bridge = caller >= image_lo && caller < image_hi;
        if (!lock_cast(rules_now, id == kja_enemy::runtime.player && id != NONE, bridge)) return false;
        ++casts_locked;
        ++vetoes[V_FORCE];
        say(V_FORCE);
        if (log && cfg.log && casts_locked <= 8)
            log("ECHANI01 cast locked spell=%u caster=%08x rules=0x%x k2=%d serial=%u (K2 GUI casts keep the native forfeit)",
                spell, id, rules_now.flags, int(rules_now.from_k2), s.serial);
        return true;
    }
    bool no_force_now() const { return cfg.enabled && !faulted && rules_now.no_force(); }
    void shutdown_restore() {
        if (s.active) end(E_DISABLED);
    }
};
inline Runtime runtime;
// free adapters (no captures)
inline void hook_grant_bits(int i, kja_npc_grant& g) {
    runtime.grant_bits(i, g);
}
inline bool hook_veto(const kja_cb_event& e, const kja_cb::DamageRequest& r, const kja_loadout& g, bool in) {
    return runtime.veto(e, r, g, in);
}
inline bool hook_cast(uintptr_t c, uint32_t spell) {
    return runtime.cast_refused(c, spell, kja_cast_gate::last_caller);
}
inline bool hook_fp02_lockout() {
    return runtime.no_force_now();
}
} // namespace kja_echani_native

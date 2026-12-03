// TRIG01 v001 (Claude 2026-10-07, c010 round 19): bridge glue for native K2 trigger enter/exit in Live.
// Director 2026-10-07 ~20:15: "when I walk into a module transition in jka mode ... the transition does not trigger".
// Included once by bridge_v004.cpp at global scope (after the ENEMY01/CRUSH02 includes). Callers:
//   takeover()            -> trig01_player(): BEFORE the raw server +0x94 write (keyboard order: subareas, then position)
//   ENEMY01 upkeep        -> trig01_npc():    BEFORE nat::write_server (owned allies; every owned NPC with npcs=2)
//   release_visuals()     -> trig01_reseed(): any hand-back/area/owner change makes the next move destination-only
// [kja] keys: native_triggers (1), native_triggers_npcs (1), native_triggers_max_step_cm (200),
//             native_triggers_min_move_mm (5), native_triggers_log_limit (400).
#include "triggers_native_TRIG01_v001.h"
namespace {
kja_trig01::Config trig01_cfg;
kja_trig01::Stats trig01_stats;
kja_trig01::Track trig01_player_track;
kja_trig01::Table<24> trig01_npc_tracks;
kja_trig01_native::Retail trig01_retail;
unsigned trig01_logged = 0;
bool trig01_npc_block = true;   // KjaFrame: paused/GUI/load/scene/Live off, set before ENEMY01's tick
bool trig01_fault_logged = false;
uint32_t trig01_stats_area = 0;
uint64_t trig01_stats_at = 0, trig01_stats_calls = ~0ull;

void trig01_configure(const wchar_t* ini) {
    trig01_cfg.enabled = GetPrivateProfileIntW(L"kja", L"native_triggers", 1, ini) != 0;
    trig01_cfg.npcs = int((std::min)(2u, GetPrivateProfileIntW(L"kja", L"native_triggers_npcs", 1, ini)));
    trig01_cfg.max_step_m = std::clamp(int(GetPrivateProfileIntW(L"kja", L"native_triggers_max_step_cm", 200, ini)), 25, 1000) / 100.f;
    trig01_cfg.min_move_m = std::clamp(int(GetPrivateProfileIntW(L"kja", L"native_triggers_min_move_mm", 5, ini)), 1, 100) / 1000.f;
    trig01_cfg.log_limit = (std::min)(100000u, GetPrivateProfileIntW(L"kja", L"native_triggers_log_limit", 400, ini));
    kja_trig01_native::thread = game_thread;
    const bool requested = trig01_cfg.enabled;
    const bool q = kja_trig01_native::qualify();
    if (!q) trig01_cfg.enabled = false;
    log("TRIG01 v001 native_triggers=%d npcs=%d max_step_cm=%.0f min_move_mm=%.0f log_limit=%u qualified=%d%s "
        "(UpdateSubareasOnMoveTo 0x005C25E0, click=0, keyboard parity)", int(trig01_cfg.enabled), trig01_cfg.npcs,
        trig01_cfg.max_step_m * 100.f, trig01_cfg.min_move_m * 1000.f, trig01_cfg.log_limit, int(q),
        requested && !q ? " REFUSED (bytes differ; walk-in triggers stay v013)" : "");
}

void trig01_reseed() { trig01_player_track.reseed = true; trig01_npc_tracks.reseed_all(); }

void trig01_names(char* out, size_t cap, const uint32_t* ids, int n) {
    size_t used = 0; out[0] = 0;
    for (int i = 0; i < n && used + 1 < cap; ++i) {
        char one[96]; kja_trig01_native::describe(ids[i], one, sizeof(one));
        const int w = snprintf(out + used, cap - used, "%s%s", i ? "," : "", one);
        if (w < 0) break;
        used += size_t(w); if (used >= cap) { out[cap - 1] = 0; break; }
    }
}

void trig01_stats_line(const char* why) {
    using kja_trig01::Why;
    const auto& s = trig01_stats;
    auto k = [&](Why w) { return (unsigned long long)s.skips[int(w)]; };
    log("TRIG01 stats (%s) calls=%llu segment=%llu destination=%llu changes=%llu enters=%llu exits=%llu faults=%llu "
        "skip: not_moved=%llu transition_pending=%llu load_pending=%llu server_paused=%llu host_blocked=%llu vm_busy=%llu "
        "same_frame=%llu area=%llu", why, (unsigned long long)s.calls, (unsigned long long)s.segment,
        (unsigned long long)s.destination, (unsigned long long)s.changes, (unsigned long long)s.enters,
        (unsigned long long)s.exits, (unsigned long long)s.faults, k(Why::not_moved), k(Why::transition_pending),
        k(Why::load_pending), k(Why::server_paused), k(Why::host_blocked), k(Why::vm_busy), k(Why::same_frame), k(Why::area));
    trig01_stats_calls = s.calls;
}

void trig01_after(const char* who, uint32_t id, uintptr_t creature, kja_trig01::Why prev, const kja_trig01::Result& r,
                  const kja_trig01::P3& to, bool player) {
    using kja_trig01::Why;
    if (r.native == -1 && kja_trig01_native::faulted && !trig01_fault_logged) {
        trig01_fault_logged = true; trig01_cfg.enabled = false;
        log("TRIG01 native fault in UpdateSubareasOnMoveTo who=%s id=%08x; TRIG01 disabled for this session", who, id);
    }
    if (player && r.d.why != prev) {
        if (r.d.why == Why::transition_pending) {
            unsigned tid = 0; kja_trig01_native::transition_id(creature, tid);
            log("TRIG01 hold who=%s id=%08x reason=transition_pending area=%08x transition_id=%u frame=%u", who, id, r.area, tid, frame);
        } else if (r.d.why == Why::load_pending) {
            log("TRIG01 hold who=%s id=%08x reason=load_pending area=%08x frame=%u", who, id, r.area, frame);
        } else if (prev == Why::transition_pending || prev == Why::load_pending) {
            log("TRIG01 resume who=%s id=%08x after=%s now=%s area=%08x frame=%u", who, id, kja_trig01::why_name(prev),
                kja_trig01::why_name(r.d.why), r.area, frame);
        }
    }
    if (r.changed && trig01_logged < trig01_cfg.log_limit) {
        ++trig01_logged;
        char enter[512], exit_[512];
        trig01_names(enter, sizeof(enter), r.ch.enter, r.ch.enters);
        trig01_names(exit_, sizeof(exit_), r.ch.exit, r.ch.exits);
        log("TRIG01 change who=%s id=%08x frame=%u mode=%s enter=[%s] exit=[%s] from=(%.2f,%.2f,%.2f) to=(%.2f,%.2f,%.2f) step=%.2f%s%s",
            who, id, frame, kja_trig01::mode_name(r.d.mode), enter, exit_, r.from.x, r.from.y, r.from.z, to.x, to.y, to.z,
            r.d.step, r.ch.truncated ? " truncated" : "", trig01_logged == trig01_cfg.log_limit ? " (log limit reached)" : "");
    }
    if (player && r.area && r.area != trig01_stats_area) {
        if (trig01_stats_area) trig01_stats_line("area change");
        trig01_stats_area = r.area;
    }
    const uint64_t now = GetTickCount64();
    if (player && now - trig01_stats_at >= 60000 && trig01_stats.calls != trig01_stats_calls) {
        trig01_stats_at = now; trig01_stats_line("60 s");
    }
}

// Live player: called from takeover() with the creature it is about to write.
void trig01_player(uintptr_t creature, uint32_t id, const kja_vec3& feet) {
    if (!trig01_cfg.enabled) return;
    const bool blocked = host.paused || host.gui || host.scripted_reason != 0 || kja_script_blocked(&output) != 0;
    const kja_trig01::P3 to{ feet.x, feet.y, feet.z };
    const auto prev = trig01_player_track.last;
    const auto r = kja_trig01::step(trig01_retail, trig01_player_track, trig01_cfg, trig01_stats, id, creature, frame, to, blocked);
    trig01_after("player", id, creature, prev, r, to, true);
}

// Owned NPC (ENEMY01 commit): ally = COMP01a companion grant.
void trig01_npc(uint32_t id, uintptr_t creature, const kja_vec3& feet, bool ally) {
    if (!trig01_cfg.enabled || trig01_cfg.npcs <= 0 || (trig01_cfg.npcs == 1 && !ally)) return;
    auto& t = trig01_npc_tracks.get(id);
    const kja_trig01::P3 to{ feet.x, feet.y, feet.z };
    const auto prev = t.last;
    const auto r = kja_trig01::step(trig01_retail, t, trig01_cfg, trig01_stats, id, creature, frame, to, trig01_npc_block);
    trig01_after(ally ? "ally" : "npc", id, creature, prev, r, to, false);
}
} // namespace

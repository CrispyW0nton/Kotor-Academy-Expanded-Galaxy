#pragma once
// K2 plays its own footsteps for JA-driven Live bodies (the Exile, owned companions, JA-owned NPCs) on JA's foot
// contacts.
//
// No call-site patch and no hook: from KjaFrame (game thread) it calls CSWCCreature::PlayFootstep 0x00765E90 directly,
// __thiscall(client creature), no stack arguments, plain ret, which is byte-for-byte what the native snd_Footstep
// model-event callback OnCreatureFootstep 0x00762EE0 does (mov ecx,[ebp+0x10]; call 0x765E90; ret). PlayFootstep then
// reads the body's own appearance.footsteptype, the K2 walkmesh surface at +0x24 (the bridge and ENEMY01 keep it on
// JA's feet), picks footstepsounds.<surface>0-2, applies PitchOffset, the player/size priority group and its distance
// gate, plays the 3D one-shot, mutes it under native stealth, and runs the dirt/water footstep visuals and rumble.
// Rolling rows (T3-M4, G0-T0) return silently inside PlayFootstep, so those stay DROIDSND01's.
//
// Read side: its own read-only view of KJA_POSE_SHM_NAME; per slot only the 96-byte block header is seqlock-read. Late
// K2 body gates, evaluated only when a step is due: the server object's IsDead (vtable +0x94) and
// CSWSCreature::GetIsDebilitated 0x006DAA00. Any SEH fault in a native call latches the module off (logged once); the
// game keeps running without K2 steps.
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include "footstep_FOOTSTEP01_v001.h"
#include "../../protocol/kja_pose_v2.h"

namespace kja_footstep_native {
using namespace kja_footstep_policy;
template <class T> inline T at(uintptr_t base, uintptr_t off) {
    return *reinterpret_cast<const T*>(base + off);
}
using Update = void(__thiscall*)(uintptr_t);
using Server = uintptr_t(__thiscall*)(uintptr_t);
using Predicate = int(__thiscall*)(uintptr_t);
using Debilitated = int(__thiscall*)(uintptr_t, int);
struct Natives {
    Update play = reinterpret_cast<Update>(0x765e90);          // CSWCCreature::PlayFootstep (thiscall, no args, ret)
    Server player_server = reinterpret_cast<Server>(0x77d800); // GetPlayerServerObject (ecx = client creature), ret
    Debilitated debilitated = reinterpret_cast<Debilitated>(0x6daa00); // CSWSCreature::GetIsDebilitated(int), ret 4
    Predicate server_dead = nullptr;                                   // null = virtual server +0x94 (IsDead family)
};
inline Natives natives{};
constexpr uintptr_t off_id = 0x4, off_area = 0x20, off_pos = 0x24, off_anim = 0x48, off_appearance = 0x224;
constexpr int Slots = KJA_POSE_MAX_ENTITIES; // 0 = player, 1..7 = ENEMY01 NPC slots 0..6

// Per-slot body the bridge resolves every frame (game thread). Live=false: not a JA-driven Live body (track disarms).
struct Body {
    bool live = false;
    uintptr_t cc = 0; // client creature (PlayFootstep's this)
    uintptr_t server =
        0; // server creature for the late dead/debilitated reads; 0 = player (resolved via 0x77D800) or skip
    bool player = false;
    uint32_t object_id = 0;   // NPC: the K2 id the pose block must carry; player: 0 (the block carries 0)
    uint32_t gate = G_NONE;   // K2-state gates (Gate bits)
    bool native_clip = false; // ENEMY01 native K2 clip on the body (cwalk droids): its own events own the sound
    bool airborne = false;
    float speed_mps = 0.f;
};
struct FrameIn {
    Body body[Slots];
    uint64_t now_qpc = 0, freq = 1;
};
struct Info {
    int footsteptype = -1;
    char rolling[32]{};
    int row = -1;
};
struct SlotState {
    uintptr_t cc = 0;
    Info info;
    bool first_logged = false;
    uint32_t episode = 0;
};

inline Config cfg{};
inline Track track[Slots];
inline SlotState slot_state[Slots];
inline DWORD thread = 0;
inline bool faulted = false;
inline uint32_t faults = 0, episodes = 0, view_opens = 0, frames = 0;
inline HANDLE view_handle = nullptr;
inline const kja_pose_shared_v2* view_ptr = nullptr;
inline const kja_pose_shared_v2* test_view = nullptr; // tests: an in-process mapping instead of KJA_POSE_SHM_NAME
inline uint64_t view_retry_ms = 0;
inline void (*log)(const char*, ...) = nullptr;
// Bridge: the C2DA cell reader (kja_playdroid_native::cell) for the arm line only; null = row only.
inline bool (*cell)(uintptr_t table, int row, const char* column, char* out, size_t cap) = nullptr;
// CSWRules 2DA arrays (*(0xA1B4D0)+0x130: appearance +0x10, footstepsounds +0x5C), as DROIDSND01/PLAYDROID01 read them.
inline uintptr_t default_arrays() {
    const uintptr_t rules = *reinterpret_cast<uintptr_t*>(0xa1b4d0);
    return rules ? *reinterpret_cast<uintptr_t*>(rules + 0x130) : 0;
}
inline uintptr_t (*arrays_of)() = default_arrays;
inline uint64_t default_clock() {
    return GetTickCount64();
}
inline uint64_t (*clock_ms)() = default_clock;

inline int call_server_dead(uintptr_t s) {
    if (natives.server_dead) return natives.server_dead(s);
    return reinterpret_cast<Predicate>(at<uintptr_t>(at<uintptr_t>(s, 0), 0x94))(s);
}
// Same freshness rule as kja::age_ms: a stamp slightly ahead of K2's clock (< 1 s) is fresh.
inline bool fresh(uint64_t stamp, uint64_t now, uint64_t freq, uint32_t stale_ms) {
    if (!stamp || !freq) return false;
    if (now < stamp) return stamp - now < freq;
    return double(now - stamp) * 1000.0 / double(freq) <= double(stale_ms);
}
inline bool mapping_ok(const kja_pose_shared_v2& h) {
    return h.magic == KJA_POSE_MAGIC && h.version == KJA_POSE_VERSION && h.total_size == sizeof(h) &&
           h.entity_count >= 1 && h.entity_count <= KJA_POSE_MAX_ENTITIES;
}
// Seqlock read of the 96-byte block header only (bones are never copied).
inline bool read_header(const kja_pose_block_v2& src, kja_pose_block_v2& dst) {
    for (int tries = 0; tries < 8; ++tries) {
        const uint32_t a = src.seq;
        MemoryBarrier();
        if (a & 1) continue;
        auto s = reinterpret_cast<const volatile unsigned char*>(&src);
        auto d = reinterpret_cast<unsigned char*>(&dst);
        for (size_t i = 0; i < offsetof(kja_pose_block_v2, bones); ++i) d[i] = s[i];
        MemoryBarrier();
        if (a == src.seq && !(a & 1)) return true;
    }
    return false;
}
inline const kja_pose_shared_v2* view() {
    if (test_view) return test_view;
    if (view_ptr) return view_ptr;
    const uint64_t t = clock_ms();
    if (t < view_retry_ms) return nullptr;
    view_retry_ms = t + 1000;
    view_handle = OpenFileMappingA(FILE_MAP_READ, FALSE, KJA_POSE_SHM_NAME);
    if (!view_handle) return nullptr;
    view_ptr = static_cast<const kja_pose_shared_v2*>(switch08::ipc::map_slot(view_handle, view_ptr, FILE_MAP_READ, 0,
                                                                              0, sizeof(kja_pose_shared_v2),
                                                                              "footstep_native_FOOTSTEP01_v001.h:108"));
    if (!view_ptr) {
        CloseHandle(view_handle);
        view_handle = nullptr;
        return nullptr;
    }
    ++view_opens;
    if (log) log("FOOTSTEP01 pose view open (read-only header reads, slots=%d)", Slots);
    return view_ptr;
}
inline void close_view() {
    if (view_ptr) UnmapViewOfFile(view_ptr);
    if (view_handle) CloseHandle(view_handle);
    view_ptr = nullptr;
    view_handle = nullptr;
}
// The Live player's client creature: CClientExoApp (*0xA1B4A4)+4 -> GetPlayerCreature 0x0073F450, the body takeover
// writes.
inline uintptr_t client_player() {
    __try {
        const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
        void* client = app ? *reinterpret_cast<void**>(app + 4) : nullptr;
        return client ? reinterpret_cast<uintptr_t(__thiscall*)(void*)>(0x73f450)(client) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
inline bool read_body(uintptr_t cc, uint32_t& id, uint16_t& anim) {
    __try {
        id = at<uint32_t>(cc, off_id);
        anim = at<uint16_t>(cc, off_anim);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool describe(uintptr_t cc, Info& out) {
    __try {
        const uintptr_t arrays = arrays_of ? arrays_of() : 0;
        const uintptr_t appearance = arrays ? *reinterpret_cast<uintptr_t*>(arrays + 0x10) : 0,
                        steps = arrays ? *reinterpret_cast<uintptr_t*>(arrays + 0x5c) : 0;
        const uintptr_t cache = at<uintptr_t>(cc, off_appearance);
        if (!cache) return false;
        out.row = int(at<uint16_t>(cache, 0x18));
        if (!cell || !appearance) return true;
        char text[32]{};
        if (cell(appearance, out.row, "footsteptype", text, sizeof(text))) out.footsteptype = atoi(text);
        if (steps && out.footsteptype >= 0) cell(steps, out.footsteptype, "rolling", out.rolling, sizeof(out.rolling));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Late K2 body gates (only when a step is due): IsDead and GetIsDebilitated(0) on the server object. 0 = open.
inline uint32_t late_gates(const Body& b, bool& fault) {
    fault = false;
    __try {
        const uintptr_t s = b.server ? b.server : b.player ? natives.player_server(b.cc) : 0;
        if (!s) return G_NONE;
        uint32_t g = G_NONE;
        if (call_server_dead(s)) g |= G_K2_DEAD;
        if (natives.debilitated(s, 0)) g |= G_DEBILITATED;
        return g;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
        return G_NONE;
    }
}
inline bool play_native(uintptr_t cc) {
    __try {
        natives.play(cc);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline void log_disarm(int s, const Key& k, const Counters& c, const char* why) {
    if (!log) return;
    log("FOOTSTEP01 disarm slot=%d id=%08x why=%s events=%u played=%u lands=%u skipped_native=%u gated=%u still=%u air=%u burst=%u "
        "resync=%u faults=%u",
        s, s ? k.object_id : k.body, why, c.events, c.played, c.lands, c.skipped_native, c.gated, c.still, c.air,
        c.burst, c.resync, c.faults);
}
inline void disarm_all(const char* why) {
    for (int s = 0; s < Slots; ++s)
        if (track[s].armed) {
            log_disarm(s, track[s].key, track[s].c, why);
            disarm(track[s]);
        }
}
inline void latch_fault(const char* where, int s) {
    faulted = true;
    ++faults;
    if (log)
        log("FOOTSTEP01 fault in %s slot=%d; FOOTSTEP01 off until restart (no K2 steps, game unaffected)", where, s);
    disarm_all("fault");
}

inline void frame(const FrameIn& in) {
    if (!cfg.enabled || faulted) return;
    if (GetCurrentThreadId() != thread) return;
    ++frames;
    const kja_pose_shared_v2* m = view();
    const bool header_ok = m && mapping_ok(*m);
    const uint64_t now_ms = clock_ms();
    for (int s = 0; s < Slots; ++s) {
        const Body& b = in.body[s];
        Track& t = track[s];
        SlotState& ss = slot_state[s];
        Frame f;
        f.now_ms = now_ms;
        f.gate = b.gate;
        f.airborne = b.airborne;
        f.speed_mps = std::isfinite(b.speed_mps) ? b.speed_mps : 0.f;
        kja_pose_block_v2 h;
        if ((s == 0 || cfg.npc) && header_ok && m->entity_count > uint32_t(s) && read_header(m->entities[s], h)) {
            f.present = true;
            f.owned = (h.flags & KJA_POSE_JA_OWNED) != 0;
            f.fresh = fresh(h.qpc, in.now_qpc, in.freq, cfg.stale_ms);
            f.word = h.reserved[0];
            f.key.object_id = h.k2_object_id;
            f.key.generation = h.entity_generation;
            f.key.epoch = h.ownership_epoch;
            uint32_t id = 0;
            uint16_t anim = 0;
            const bool same = s == 0 ? h.k2_object_id == 0 : (h.k2_object_id == b.object_id && b.object_id != 0);
            if (b.live && b.cc && same && read_body(b.cc, id, anim)) {
                f.body = true;
                f.key.body = id;
                f.key.ptr = uint32_t(b.cc);
                f.native_loco = k2_locomotion(anim) || b.native_clip;
            }
        }
        const Out o = step(t, f, cfg);
        if (o.disarmed) log_disarm(s, o.prev_key, o.prev, o.armed_now ? "body" : why_name(o.why));
        if (o.armed_now) {
            ss = SlotState{};
            ss.cc = b.cc;
            ss.episode = ++episodes;
            describe(b.cc, ss.info);
            if (log)
                log("FOOTSTEP01 arm slot=%d id=%08x episode=%u row=%d footsteptype=%d rolling=%s count=%u generation=%u epoch=%u",
                    s, s ? t.key.object_id : t.key.body, ss.episode, ss.info.row, ss.info.footsteptype,
                    ss.info.rolling[0] ? ss.info.rolling : "-", unsigned(t.last), t.key.generation, t.key.epoch);
        }
        if (o.play <= 0) continue;
        bool fault = false;
        const uint32_t late = late_gates(b, fault);
        if (fault) {
            latch_fault("k2_state", s);
            return;
        }
        if (late) {
            gated_late(t, late, o.play);
            continue;
        }
        for (int k = 0; k < o.play; ++k) {
            const bool land = k < o.lands;
            if (!play_native(b.cc)) {
                played(t, land, true);
                latch_fault("PlayFootstep", s);
                return;
            }
            played(t, land, false);
        }
        if (!ss.first_logged && log) {
            ss.first_logged = true;
            log("FOOTSTEP01 first step slot=%d id=%08x kind=%s speed=%.2f airborne=%d played=%d", s,
                s ? t.key.object_id : t.key.body, kja_footstep::kind_name(t.last_kind), double(f.speed_mps),
                int(f.airborne), o.play);
        }
    }
}

inline void status() {
    if (!log) return;
    log("FOOTSTEP01 status enabled=%d npc=%d native_skip=%d max_burst=%d min_mps=%.2f faulted=%d view=%d opens=%u frames=%u episodes=%u faults=%u",
        int(cfg.enabled), int(cfg.npc), int(cfg.native_skip), cfg.max_burst, double(cfg.min_mps), int(faulted),
        int(view_ptr != nullptr || test_view != nullptr), view_opens, frames, episodes, faults);
    for (int s = 0; s < Slots; ++s) {
        const Track& t = track[s];
        if (!t.armed) continue;
        const Counters& c = t.c;
        char gates[160]{};
        size_t n = 0;
        for (int g = 0; g < int(G_COUNT); ++g)
            if (c.gate_bits[g] && n + 24 < sizeof(gates))
                n += size_t(
                    snprintf(gates + n, sizeof(gates) - n, "%s%s=%u", n ? "," : "", gate_name(g), c.gate_bits[g]));
        log("FOOTSTEP01 slot=%d id=%08x row=%d footsteptype=%d events=%u played=%u lands=%u skipped_native=%u gated=%u[%s] still=%u air=%u burst=%u resync=%u",
            s, s ? t.key.object_id : t.key.body, slot_state[s].info.row, slot_state[s].info.footsteptype, c.events,
            c.played, c.lands, c.skipped_native, c.gated, gates[0] ? gates : "-", c.still, c.air, c.burst, c.resync);
    }
}
// Kill switch reload / tests: forget every body, keep the fault latch.
inline void reset() {
    for (auto& t : track) t = Track{};
    for (auto& s : slot_state) s = SlotState{};
}
} // namespace kja_footstep_native

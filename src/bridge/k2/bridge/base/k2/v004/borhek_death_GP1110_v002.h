#pragma once
// New file beside borhek_death_GP1110_v001.h (kept). Cause (BORHEK NOTES_v001 a + BORHEK_verify C1-C3): a normal combat
// death lets K2 delete the SERVER creature at DestroyObjectDelay (~3.0 s; 13l: DISM04 rebind phase=client_corpse +2.989
// s after `BORHEK_GP1110 death`) and keep only the CLIENT corpse. The owned cdie run then ended and the model fell back
// to its idle.
//  * follows the CLIENT corpse exactly like DISM04b phase 1: the identity captured at death (client object, client area
//    cc+0x20, Gob nat::gob_of(cc) = the Gob the owned run was started on, its model +0x84 and root +0x98) must stay
//    equal; the server object may vanish (switch once, logged `follow`), but a server object that comes back for this
//    id is a reused id.
//  * drives the hold from the owned run's own cursor (run+0x10), never from a CREATURE02 clock: pause, bridge console,
//    focus loss and owner switch cannot let the fall finish unseen; a run that leaves early is resumed from its last
//    cursor.
//  * looks up `cdead` on the corpse Gob with the exact-name lookup (no DEFAULT substitution).
//  * logs every outcome: `BORHEK_GP1110 corpse... State=cdead`, `follow`, `resumed`, `rehold`, `dropped reason=...`.
// Presentation only: K2 keeps HP, death, loot and the corpse lifetime; nothing here touches the server object. Part 1
// (kja_bh02) is pure and offline-tested with a mock world (tests_CREATURE13M_v001.cpp). Part 2 binds it inside
// kja_cr02_bridge (only when KJA_BH02_BRIDGE is defined by creature_bridge_CREATURE02_v002.inl).
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
namespace kja_bh02 {
struct View { // one observation, compare-only values (no pointer is dereferenced by the core)
    bool server = false;
    int hp = 0;
    uint32_t server_area = 0;
    bool client = false;
    uintptr_t client_obj = 0, client_area = 0, gob = 0, model = 0, root = 0;
};
enum Cur { CUR_FAULT = -1, CUR_NONE = 0, CUR_PLAYING = 1 };
struct Ops {
    void* ctx = nullptr;
    bool (*observe)(void*, uint32_t id, View&) = nullptr;
    bool (*reused)(void*, uint32_t id,
                   uint32_t generation) = nullptr; // a live CREATURE02 slot holds this id under another generation
    bool (*play)(void*, int rec, uintptr_t gob, const char* clip,
                 uint32_t ms) = nullptr;                              // record-owned 0x4B run (0 = native length)
    int (*cursor)(void*, int rec, uintptr_t gob, float* t) = nullptr; // that run's own time (run+0x10)
    bool (*seek)(void*, int rec, uintptr_t gob, float t) = nullptr;
    void (*stop)(void*, int rec, uintptr_t gob) = nullptr;             // removes only the record's own run
    float (*length)(void*, uintptr_t gob, const char* clip) = nullptr; // exact clip on this Gob, 0 = absent
    double (*now_ms)(void*) = nullptr;                                 // retry spacing only, never the hold point
    void (*log)(void*, const char*) = nullptr;
};
struct Corpse {
    uint32_t id = 0, generation = 0, owner_epoch = 0, area = 0;
    View at_death;
    float length = 0, last = 0;
    uint8_t phase = 0;
    bool held = false, native_dead = false;
    uint16_t resumes = 0, rehold_fail = 0;
    double retry_at = 0;
};
constexpr int CAP = 32;
constexpr float HOLD_EARLY_S = .06f, RESUME_GAP_S = .25f;
struct Hold {
    Ops ops;
    Corpse c[CAP];
    uint32_t starts = 0, follows = 0, holds = 0, drops = 0, resumes = 0, reholds = 0;
    void log(const char* fmt, ...) {
        if (!ops.log) return;
        char b[320];
        va_list a;
        va_start(a, fmt);
        vsnprintf(b, sizeof b, fmt, a);
        va_end(a);
        ops.log(ops.ctx, b);
    }
    int find(uint32_t id) const {
        for (int i = 0; i < CAP; ++i)
            if (c[i].id && c[i].id == id) return i;
        return -1;
    }
    void drop(int i, bool stop, const char* why) {
        Corpse& r = c[i];
        if (!r.id) return;
        if (stop && ops.stop && r.at_death.gob) ops.stop(ops.ctx, i, r.at_death.gob);
        log("BORHEK_GP1110 corpse dropped id=%08x reason=%s phase=%s held=%d cursor=%.3f", r.id, why,
            r.phase ? "client_corpse" : "server", int(r.held), double(r.last));
        r = Corpse{};
        ++drops;
    }
    // After K2's death: v = the observation taken while the server object still exists. Plays the record's own cdie
    // run.
    int begin(uint32_t id, uint32_t generation, uint32_t owner_epoch, uint32_t area, const View& v) {
        if (find(id) >= 0) return find(id); // one death per live object identity
        if (!v.server || v.hp > 0 || !v.client || !v.gob || !v.model || !v.root || v.server_area != area) return -1;
        int i = -1;
        for (int k = 0; k < CAP; ++k)
            if (!c[k].id) {
                i = k;
                break;
            }
        if (i < 0) {
            log("BORHEK_GP1110 corpse refused id=%08x reason=capacity", id);
            return -1;
        }
        const float len = ops.length ? ops.length(ops.ctx, v.gob, "cdie") : 0.f;
        if (len <= 0 || !ops.play || !ops.play(ops.ctx, i, v.gob, "cdie", 0)) return -1;
        Corpse& r = c[i];
        r = Corpse{};
        r.id = id;
        r.generation = generation;
        r.owner_epoch = owner_epoch;
        r.area = area;
        r.at_death = v;
        r.length = len;
        ++starts;
        log("BORHEK_GP1110 death id=%08x generation=%u clip=cdie length_ms=%u hold=v002 follow=client_corpse clock=owned_run",
            id, generation, unsigned(len * 1000.f));
        return i;
    }
    bool engage(int i) {
        Corpse& r = c[i];
        const uintptr_t g = r.at_death.gob;
        r.native_dead = ops.length && ops.length(ops.ctx, g, "cdead") > 0;
        // A true cdead loop is replayed at native length. The ten-clip c_borhek has none: slow this record's own run to
        // a standstill and seek its settled last pose. Never slow the live model or replay the fall.
        return r.native_dead ? ops.play(ops.ctx, i, g, "cdead", 0)
                             : (ops.play(ops.ctx, i, g, "cdie", 3600000000u) && ops.seek &&
                                ops.seek(ops.ctx, i, g, std::max(0.f, r.length - .001f)));
    }
    // Every K2 frame on the game thread, paused or not (a paused game does not advance the run cursor, so nothing
    // moves). Reset: loading, Souls scope off, feature off: forget without touching (the objects may already be gone).
    void frame(bool reset, const char* reset_why, uint32_t area) {
        for (int i = 0; i < CAP; ++i) {
            Corpse& r = c[i];
            if (!r.id) continue;
            if (reset) {
                drop(i, false, reset_why ? reset_why : "reset");
                continue;
            }
            if (area != r.area) {
                drop(i, false, "area");
                continue;
            }
            View v{};
            if (!ops.observe || !ops.observe(ops.ctx, r.id, v)) {
                drop(i, false, "observe_fault");
                continue;
            }
            if (v.server) {
                if (r.phase) {
                    drop(i, false, "reused_server_object");
                    continue;
                } // the id came back after K2 deleted it
                if (v.server_area != r.area) {
                    drop(i, false, "area");
                    continue;
                }
                if (v.hp > 0) {
                    drop(i, true, "alive");
                    continue;
                }
            } else if (!r.phase) {
                r.phase = 1;
                ++follows;
                log("BORHEK_GP1110 corpse follow id=%08x phase=client_corpse cursor=%.3f held=%d (server object deleted by K2)",
                    r.id, double(r.last), int(r.held));
            }
            if (!v.client || v.client_obj != r.at_death.client_obj) {
                drop(i, false, "client_gone");
                continue;
            }
            if (v.client_area != r.at_death.client_area) {
                drop(i, false, "client_area");
                continue;
            }
            if (v.gob != r.at_death.gob || v.model != r.at_death.model || v.root != r.at_death.root) {
                drop(i, false, "identity");
                continue;
            }
            if (ops.reused && ops.reused(ops.ctx, r.id, r.generation)) {
                drop(i, false, "reused_id");
                continue;
            }
            const uintptr_t g = r.at_death.gob;
            if (!r.held) {
                float t = 0;
                const int cur = ops.cursor ? ops.cursor(ops.ctx, i, g, &t) : CUR_FAULT;
                if (cur == CUR_FAULT) {
                    drop(i, true, "cursor_fault");
                    continue;
                }
                if (cur == CUR_PLAYING) {
                    r.last = t;
                    if (t < r.length - HOLD_EARLY_S) continue;
                } else if (r.last <
                           r.length -
                               RESUME_GAP_S) { // the owned run left before the end (replaced at corpse conversion)
                    if (r.resumes >= 3) {
                        drop(i, false, "resume_limit");
                        continue;
                    }
                    ++r.resumes;
                    ++resumes;
                    const bool ok = ops.play(ops.ctx, i, g, "cdie", 0) && ops.seek && ops.seek(ops.ctx, i, g, r.last);
                    log("BORHEK_GP1110 corpse resumed id=%08x cursor=%.3f ok=%d", r.id, double(r.last), int(ok));
                    if (!ok) drop(i, true, "resume_failed");
                    continue;
                }
                if (!engage(i)) {
                    log("BORHEK_GP1110 corpse refused id=%08x reason=hold", r.id);
                    drop(i, true, "hold_failed");
                    continue;
                }
                r.held = true;
                ++holds;
                log("BORHEK_GP1110 corpse id=%08x state=cdead source=%s follow=%s cursor=%.3f resumes=%u", r.id,
                    r.native_dead ? "cdead" : "cdie_final_pose", r.phase ? "client_corpse" : "server", double(r.last),
                    unsigned(r.resumes));
                continue;
            }
            bool ok = false;
            if (r.native_dead) {
                float t = 0;
                ok =
                    (ops.cursor && ops.cursor(ops.ctx, i, g, &t) == CUR_PLAYING) || ops.play(ops.ctx, i, g, "cdead", 0);
            } else
                ok = ops.seek && ops.seek(ops.ctx, i, g, std::max(0.f, r.length - .001f));
            if (ok) {
                r.rehold_fail = 0;
                continue;
            }
            const double now = ops.now_ms ? ops.now_ms(ops.ctx) : 0.0;
            if (now < r.retry_at) continue;
            r.retry_at = now + 500.0;
            if (engage(i)) {
                ++reholds;
                log("BORHEK_GP1110 corpse rehold id=%08x source=%s", r.id, r.native_dead ? "cdead" : "cdie_final_pose");
                continue;
            }
            if (++r.rehold_fail >= 3) {
                log("BORHEK_GP1110 corpse lost id=%08x reason=owned_run", r.id);
                drop(i, false, "owned_run_lost");
            }
        }
    }
};
} // namespace kja_bh02

#if defined(KJA_BH02_BRIDGE)
// Part 2: bridge binding (inside kja_cr02_bridge, after op_facts / clip_length_raw / gob_for) ---------------------------
inline kja_bh02::Hold borhek_hold;
inline kja_droid_native::Clip borhek_clip[kja_bh02::CAP];
inline bool bh2_observe(void*, uint32_t id, kja_bh02::View& v) {
    v = kja_bh02::View{};
    __try {
        const uintptr_t c = nat::creature(id);
        if (c) {
            v.server = true;
            v.hp = kja_cb_native::hp(c);
            v.server_area = rd<uint32_t>(c, 0x90);
        }
        // DISM04b client_of: ServerToClientObjectId sets the high bit; the same resolver DISM04 follows the corpse
        // with.
        const uintptr_t cc = kja_vfx_native::resolve(kja_vfx_native::client(), id | 0x80000000u);
        if (cc) {
            v.client = true;
            v.client_obj = cc;
            v.client_area = rd<uintptr_t>(cc, 0x20);
            const uintptr_t g = nat::gob_of(cc);
            if (g) {
                v.gob = g;
                v.model = rd<uintptr_t>(g, 0x84);
                v.root = rd<uintptr_t>(g, 0x98);
            }
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++seh;
        v = kja_bh02::View{};
        return false;
    }
}
inline bool bh2_reused(void*, uint32_t id, uint32_t generation) {
    for (const auto& s : layer.s)
        if (s.st != N::St::Free && s.id == id && s.generation != generation) return true;
    return false;
}
inline bool bh2_play(void*, int rec, uintptr_t gob, const char* clip, uint32_t ms) {
    return rec >= 0 && rec < kja_bh02::CAP && kja_droid_native::play(gob, clip, ms, now_ms(), borhek_clip[rec]);
}
inline int bh2_cursor(void*, int rec, uintptr_t gob, float* t) {
    if (rec < 0 || rec >= kja_bh02::CAP) return kja_bh02::CUR_FAULT;
    __try {
        const uintptr_t run = kja_droid_native::owned_run(gob, borhek_clip[rec]);
        if (!run) return kja_bh02::CUR_NONE;
        const float x = rd<float>(run, 0x10);
        if (!std::isfinite(x) || x < 0.f || x > 120.f) return kja_bh02::CUR_FAULT;
        *t = x;
        return kja_bh02::CUR_PLAYING;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++seh;
        return kja_bh02::CUR_FAULT;
    }
}
inline bool bh2_seek(void*, int rec, uintptr_t gob, float t) {
    if (rec < 0 || rec >= kja_bh02::CAP) return false;
    __try {
        const uintptr_t run = kja_droid_native::owned_run(gob, borhek_clip[rec]);
        if (!run || !std::isfinite(t) || t < 0) return false;
        *reinterpret_cast<float*>(run + 0x10) = t;
        return true;
    } // the measured AnimRun cursor (cursor_raw); no pointer is kept
    __except (EXCEPTION_EXECUTE_HANDLER) {
        ++seh;
        return false;
    }
}
inline void bh2_stop(void*, int rec, uintptr_t gob) {
    if (rec >= 0 && rec < kja_bh02::CAP) kja_droid_native::stop(gob, borhek_clip[rec]);
}
inline float bh2_length(void*, uintptr_t gob, const char* clip) {
    return clip_length_raw(gob, clip);
}
inline double bh2_now(void*) {
    return double(now_ms());
}
inline void bh2_log(void*, const char* s) {
    if (logf) logf("%s", s);
}
inline void borhek_hold_bind() {
    auto& o = borhek_hold.ops;
    o.ctx = nullptr;
    o.observe = bh2_observe;
    o.reused = bh2_reused;
    o.play = bh2_play;
    o.cursor = bh2_cursor;
    o.seek = bh2_seek;
    o.stop = bh2_stop;
    o.length = bh2_length;
    o.now_ms = bh2_now;
    o.log = bh2_log;
}
// Ops::present_death (Layer::release on "death"/"enemy01"): K2 has just killed it; the server object still exists here.
inline bool borhek_death2(void*, uint32_t id, uint32_t generation, uint32_t owner_epoch) {
    if (!layer.borhek_gp1110 || !layer.souls_enabled) return false;
    kja_bh02::View v{};
    if (!bh2_observe(nullptr, id, v) || !v.server || v.hp > 0 || v.server_area != layer.area) return false;
    // The owned run is started on nat::gob_of(nat::client_creature(server)); the follow resolves the client by id. They
    // must be the same object, or the follow would watch a different body.
    const uintptr_t c = nat::creature(id), cc = c ? nat::client_creature(c) : 0;
    if (!cc || cc != v.client_obj || nat::gob_of(cc) != v.gob) {
        if (logf) logf("BORHEK_GP1110 corpse refused id=%08x reason=client_identity", id);
        return false;
    }
    char model[33]{};
    if (!model_name_raw(v.gob, model, sizeof model) || _stricmp(model, "c_borhek")) return false;
    return borhek_hold.begin(id, generation, owner_epoch, layer.area, v) >= 0;
}
inline void borhek_corpse_frame2(bool loading, bool scope_off, uint32_t area) {
    borhek_hold.frame(loading || scope_off || !layer.borhek_gp1110,
                      loading     ? "loading"
                      : scope_off ? "scope_off"
                                  : "feature_off",
                      area);
}
#endif

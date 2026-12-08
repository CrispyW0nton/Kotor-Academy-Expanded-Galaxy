#pragma once
#include "../../protocol/kja_brain_motion_win_BRAINMOTION01_v001.h"
#include "droid_native_DROID01_v001.h"
namespace kja_bmotion_k2 {
// Exact current owned AnimRun only. Read-only cursor uses the existing CREATURE02 native evidence.
inline bool clip_info(uintptr_t gob, const char* name, const kja_droid_native::Clip* lease, float& length,
                      float& cursor) {
    __try {
        using kja_droid_native::at;
        const uintptr_t model = gob ? at<uintptr_t>(gob, 0x84) : 0;
        if (!model) return false;
        const uintptr_t anim =
            reinterpret_cast<uintptr_t(__cdecl*)(uintptr_t, const char*)>(KJA_DROID01_ADDRESS(0x4dcf50))(model, name);
        if (!anim || _stricmp(reinterpret_cast<const char*>(anim + 8), name)) return false;
        length = at<float>(anim, 0x50);
        cursor = 0;
        if (!std::isfinite(length) || length <= .01f || length > 60.f) return false;
        if (lease) {
            const uintptr_t run = kja_droid_native::owned_run(gob, *lease);
            if (!run || at<uintptr_t>(run) != anim) return false;
            cursor = at<float>(run, 0x10);
            if (!std::isfinite(cursor) || cursor < 0.f || cursor > length + .1f) return false;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct Owner {
    bool enabled = false, peer_current = false, paused = false, usable = false;
    kja_bmotion::Mapping mapping;
    kja_bmotion::Host host{};
    kja_bmotion::Peer peer{};
    kja_bmotion::Lease lease[kja_bmotion::Slots]{};
    kja_bmotion::Evidence evidence[kja_bmotion::Slots]{};
    kja_bmotion::CueLease cues[kja_bmotion::Slots]{};
    uint64_t now = 0, freq = 0;
    uint32_t peer_session = 0;
    void configure(bool on) {
        mapping.close();
        enabled = on;
        host = {};
        peer = {};
        peer_current = false;
        for (auto& l : lease) l.reset();
        for (auto& e : evidence) e.clear();
        for (auto& c : cues) c.reset();
    }
    void begin(uint32_t epoch, uint32_t session, uint32_t frame, uint64_t qpc, uint64_t frequency, bool pause,
               bool live) {
        now = qpc;
        freq = frequency;
        paused = pause;
        usable = live;
        peer_current = false;
        if (host.host_epoch != epoch || peer_session != session) {
            host = {};
            peer = {};
            for (auto& l : lease) l.reset();
            for (auto& e : evidence) e.clear();
            for (auto& c : cues) c.reset();
        }
        peer_session = session;
        host.host_epoch = epoch;
        host.session = session;
        host.frame = frame;
        host.qpc = qpc;
        if (!enabled || !mapping.open()) {
            for (auto& e : evidence) e.clear();
            for (auto& c : cues) c.cancel();
            return;
        }
        kja_bmotion::Peer p{};
        if (kja_bmotion::read(mapping.data->peer, p) && p.host_epoch == epoch && p.session == session && session &&
            kja_bmotion::fresh(p.qpc, qpc, frequency)) {
            peer = p;
            peer_current = true;
        }
        // A suspension cancels unpublished contacts, not merely admission this frame. Resume requires a newly observed
        // native window; pre-yield event timestamps cannot use that later witness (observation_current rejects future
        // samples).
        if (paused || !usable || !peer_current) {
            for (auto& e : evidence) e.clear();
            for (auto& c : cues) c.cancel();
        }
    }
    bool cue(int i, uintptr_t gob, const kja_npc_status& st, const char* name, uint64_t ms,
             kja_droid_native::Clip& native, uint32_t& plays, bool (*sound)(const char*, kja_vec3)) {
        using namespace kja_bmotion;
        using namespace kja_eai05;
        if (!enabled || i < 0 || i >= int(kja_bmotion::Slots)) return false;
        const auto w = decode(st.saber_move);
        const auto& ph = peer.slot[i];
        const Key key{st.object_id, st.generation, st.owner_epoch, 0, 0};
        if (!w.ok || !w.cue || (w.atk != A_READY && w.atk != A_COOLDOWN)) return false;
        if (paused || !usable || !peer_current) {
            cues[i].cancel();
            return true;
        }
        if (!actor(ph.key, key) || !ph.cue_serial || (ph.key.sequence & 0xffffu) != w.seq || ph.atk != uint32_t(w.atk))
            return true;
        host.slot[i].key = ph.key;
        host.slot[i].flags = Required;
        auto& c = cues[i];
        if (!c.begin(key, ph.cue_serial)) return true;
        if (!c.clip_ready) {
            const bool ok = name && kja_droid_native::play(gob, name, 0, ms, native);
            c.clip_result(ok);
            if (!ok) return true;
            ++plays;
        }
        bool accepted = false;
        __try {
            accepted = sound && std::isfinite(st.feet.x) && std::isfinite(st.feet.y) && std::isfinite(st.feet.z) &&
                       sound("c_cannok_bat", st.feet);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            accepted = false;
        }
        LARGE_INTEGER q{};
        QueryPerformanceCounter(&q);
        c.sound_result(accepted, uint64_t(q.QuadPart));
        return true;
    }
    bool clip(int i, uintptr_t gob, const kja_npc_status& st, const kja_dm01::Cap* cap, const char* name, uint64_t ms,
              kja_droid_native::Clip& native, uint32_t& plays) {
        using namespace kja_bmotion;
        using namespace kja_eai05;
        Native& n = host.slot[i];
        const auto w = decode(st.saber_move);
        const Key actorKey{st.object_id, st.generation, st.owner_epoch, 0, 0};
        if (!actor(n.key, actorKey)) {
            n = {};
            n.key = actorKey;
            lease[i].reset();
            evidence[i].clear();
        }
        n.flags = Required;
        LARGE_INTEGER observed{};
        QueryPerformanceCounter(&observed);
        n.observed_qpc = uint64_t(observed.QuadPart);
        if (paused || !usable) {
            evidence[i].clear();
            n.flags |= Paused;
            return true;
        }
        const Phase& ph = peer.slot[i];
        if (!peer_current) {
            evidence[i].clear();
            if (lease[i].started) n.flags |= Fault;
            return true;
        }
        // Independent seqlocks may be observed across a publication boundary. Wait, never infer a phase.
        if (!actor(ph.key, actorKey) || !w.ok || (ph.key.sequence & 0xffffu) != w.seq || ph.atk != uint32_t(w.atk) ||
            ph.kind != uint32_t(w.kind))
            return true;
        if (w.atk != A_TELL && w.atk != A_LOCK && w.atk != A_ACTIVE && w.atk != A_RECOVER) {
            if (w.atk == A_STAGGER) {
                if (native.active) kja_droid_native::stop(gob, native);
                lease[i].reset();
                evidence[i].clear();
            }
            return false;
        }
        if (w.kind == K_HOWL || w.kind == K_FEINT || w.kind == K_AIM) return false;
        n.key = ph.key;
        float hit = -1, length = 0, cursor = 0;
        if (cap && name)
            for (int k = 0; k < cap->nstrike; ++k)
                if (!_stricmp(cap->strike[k], name)) {
                    hit = cap->hit_s[k];
                    break;
                }
        if (!name || !clip_info(gob, name, nullptr, length, cursor)) {
            n.flags |= Fault;
            return true;
        }
        const Timing tm = timing(length, hit, ph.tell_ms, ph.active_ms);
        if (!tm.ok) {
            n.flags |= Fault;
            return true;
        }
        n.hit_ms = tm.hit_ms;
        n.end_ms = tm.end_ms;
        n.length_ms = tm.length_ms;
        n.rate_milli = uint32_t(double(length) * 1000000. / tm.duration_ms + .5);
        auto& l = lease[i];
        if (!attack(l.key, ph.key)) {
            if (native.active) kja_droid_native::stop(gob, native);
            l.reset();
            l.key = ph.key;
            evidence[i].clear();
        }
        if (!l.started) {
            if (w.atk != A_TELL && w.atk != A_LOCK) {
                n.flags |= Fault;
                return true;
            }
            if (!l.begin(ph.key)) {
                n.flags |= Fault;
                return true;
            }
            const bool ok = kja_droid_native::play(gob, name, tm.duration_ms, ms, native);
            l.result(ok);
            if (!ok) {
                if (l.attempts >= 3) n.flags |= Fault;
                return true;
            }
            ++plays;
        }
        if (!clip_info(gob, name, &native, length, cursor)) {
            n.flags |= Fault;
            return true;
        }
        n.cursor_ms = uint32_t(cursor * 1000.f + .5f);
        n.flags |= Playing;
        evidence[i].remember(n);
        return true;
    }
    void suspend(int i) {
        if (i >= 0 && i < int(kja_bmotion::Slots)) {
            host.slot[i].flags = kja_bmotion::Required | kja_bmotion::Fault;
            evidence[i].clear();
            cues[i].cancel();
        }
    }
    bool permits(int i, const kja_npc_grant& g, uint32_t sequence, uint64_t event_qpc) const {
        if (!enabled || !peer_current || paused || !usable || i < 0 || i >= int(kja_bmotion::Slots)) return false;
        const kja_bmotion::Key key{g.object_id, g.generation, g.owner_epoch, sequence, lease[i].key.restart};
        return kja_bmotion::attack(key, lease[i].key) && evidence[i].permits(key, event_qpc, freq);
    }
    void publish(const kja_npc_grant* grants, const bool* selected) {
        using namespace kja_bmotion;
        if (!enabled || !mapping.data) return;
        for (unsigned i = 0; i < Slots; ++i) {
            auto& n = host.slot[i];
            const auto& g = grants[i];
            const Key key{g.object_id, g.generation, g.owner_epoch, 0, 0};
            if (!selected[i] || g.state != KJA_NPC_OWNED || g.hp <= 0) {
                n = {};
                lease[i].reset();
                evidence[i].clear();
                cues[i].reset();
                continue;
            }
            if (!actor(n.key, key)) {
                n = {};
                n.key = key;
                n.flags = Required;
                lease[i].reset();
                evidence[i].clear();
            }
            auto& c = cues[i];
            if (c.serial && !actor(c.key, key)) c.reset();
            n.cue_serial = c.serial;
            n.cue_result = c.result;
            n.cue_qpc = c.qpc;
            if (paused) n.flags |= Paused; // cleared only by a fresh native read after resume
            if (!usable && !paused) n.flags |= Fault;
        }
        write(mapping.data->host, host);
    }
};
}

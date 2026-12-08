#pragma once
#include "interact_trace_INTFIX02_v001.h"

namespace kja_intfix02 {
// Read-only observers of the exact Steam K2 build. KjaFrame samples the full window. The existing CM01 dispatcher
// brackets native RunActions so an AI event queued and consumed between frame boundaries can still be seen.
inline DWORD thread = 0;
inline bool enabled = false, run_observer = false;
inline void (*report)(const char*, ...) = nullptr;
inline Window window;
inline uint32_t serial = 0, player_id = no_object, target_id = no_object, area_id = no_object;
inline unsigned runs_target = 0, runs_player = 0, attempt18 = 0;
inline uintptr_t boundary_area = 0; // identity token only, never dereferenced after arm

template <class T = uint32_t> T read(uintptr_t p, unsigned offset = 0) {
    return *reinterpret_cast<const T*>(p + offset);
}

using Cast = uintptr_t(__thiscall*)(uintptr_t);
using Map = uint32_t(__thiscall*)(uintptr_t, uint32_t);
constexpr uintptr_t map_id = 0x0073fec0;
constexpr uintptr_t get_area = 0x005453c0;

struct Apps {
    uintptr_t cl, ci, srv, si;
};
inline Apps apps() {
    const auto app = read<uintptr_t>(0xa1b4a4);
    const auto cl = app ? read<uintptr_t>(app, 4) : 0, srv = app ? read<uintptr_t>(app, 8) : 0;
    return {cl, cl ? read<uintptr_t>(cl, 4) : 0, srv, srv ? read<uintptr_t>(srv, 4) : 0};
}
inline uintptr_t as(uintptr_t raw, unsigned slot) {
    return raw ? read<Cast>(read<uintptr_t>(raw), slot)(raw) : 0;
}
inline uintptr_t object(uintptr_t server, uint32_t id) {
    return id == no_object ? 0 : as(kja_int03::api.server_object(server, id), 0x10);
}
inline uintptr_t area(uintptr_t obj) {
    return obj ? reinterpret_cast<Cast>(get_area)(obj) : 0;
}
inline uintptr_t first(uintptr_t list) {
    return list ? read<uintptr_t>(list) : 0;
}

struct Queue {
    uintptr_t head = 0;
    uint32_t op = unknown, length = unknown, has18 = unknown, group = unknown;
};
inline Queue queue(uintptr_t obj) {
    Queue q;
    if (!obj) return q;
    auto node = first(read<uintptr_t>(obj, 0x100));
    q.has18 = 0;
    q.length = 0;
    q.op = 0;
    for (; node && q.length < 64; node = read<uintptr_t>(node, 4), ++q.length) {
        const auto action = read<uintptr_t>(node, 8);
        if (!action) return {};
        const auto op = read(action);
        if (!q.length) {
            q.head = action;
            q.op = op;
            q.group = read<uint16_t>(action, 0x6c);
        }
        if (op == 0x18) q.has18 = 1;
    }
    if (node) {
        q.length = 65; // capped, at least 65 nodes
        if (!q.has18) q.has18 = unknown;
    }
    return q;
}

inline void take_events(const Apps& a, Snapshot& s) {
    if (!a.si) return;
    const auto aim = read<uintptr_t>(a.si, 0x10044);
    if (!aim) return;
    const auto node = first(read<uintptr_t>(aim, 0x54));
    s[event_complete] = contains_conversation_event(
        node, player_id, target_id, [](uintptr_t p) { return read<uintptr_t>(p); }, s[events]);
}
inline bool sample(Snapshot& s) {
    s.fill(unknown);
    __try {
        const auto a = apps();
        if (a.si) {
            s[server_pause] = read<uint8_t>(a.si, 0x10078);
            s[server_load] = read(a.si, 0x10080);
        }
        if (a.ci) {
            s[wrapper_load] = read(a.ci, 0x288);
            s[client_pause] = read<uint8_t>(a.ci, 0x1cc);
            s[client_flags] = read(a.ci, 0x384);
            s[mode] = read(a.ci, 0x9c);
            const auto gui = read<uintptr_t>(a.ci, 0x40);
            if (gui) {
                s[marker] = read(gui, 0xcc);
                s[client_dialogue] = read(gui, 0xc8);
            }
        }
        s[global_marker] = read(0xa309bc);
        if (!a.srv) return true;
        s[controlled] = kja_int03::api.player_id(a.srv);
        const auto pc = kja_int03::api.server_creature(a.srv, s[controlled]);
        s[server_pc] = pc != 0;
        if (pc && a.cl) {
            s[mapped] = reinterpret_cast<Map>(map_id)(a.cl, read(pc, 4));
            s[client_pc] = as(kja_int03::api.client_lookup(a.cl, s[mapped]), 0xc) != 0;
        }
        const auto player = object(a.srv, player_id);
        if (player && (read(player, 0x90) != area_id || area(player) != boundary_area)) return false;
        const auto target = object(a.srv, target_id);
        if (target && (read(target, 0x90) != area_id || area(target) != boundary_area)) return false;
        s[target_registered] = target ? read(target, 0xec) : unknown;
        const auto tq = queue(target), pq = queue(player);
        s[target_head] = tq.op;
        s[target_length] = tq.length;
        s[target_18] = tq.has18;
        s[player_head] = pq.op;
        s[player_length] = pq.length;
        s[player_18] = pq.has18;
        take_events(a, s);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        window.seen |= sample_fault;
        return true;
    }
}
inline bool set(uint32_t v, uint32_t bit) {
    return v != unknown && (v & bit) != 0;
}
inline void print_range(uint32_t first_frame, uint32_t last_frame, const Snapshot& s) {
    report("INTFIX02 frame use=%u frames=%u-%u target_q=%02x/%d/%d player_q=%02x/%d/%d "
           "server_pause=%02x server_load=%08x client_pause=%02x load288=%08x client384=%08x "
           "marker=%08x global_marker=%08x controlled=%08x mapped=%08x server_pc=%d client_pc=%d "
           "target_registered=%d mode=%d dialogue=%08x events=%x event_complete=%d",
           serial, first_frame, last_frame, s[target_head], int(s[target_length]), int(s[target_18]), s[player_head],
           int(s[player_length]), int(s[player_18]), s[server_pause], s[server_load], s[client_pause], s[wrapper_load],
           s[client_flags], s[marker], s[global_marker], s[controlled], s[mapped], int(s[server_pc]), int(s[client_pc]),
           int(s[target_registered]), int(s[mode]), s[client_dialogue], s[events], int(s[event_complete]));
}
inline void finish(const char* why) {
    window.flush(print_range);
    report("INTFIX02 end use=%u reason=%s frames=%u runs_target=%u runs_player=%u head18_calls=%u "
           "seen=0x%x suppressed=%u",
           serial, why, window.samples, runs_target, runs_player, attempt18, window.seen, window.suppressed);
    window.active = false;
}
inline void observe_events(const Snapshot& s, const char* phase) {
    if (s[events] == unknown) return;
    const uint32_t bits = ((s[events] & 1) ? uint32_t(event7) : 0u) | ((s[events] & 2) ? uint32_t(event_use) : 0u) |
                          ((s[events] & 4) ? uint32_t(event_dialogue) : 0u);
    if (bits && window.newly(bits) && window.detail())
        report("INTFIX02 event use=%u phase=%s type=10 subtype7=%d subtype25=%d subtype1=%d scan_complete=%d", serial,
               phase, int((s[events] & 1) != 0), int((s[events] & 2) != 0), int((s[events] & 4) != 0),
               int(s[event_complete]));
}
inline void tick(uint32_t frame) {
    if (!window.active || GetCurrentThreadId() != thread) return;
    if (window.expires(GetTickCount64())) {
        finish("deadline");
        return;
    }
    Snapshot s;
    if (!sample(s)) {
        finish("area_changed");
        return;
    }
    if (s[mode] == 3 || (s[client_dialogue] != unknown && s[client_dialogue] != 0)) window.seen |= open_dialogue;
    if (s[target_registered] == unknown) window.seen |= target_lost;
    observe_events(s, "frame");
    window.record(frame, s, print_range);
}

inline bool identify(const kja_int03::Native& n, uint32_t target, kja_int03::Kind kind, uintptr_t callback,
                     char (&script)[17], uintptr_t& area_ptr) {
    __try {
        const auto obj = object(n.srv, target);
        if (!obj || read(obj, 0x90) != n.area) return false;
        area_ptr = area(obj);
        if (!area_ptr) return false;
        if (kind == kja_int03::Kind::placeable && callback == 0x841ce0) {
            const auto raw = kja_int03::api.server_object(n.srv, target);
            const auto placeable = as(raw, 0x48);
            if (!placeable) return false;
            const auto name = read<uintptr_t>(placeable, 0x344);
            if (!name || !read<uint8_t>(name)) return false;
            for (unsigned i = 0; i < 16; ++i) {
                const auto c = read<uint8_t>(name, i);
                if (!c) break;
                script[i] = c >= 0x20 && c <= 0x7e ? char(c) : '?';
            }
            return true;
        }
        return (kind == kja_int03::Kind::creature && callback == 0x77cf70) ||
               (kind == kja_int03::Kind::door && callback == 0x87bb20);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline void arm(const kja_int03::Native& n, uint32_t target, kja_int03::Kind kind, uintptr_t callback, uint64_t now) {
    if (!enabled || GetCurrentThreadId() != thread) return;
    char script[17]{};
    uintptr_t area_ptr = 0;
    if (!identify(n, target, kind, callback, script, area_ptr)) return;
    if (window.active) finish("next_use");
    player_id = n.pid;
    target_id = target;
    area_id = n.area;
    boundary_area = area_ptr;
    runs_target = runs_player = attempt18 = 0;
    ++serial;
    window.start(now);
    report("INTFIX02 begin use=%u player=%08x target=%08x area=%08x kind=%u cb=%08x on_used=%s run_observer=%d", serial,
           player_id, target_id, area_id, unsigned(kind), unsigned(callback), script[0] ? script : "-",
           int(run_observer));
}

struct Run {
    Queue prior;
    Snapshot gate;
    uint32_t actor, use;
    bool valid;
};
inline Run before_run(uintptr_t actor) {
    Run r{};
    if (!window.active || GetCurrentThreadId() != thread || window.expires(GetTickCount64())) return r;
    __try {
        r.actor = read(actor, 4);
        if ((r.actor != target_id && r.actor != player_id) || read(actor, 0x90) != area_id ||
            area(actor) != boundary_area)
            return r;
        r.prior = queue(actor);
        r.use = serial;
        r.valid = true;
        if (r.prior.op == 0x18) {
            ++attempt18;
            if (!sample(r.gate)) r.valid = false;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        r.valid = false;
        window.seen |= sample_fault;
    }
    return r;
}
inline void after_run(const Run& r, bool held) {
    if (!r.valid || !window.active || r.use != serial || window.expires(GetTickCount64())) return;
    if (r.actor == target_id) ++runs_target;
    if (r.actor == player_id) ++runs_player;
    __try {
        Snapshot s;
        if (!sample(s)) return;
        observe_events(s, "run_after");
        uint32_t bits = held ? uint32_t(queue_held) : 0u;
        const auto head = r.actor == target_id ? s[target_head] : s[player_head];
        const char* hint = "unobserved";
        if (r.prior.op == 0x18) {
            bits |= head18;
            if (!held) {
                const auto a = apps();
                const auto q = a.srv ? queue(object(a.srv, r.actor)) : Queue{};
                if (q.op == 0x18 && q.head == r.prior.head) {
                    bits |= retained18;
                    hint = "same_head";
                    if (r.gate[server_pc] == 0) bits |= missing_server;
                    if (r.gate[client_pc] == 0) bits |= missing_client;
                } else if (q.op == 0x18 && q.group == r.prior.group) {
                    bits |= requeued18;
                    hint = "new_head_same_group";
                } else if (q.op != unknown) {
                    bits |= departed18;
                    hint = "head_departed";
                }
                if (set(r.gate[server_pause], 2) || set(r.gate[client_flags], 1) ||
                    (r.gate[wrapper_load] != unknown && r.gate[wrapper_load] != 0))
                    bits |= requeue_gate;
            }
        }
        if (bits && window.newly(bits) && window.detail())
            report("INTFIX02 run use=%u actor=%08x held=%d before=%02x/%d after=%02x hint=%s ret=unobserved "
                   "bits=%x pre_server_pc=%d pre_client_pc=%d pre_pause=%02x pre_client384=%08x pre_load288=%08x",
                   serial, r.actor, int(held), r.prior.op, int(r.prior.length), head, hint, bits,
                   r.prior.op == 0x18 ? int(r.gate[server_pc]) : -1, r.prior.op == 0x18 ? int(r.gate[client_pc]) : -1,
                   r.prior.op == 0x18 ? r.gate[server_pause] : unknown,
                   r.prior.op == 0x18 ? r.gate[client_flags] : unknown,
                   r.prior.op == 0x18 ? r.gate[wrapper_load] : unknown);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        window.seen |= sample_fault;
    }
}

inline bool pins() {
    __try {
        return memcmp(
                   reinterpret_cast<const void*>(map_id),
                   "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\x08\x50\x8b\x4d\xfc\x8b\x49\x04\xe8\x8a\x82\x05\x00\x8b\xe5\x5d\xc2\x04\x00",
                   28) == 0 &&
               memcmp(reinterpret_cast<const void*>(get_area), "\x55\x8b\xec\x83\xec\x10\x89\x4d\xf0", 9) == 0 &&
               memcmp(reinterpret_cast<const void*>(0x0051e220 + 0x79), "\x8b\x4d\xe4\x83\xc1\x54", 6) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline void configure(bool requested, DWORD game_thread, void (*log)(const char*, ...), bool run_available) {
    thread = game_thread;
    report = log;
    enabled = requested && pins();
    run_observer = enabled && run_available;
    report("INTFIX02 config enabled=%d requested=%d run_observer=%d limit_ms=5000 limit_lines=64 ret=unobserved",
           int(enabled), int(requested), int(run_observer));
}
} // namespace kja_intfix02

inline void intfix02_run_actions(kja_classic_native::gate::Tick original, bool held, uintptr_t actor, uint32_t a,
                                 uint32_t b, uint32_t d, uint32_t e) {
    const auto sample = kja_intfix02::before_run(actor);
    if (!held) original(actor, a, b, d, e);
    kja_intfix02::after_run(sample, held);
}

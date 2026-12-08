// Coordinates in Odyssey metres. Host owns combat; JA consumes presentation.
#pragma once
#include <windows.h>
#include <stdio.h>
#include <string.h>
namespace kjfd {
typedef unsigned long U;
enum { Slots = 7, Queue = 128, Magic = 0x3944464b };
enum Visual { Grasp = 1, Spirit, Sabers, Dread, Destruction, Orb, SpiritPose, SaberPose };
struct Event {
    U serial, stamp, world, area, caster, target, kind, fighting;
    float pos[3], face;
};
// One entry for every possible JA entity number. The seven ordinary GRIP slots can keep their owners. All operations
// use the existing mapping mutex; no process-local pointers enter shared memory.
enum BodyStatus { Empty, Carrying, Flying, Hit, Settled, Cancelled };
struct Body {
    U ticket, target, caster, world, area, started, last, phase, hard, ordinal, seq;
    float pos[3], vel[3];
};
enum { BodyCount = 1024 };

struct State {
    U magic, size, pid, stamp, world, area, player, held, ready, ids[Slots], tail;
    Event events[Queue];
    U used, serial, press;
    Body body[BodyCount];
};
struct Channel {
    HANDLE map, mutex;
    State* state;
    Channel() : map(0), mutex(0), state(0) {}
    ~Channel() {
        if (state) UnmapViewOfFile(state);
        if (map) CloseHandle(map);
        if (mutex) CloseHandle(mutex);
    }
    bool enter(bool host) {
        if (!state) {
            char suffix[48] = {0}, name[128] = {0}, key[145] = {0};
            DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
            if (n >= sizeof(suffix)) return false;
            for (DWORD i = 0; i < n; ++i) {
                char c = suffix[i];
                if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'))
                    return false;
            }
            _snprintf(name, sizeof(name) - 1, "Local\\KJA.FORCEPOW02.v39.%s", suffix);
            _snprintf(key, sizeof(key) - 1, "%s.lock", name);
            if (!mutex)
                mutex =
                    host ? CreateMutexA(NULL, FALSE, key) : OpenMutexA(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, key);
            if (!mutex) return false;
            if (!map)
                map = host ? CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(State), name)
                           : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
            if (!map) return false;
            state = (State*)MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(State));
            if (!state) return false;
        }
        DWORD result = WaitForSingleObject(mutex, 3);
        if (result != WAIT_OBJECT_0 && result != WAIT_ABANDONED) return false;
        if (result == WAIT_ABANDONED) memset(state, 0, sizeof(State));
        if (host && state->pid != GetCurrentProcessId()) {
            if (state->pid && GetTickCount() - state->stamp < 250) {
                leave();
                return false;
            }
            memset(state, 0, sizeof(State));
            state->pid = GetCurrentProcessId();
            state->size = sizeof(State);
            state->magic = Magic;
        }
        if (state->size != sizeof(State) || state->magic != Magic) {
            leave();
            return false;
        }
        return true;
    }
    void leave() { ReleaseMutex(mutex); }
};
inline Channel& channel() {
    static Channel c;
    return c;
}
inline bool fresh(const State& s) {
    return s.ready && GetTickCount() - s.stamp < 250;
}
inline void frame(U world, U area, U player, bool ready, bool held, const U* ids) {
    Channel& c = channel();
    if (!c.enter(true)) return;
    State& s = *c.state;
    if (s.world != world || s.area != area || s.player != player || !ready) {
        s.used = 0;
    }
    if (held && !s.held) ++s.press;
    s.world = world;
    s.area = area;
    s.player = player;
    s.ready = ready;
    s.held = held;
    s.stamp = GetTickCount();
    memcpy(s.ids, ids, sizeof(s.ids));
    c.leave();
}
inline bool owned(U caster, U target) {
    Channel& c = channel();
    if (!c.enter(false)) return false;
    const State& s = *c.state;
    bool ok = false;
    if (s.pid == GetCurrentProcessId() && fresh(s) && s.player == caster && target && target != 0x7f000000u)
        for (int i = 0; i < Slots; ++i)
            if (s.ids[i] == target) ok = true;
    c.leave();
    return ok;
}
inline void visual(U kind, U caster, U target, U area, float x, float y, float z, float face = 0.f, U fighting = 0) {
    Channel& c = channel();
    if (!c.enter(false)) return;
    State& s = *c.state;
    if (s.pid == GetCurrentProcessId() && fresh(s) && area == s.area) {
        Event& e = s.events[s.tail % Queue];
        e.serial = ++s.tail;
        e.stamp = GetTickCount();
        e.world = s.world;
        e.area = area;
        e.kind = kind;
        e.caster = caster;
        e.target = target;
        e.pos[0] = x;
        e.pos[1] = y;
        e.pos[2] = z;
        e.face = face;
        e.fighting = fighting;
    }
    c.leave();
}
inline bool snapshot(State& out) {
    Channel& c = channel();
    if (!c.enter(false)) return false;
    out = *c.state;
    c.leave();
    return fresh(out);
}
inline Body* lookup(State& s, U caster, U target) {
    for (U i = 0; i < s.used; ++i)
        if (s.body[i].ticket && s.body[i].world == s.world && s.body[i].area == s.area && s.body[i].caster == caster &&
            s.body[i].target == target)
            return &s.body[i];
    return NULL;
}
inline bool eligible(const State& s, U caster, U area) {
    return s.pid == GetCurrentProcessId() && s.player == caster && s.area == area && fresh(s);
}
inline U extra_start(U caster, U target, U area, float x, float y, float z) {
    Channel& c = channel();
    if (!c.enter(false)) return 0;
    State& s = *c.state;
    U answer = 0;
    if (eligible(s, caster, area) && s.held) {
        Body* b = lookup(s, caster, target);
        if (!b) {
            U slot = 0;
            while (slot < s.used && s.body[slot].ticket && GetTickCount() - s.body[slot].started < 10000) ++slot;
            if (slot < BodyCount) {
                if (slot == s.used) ++s.used;
                b = &s.body[slot];
                memset(b, 0, sizeof(*b));
                b->ticket = (++s.serial & 0x7fffffffu);
                if (!b->ticket) b->ticket = ++s.serial & 0x7fffffffu;
                b->world = s.world;
                b->area = area;
                b->target = target;
                b->caster = caster;
                b->ordinal = slot;
                b->started = b->last = GetTickCount();
                b->phase = Carrying;
                b->pos[0] = x;
                b->pos[1] = y;
                b->pos[2] = z;
            }
        }
        if (b) answer = b->ticket;
    }
    c.leave();
    return answer;
}
inline U extra_ticket(U caster, U target) {
    Channel& c = channel();
    if (!c.enter(false)) return 0;
    State& s = *c.state;
    Body* b = lookup(s, caster, target);
    U answer = b && fresh(s) ? b->ticket : 0;
    c.leave();
    return answer;
}
inline bool extra_query(U caster, U target, U area, Body& answer, bool consume) {
    Channel& c = channel();
    if (!c.enter(false)) return false;
    State& s = *c.state;
    Body* b = lookup(s, caster, target);
    bool ok = b && eligible(s, caster, area) && GetTickCount() - b->started < 9000;
    if (ok) {
        answer = *b;
        if (consume && b->phase >= Hit) {
            b->ticket = 0;
            while (s.used && !s.body[s.used - 1].ticket) --s.used;
        }
    }
    c.leave();
    return ok;
}
inline bool held_now(U caster) {
    Channel& c = channel();
    if (!c.enter(false)) return false;
    const State& s = *c.state;
    bool value = s.pid == GetCurrentProcessId() && fresh(s) && s.player == caster && s.held;
    c.leave();
    return value;
}
inline void reply(const Body* list, U used) {
    Channel& c = channel();
    if (!c.enter(false)) return;
    State& s = *c.state;
    if (fresh(s))
        for (U i = 0; i < used && i < s.used; ++i) {
            Body& dst = s.body[i];
            const Body& src = list[i];
            if (!src.ticket || dst.ticket != src.ticket || dst.world != s.world || dst.area != s.area ||
                dst.seq != src.seq)
                continue;
            dst.phase = src.phase;
            dst.hard = src.hard;
            dst.last = src.last;
            ++dst.seq;
            memcpy(dst.pos, src.pos, sizeof(dst.pos));
            memcpy(dst.vel, src.vel, sizeof(dst.vel));
        }
    c.leave();
}

}

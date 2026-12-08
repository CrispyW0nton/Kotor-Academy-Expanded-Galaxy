// Original FORCEPOW01 source. A short named mutex protects coherent control and visual records across both executables.
// A failed or contended read leaves gameplay with the native campaign owner.
#pragma once
#include <windows.h>

#include <stdio.h>
#include <string.h>
namespace kjfp {
typedef unsigned long uint32_t; /* Windows LLP64 and VC7 x86 */
enum Kind { none, pull, repulse, tuta, judge, slam, flame, hurl, shatter };
enum Phase { impact = 1, raiseCaster, raiseVictim, absorbHit, wardBegin };
struct Event {
    uint32_t serial, area, actor, target, kind, tier, phase, cast;
};
struct State {
    uint32_t magic, pid, stamp, area, player, mode, selection, held, cast, castrow;
    uint32_t armedCast, armedRow, armedActor, hits, tail, managedWard;
    Event events[64];
};
struct Channel {
    HANDLE memory, mutex;
    State* p;
    Channel() : memory(0), mutex(0), p(0) {}
    ~Channel() {
        if (p) UnmapViewOfFile(p);
        if (memory) CloseHandle(memory);
        if (mutex) CloseHandle(mutex);
    }
    bool lock(bool publish = false) {
        if (!p) {
            char suffix[48] = {}, name[155] = {}, guard[160] = {};
            DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix);
            if (n >= sizeof suffix) return false;
            _snprintf(name, sizeof(name) - 1, "Local\\KJA.ForcePowers01.v1.%s", suffix);
            _snprintf(guard, sizeof(guard) - 1, "%s.guard", name);
            if (!mutex)
                mutex = publish ? CreateMutexA(0, FALSE, guard)
                                : OpenMutexA(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, guard);
            if (!mutex) return false;
            if (!memory)
                memory = publish ? CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, sizeof(State), name)
                                 : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
            if (!memory) return false;
            p = (State*)MapViewOfFile(memory, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(State));
            if (!p) return false;
        }
        DWORD r = WaitForSingleObject(mutex, 0);
        if (r != WAIT_OBJECT_0 && r != WAIT_ABANDONED) return false;
        if (r == WAIT_ABANDONED) memset(p, 0, sizeof *p);
        if (publish && p->pid != GetCurrentProcessId()) {
            if (p->pid && GetTickCount() - p->stamp < 250) {
                unlock();
                return false;
            }
            memset(p, 0, sizeof *p);
            p->pid = GetCurrentProcessId();
            p->magic = 0x3146504b;
        }
        if (p->magic != 0x3146504b) {
            unlock();
            return false;
        }
        return true;
    }
    void unlock() { ReleaseMutex(mutex); }
};
inline Channel& channel() {
    static Channel c;
    return c;
}
inline bool fresh(const State& s) {
    return s.mode && GetTickCount() - s.stamp < 250;
}
inline uint32_t publish(bool mode, uint32_t area, uint32_t actor, uint32_t selection, bool held, bool accepted,
                        uint32_t row) {
    // The host is the sole cast writer. Keep an accepted edge across a busy channel frame.
    static uint32_t serial = 0, pending = 0, pendingArea = 0, pendingActor = 0, pendingRow = 0;
    static bool boundary = false;
    if (!mode) {
        pending = 0;
        boundary = true;
    }
    if (pending && (pendingArea != area || pendingActor != actor)) pending = 0;
    uint32_t acceptedCast = 0;
    if (mode && accepted) {
        if (++serial == 0) ++serial;
        acceptedCast = pending = serial;
        pendingArea = area;
        pendingActor = actor;
        pendingRow = row;
    }
    Channel& c = channel();
    if (!c.lock(true)) return acceptedCast;
    State& s = *c.p;
    if (boundary || s.player != actor || s.area != area) {
        s.cast = 0;
        s.castrow = 0;
        boundary = false;
    }
    if (!mode || s.player != actor || s.area != area || s.selection != selection || !held || !fresh(s)) {
        s.armedCast = 0;
        s.hits = 0;
    }
    s.mode = mode;
    s.area = area;
    s.player = actor;
    s.selection = selection;
    s.held = held;
    s.stamp = GetTickCount();
    if (pending) {
        s.cast = pending;
        s.castrow = pendingRow;
        pending = 0;
    }
    c.unlock();
    return acceptedCast;
}
inline void post(State& s, uint32_t src, uint32_t dst, uint32_t kind, uint32_t tier, uint32_t phase) {
    Event& e = s.events[s.tail % 64];
    e.serial = ++s.tail;
    e.area = s.area;
    e.actor = src;
    e.target = dst;
    e.kind = kind;
    e.tier = tier;
    e.phase = phase;
    e.cast = s.cast;
}
inline void effect(uint32_t src, uint32_t dst, uint32_t row, uint32_t kind, uint32_t tier, uint32_t phase) {
    Channel& c = channel();
    if (!c.lock()) return;
    State& s = *c.p;
    if (s.pid == GetCurrentProcessId() && phase == wardBegin && src == dst && src == s.player) {
        s.managedWard = s.mode ? src : 0;
    }
    if (s.pid == GetCurrentProcessId() && fresh(s)) {
        if (phase == wardBegin && src == s.player && dst == src && s.selection == row && s.castrow == row && s.cast &&
            s.held) {
            s.armedCast = s.cast;
            s.armedRow = row;
            s.armedActor = src;
            s.hits = 0;
        }
        post(s, src, dst, kind, tier, phase);
    }
    c.unlock();
}
// 1 selects classic timed effect inspection, 0 means the JA player's hand is closed.
inline int heldWard(uint32_t actor, uint32_t rank1, uint32_t rank2) {
    Channel& c = channel();
    if (!c.lock()) return c.p ? 0 : -1;
    State& s = *c.p;
    int rank = -1;
    if (s.pid == GetCurrentProcessId() && (s.player == actor && s.mode || s.managedWard == actor)) {
        rank = 0;
        if (fresh(s) && s.held && s.armedCast && s.armedCast == s.cast && s.armedActor == actor &&
            s.armedRow == s.selection)
            rank = (s.armedRow == rank1) ? 1 : (s.armedRow == rank2) ? 2 : 0;
    }
    c.unlock();
    return rank;
}
inline bool snapshot(State& out) {
    Channel& c = channel();
    if (!c.lock()) return false;
    out = *c.p;
    c.unlock();
    return fresh(out);
}
}

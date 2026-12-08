#pragma once
// Visual socket correction in Cache::apply's existing transaction. K2 BODY_NODE_HAND = handconjure; explicit left/right
// = lhand/rhand. The hook indices come from the weapon binder, never a second skeleton lookup.
#include "pose_core_v004.h"
namespace kja_forcefx {
using namespace kja_pose;
inline bool enabled = true;
inline void (*logger)(const char*, ...) = nullptr;
struct Correction {
    bool valid = false, native_layer = false;
    int side = -1;
    double cm = 0;
};
inline bool local_valid(const PartTRS& t) {
    double n = 0;
    for (float q : t.q) {
        if (!std::isfinite(q)) return false;
        n += double(q) * q;
    }
    return n > .9 && n < 1.1 && std::isfinite(t.p[0]) && std::isfinite(t.p[1]) && std::isfinite(t.p[2]) &&
           std::isfinite(t.scale) && std::abs(t.scale - 1.f) < .001f;
}
inline bool model(const Map& m, const PartTRS* locals, int node, T& out) {
    if (!locals || !m.entries || m.count < 1 || m.count > max_nodes || node < 0 || node >= m.count) return false;
    T t{};
    int steps = 0;
    for (int i = node; i >= 0;) {
        if (i >= m.count || ++steps > m.count || !local_valid(locals[i])) return false;
        t = mul(from_native(locals[i]), t);
        const int p = m.entries[i].parent;
        if (p >= i || p < -1) return false;
        i = p;
    }
    if (!finite(t.p)) return false;
    out = t;
    return true;
}
inline bool same(const char* a, const char* b) {
    if (!a || !b) return false;
    for (; *a && *b; ++a, ++b) {
        const char x = *a >= 'A' && *a <= 'Z' ? char(*a + 32) : *a, y = *b >= 'A' && *b <= 'Z' ? char(*b + 32) : *b;
        if (x != y) return false;
    }
    return !*a && !*b;
}
// JA uses the left hand for its Force gestures. When FCAST02 actually composes a native cast layer, choose the native
// cast's hand by its animated socket, then use THAT hand's final blended/IK position. Keep native effect orientation:
// beams still aim at K2's target; head/Impact/root/ground locals are never written.
inline Correction pin(const Map& m, PartTRS* next, const PartTRS* native_locals, const int hooks[2],
                      bool native_layer) {
    Correction out{};
    out.native_layer = native_layer;
    if (!enabled || !m.entries || m.count < 1 || m.count > max_nodes) return out;
    int socket = -1;
    for (int i = 0; i < m.count; ++i)
        if (same(m.entries[i].name, "handconjure")) {
            if (socket >= 0) return out;
            socket = i;
        }
    T old{}, hands[2]{};
    if (!model(m, next, socket, old)) return out;
    bool usable[2] = {model(m, next, hooks[0], hands[0]), model(m, next, hooks[1], hands[1])};
    int side = usable[1] ? 1 : usable[0] ? 0 : -1;
    if (side < 0) return out;
    if (native_layer && usable[0] && usable[1]) {
        T source{}, native_hand[2]{};
        if (model(m, native_locals, socket, source) && model(m, native_locals, hooks[0], native_hand[0]) &&
            model(m, native_locals, hooks[1], native_hand[1]))
            side = length(source.p - native_hand[0].p) < length(source.p - native_hand[1].p) ? 0 : 1;
    }
    T target = old;
    target.p = hands[side].p;
    T parent{};
    const int p = m.entries[socket].parent;
    if (p >= 0 && !model(m, next, p, parent)) return out;
    const PartTRS corrected = native(p < 0 ? target : mul(inverse(parent), target), &next[socket]);
    if (!local_valid(corrected)) return out;
    out.cm = length(target.p - old.p) * 100.;
    if (!std::isfinite(out.cm)) return out;
    next[socket] = corrected;
    out.valid = true;
    out.side = side;
    return out;
}
struct Cast {
    uintptr_t gob = 0;
    uint32_t generation = 0, actor = 0, spell = 0, sequence = 0;
    uint64_t deadline = 0;
    bool pending = false;
};
inline Cast casts[64]{};
inline void emit(Cast& c, const Correction& d, const char* state) {
    if (!c.pending) return;
    c.pending = false;
    if (logger)
        logger(
            "FORCEFX01 cast actor=%08x seq=%u spell=%u hand=%s correction_cm=%.3f socket=handconjure native_layer=%d state=%s",
            c.actor, c.sequence, c.spell, d.valid ? (d.side ? "left" : "right") : "unavailable", d.valid ? d.cm : -1.,
            int(d.native_layer), state);
}
inline void tick(uint64_t now) {
    for (auto& c : casts)
        if (c.pending && now >= c.deadline) emit(c, {}, "no_drawn_sample");
}
inline void begin(uintptr_t gob, uint32_t generation, uint32_t actor, uint32_t spell, uint32_t sequence, uint64_t now,
                  uint32_t window_ms) {
    tick(now);
    Cast* slot = nullptr;
    for (auto& c : casts) {
        if (c.pending && c.gob == gob && c.actor == actor) {
            emit(c, {}, "superseded_before_draw");
            slot = &c;
            break;
        }
        if (!c.pending && !slot) slot = &c;
    }
    if (!slot) {
        slot = &casts[0];
        for (auto& c : casts)
            if (c.deadline < slot->deadline) slot = &c;
        emit(*slot, {}, "ledger_full");
    }
    *slot = {gob, generation, actor, spell, sequence, now + std::min<uint32_t>(window_ms, 30000u) + 1000u, true};
    if (!enabled) emit(*slot, {}, "switch_off");
}
inline void committed(uintptr_t gob, uint32_t generation, const Correction& d) {
    for (auto& c : casts)
        if (c.pending && c.gob == gob && c.generation == generation)
            emit(c, d, d.valid ? "committed" : "socket_unavailable");
}
}

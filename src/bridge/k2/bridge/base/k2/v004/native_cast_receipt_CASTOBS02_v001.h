#pragma once
#include "native_cast_observer_CASTOBS01_v001.h"
#include "native_cast_source_CASTOBS02_v002.h"
namespace kja_cast_receipt {
using namespace kja_cast_observer;
// Numeric identity only: no retained native pointers are dereferenced later.
struct Ledger {
    kja_cast_source::Key source{};
    Context context{};
    uint64_t serial = 0;
    uint32_t frame = 0;
    unsigned count = 0;
    bool overflow = false;
    Run runs[MaxRuns]{};
    void clear() {
        serial = 0;
        count = 0;
        overflow = false;
    }
    void record(uint64_t s, const Context& c, uint32_t f, const kja_cast_source::Key& key, const Run& r) {
        if (!s || !c.valid() || !key.valid() || key.gob != c.gob || key.generation != c.generation || key.frame != f) {
            clear();
            return;
        }
        if (s != serial || !(c == context) || f != frame || !source.same(key)) {
            clear();
            serial = s;
            context = c;
            frame = f;
            source = key;
        }
        if (overflow) return;
        for (unsigned i = 0; i < count; ++i)
            if (runs[i].token == r.token) {
                runs[i] = r;
                return;
            }
        if (count == MaxRuns) {
            overflow = true;
            return;
        }
        runs[count++] = r;
    }
    bool matches(uint64_t s, const Context& c, uint32_t f, const kja_cast_source::Key& key, const Run& r) const {
        if (!s || s != serial || !(c == context) || f != frame || !source.same(key) || overflow || !usable(r))
            return false;
        for (unsigned i = 0; i < count; ++i) {
            const auto& a = runs[i];
            if (a.token == r.token && a.clip == r.clip && a.flags == r.flags && a.cursor == r.cursor &&
                a.weight == r.weight && a.speed == r.speed)
                return true;
        }
        return false;
    }
};
// Exact qualified 004E2FA2 seam, ordinary ApplyControllers returned and arguments popped. EBP locals: -210 Gob, -78
// current run. copy_read is SEH-contained in the adapter. Native run[0..5] comprises
// clip,speed,flags,old_cursor,cursor,weight.
template <class Read>
void capture(Ledger& out, const State& state, uint32_t frame, uint32_t bp, const kja_cast_source::Key& key, Read read) {
    if (state.phase == Phase::Idle || state.phase == Phase::Ended || !state.context.valid() || !state.serial) {
        out.clear();
        return;
    }
    uint32_t gob = 0, token = 0, words[6]{};
    if (bp < 0x210 || !read(bp - 0x210, &gob, 4)) {
        out.clear();
        return;
    }
    if (gob != state.context.gob) return;
    uint32_t model = 0, root = 0, owner = 0;
    if (uint64_t(gob) + 0x9cu > 0x100000000ull || !key.valid() || key.gob != gob ||
        key.generation != state.context.generation || key.frame != frame || !read(gob + 0x84, &model, 4) ||
        !read(gob + 0x98, &root, 4) || !root || uint64_t(root) + 0x44u > 0x100000000ull ||
        !read(root + 0x40, &owner, 4) || owner != gob || key.model != model || key.root != root) {
        out.clear();
        return;
    }
    if (!read(bp - 0x78, &token, 4) || !token || uint64_t(token) + sizeof(words) > 0x100000000ull ||
        !read(token, words, sizeof(words))) {
        out.clear();
        return;
    }
    Run r;
    r.token = token;
    r.clip = words[0];
    r.flags = words[2];
    std::memcpy(&r.speed, &words[1], 4);
    std::memcpy(&r.cursor, &words[4], 4);
    std::memcpy(&r.weight, &words[5], 4);
    if (!r.clip || !std::isfinite(r.speed) || !std::isfinite(r.cursor) || !std::isfinite(r.weight) || r.speed <= 0 ||
        r.speed > 4 || r.cursor < 0 || r.weight < 0 || r.weight > 1 || (r.flags & ~0x5fu)) {
        out.clear();
        return;
    }
    out.record(state.serial, state.context, frame, key, r);
}
} // namespace kja_cast_receipt

// IT01 additive header extension. No pointer/ABI changes. kja_shared.reserved0[0..4] K2 request; [5..9] JA response.
// Each has its OWN seqlock; neither movement block seqlock protects these header mailboxes. Stop-and-wait: one grenade
// in flight. Repeated snapshots never replay uses. Positions are K2 metres, including projectile origin (NOT player
// feet). EQUIP01 and DLG01/ST01 block tails untouched; CB01/VFX01 separate mappings.
#pragma once
#include "kja_equipment_v001.h"
#include <cmath>
#include <windows.h>
namespace kja_items {
constexpr uint32_t Tag = 0x31305449u; // IT01 capability, extension version 1
enum Kind : uint32_t { Self = 1, Grenade = 2 };
enum Phase : uint32_t { Idle = 0, Thrown = 1, Detonated = 2, Used = 3, Rejected = 4 };
struct Request {
    uint32_t tag, token, item, descriptor;
};
constexpr uint32_t TokenMask = 0x0fffffffu, ReplyTag = 0x80000000u;
struct Response {
    uint32_t status;
    kja_vec3 position;
};
inline uint32_t token(const Response& s) {
    return s.status & TokenMask;
}
inline uint32_t phase(const Response& s) {
    return (s.status >> 28) & 7u;
}
inline bool capable(const Response& s) {
    return (s.status & ReplyTag) != 0;
}
inline Response reply(uint32_t t, Phase p, kja_vec3 pos = {}) {
    return {ReplyTag | (uint32_t(p) << 28) | (t & TokenMask), pos};
}
inline uint32_t descriptor(uint32_t spell, Kind kind) {
    return spell | (uint32_t(kind) << 16);
}
inline uint32_t spell(const Request& r) {
    return r.descriptor & 0xffffu;
}
inline uint32_t kind(const Request& r) {
    return (r.descriptor >> 16) & 255u;
}
inline bool finite(kja_vec3 p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) && std::fabs(p.x) < 1000000 &&
           std::fabs(p.y) < 1000000 && std::fabs(p.z) < 1000000;
}
inline bool valid(const Request& r) {
    return r.tag == Tag && r.token && r.token <= TokenMask && r.item != KJA_ITEM_NONE &&
           !(r.descriptor & 0xff000000u) && (kind(r) == Self || kind(r) == Grenade);
}
inline bool matches(const Request& r, const Response& s) {
    return valid(r) && capable(s) && r.token == token(s) && phase(s) <= Rejected && finite(s.position);
}
template <class T> inline void write_words(uint32_t* words, const T& value) {
    static_assert(sizeof(T) == 16, "four-word message");
    auto seq = reinterpret_cast<volatile LONG*>(words);
    uint32_t n = *seq;
    if (n & 1) ++n;
    InterlockedExchange(seq, n + 1);
    memcpy(words + 1, &value, 16);
    InterlockedExchange(seq, n + 2);
}
template <class T> inline bool read_words(const uint32_t* words, T& value) {
    auto seq = reinterpret_cast<const volatile LONG*>(words);
    for (int i = 0; i < 8; ++i) {
        uint32_t n = *seq;
        MemoryBarrier();
        if (n & 1) continue;
        T copy{};
        memcpy(&copy, words + 1, 16);
        MemoryBarrier();
        if (n == uint32_t(*seq)) {
            value = copy;
            return true;
        }
    }
    return false;
}
inline void put(kja_shared& b, const Request& r) {
    write_words(b.reserved0, r);
}
inline bool get(const kja_shared& b, Request& r) {
    return read_words(b.reserved0, r);
}
inline void put(kja_shared& b, const Response& r) {
    write_words(b.reserved0 + 5, r);
}
inline bool get(const kja_shared& b, Response& r) {
    return read_words(b.reserved0 + 5, r);
}
inline uint32_t next(uint32_t x) {
    x = (x + 1) & TokenMask;
    return x ? x : 1;
}
// Holds IDs only. Native adapter independently re-resolves the context each call.
struct Pending {
    Request request{};
    uint32_t actor = 0, area = 0;
    bool waiting = false;
    void begin(uint32_t token, uint32_t item, uint32_t spell_id, Kind k, uint32_t a, uint32_t ar) {
        request = {Tag, token, item, descriptor(spell_id, k)};
        actor = a;
        area = ar;
        waiting = true;
    }
    bool take(const Response& s, uint32_t a, uint32_t ar, kja_vec3& location) {
        if (!waiting || a != actor || ar != area || !matches(request, s)) return false;
        if (phase(s) == Rejected || phase(s) == Used) {
            waiting = false;
            return false;
        }
        if (kind(request) != Grenade || phase(s) != Detonated) return false;
        // Disarm BEFORE script dispatch; nested callbacks cannot apply twice.
        waiting = false;
        location = s.position;
        return true;
    }
    void cancel() {
        waiting = false;
        request = {Tag, 0, 0, 0};
    }
};
static_assert(sizeof(Request) == 16 && sizeof(Response) == 16, "IT01 header budgets");
static_assert(sizeof(((kja_shared*)0)->reserved0) == 40 && offsetof(kja_shared, reserved0) == 24, "ten header words");
static_assert(sizeof(kja_shared) == 2832, "movement ABI unchanged");
}

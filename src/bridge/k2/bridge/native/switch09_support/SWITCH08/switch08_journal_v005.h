#pragma once
#include "switch08_wire_v006.h"
#include <windows.h>
namespace switch08::native {
inline std::int64_t read64(volatile std::int64_t& v) {
    return InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(&v), 0, 0);
}
inline std::int32_t read32(volatile std::int32_t& v) {
    return InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(&v), 0, 0);
}
inline void put64(volatile std::int64_t& v, std::int64_t x) {
    InterlockedExchange64(reinterpret_cast<volatile LONG64*>(&v), x);
}
inline void put32(volatile std::int32_t& v, std::int32_t x) {
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&v), x);
}
inline bool valid(Journal& j, std::uint64_t session, Identity self, Identity peer) {
    const auto a = switch06::identity(j.k1), b = switch06::identity(j.k2);
    return j.magic_value == magic && j.abi == version && j.bytes == sizeof(j) && j.reserved == 0 &&
           j.session == session && session && ((a == self && b == peer) || (b == self && a == peer)) && a.valid() &&
           b.valid() && !(a == b);
}
inline bool read_record(Journal& j, Record& r) {
    // The coordinator alone writes sequence/generation/commit. A commit is published last and read twice. Generation is
    // monotonic; no zero/default is accepted.
    for (unsigned retry = 0; retry < 8; ++retry) {
        const auto revision = read32(j.revision);
        if (revision & 1) continue;
        const auto before = read32(j.committed);
        const auto generation = read64(j.generation);
        MemoryBarrier();
        Record v;
        v.session = j.session;
        v.sequence = std::uint64_t(read64(j.sequence));
        v.generation = std::uint64_t(generation);
        v.consumed = std::uint64_t(read64(j.consumed));
        v.committed = Side(before);
        v.source = Side(read32(j.source));
        v.target = Side(read32(j.target));
        v.boundary = Boundary(read32(j.boundary));
        v.quit = read32(j.quit) != 0;
        MemoryBarrier();
        if (revision == read32(j.revision) && !(revision & 1) && before == read32(j.committed) &&
            generation == read64(j.generation) && generation > 0 && (before == 1 || before == 2)) {
            r = v;
            return true;
        }
    }
    return false;
}
inline bool write_record(Journal& j, const Record& r) {
    if (!r.session || j.session != r.session || !r.generation || r.generation > std::uint64_t(INT64_MAX) ||
        r.sequence > std::uint64_t(INT64_MAX) || r.consumed > std::uint64_t(INT64_MAX) ||
        r.generation < std::uint64_t(read64(j.generation)) || r.sequence < std::uint64_t(read64(j.sequence)) ||
        (r.committed != Side::k1 && r.committed != Side::k2))
        return false;
    const auto revision = read32(j.revision);
    if (revision & 1) return false;
    if (InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(&j.revision), revision + 1, revision) != revision)
        return false;
    if (read32(j.recovery_claim)) {
        put32(j.revision, revision + 2);
        return false;
    }
    put32(j.source, int(r.source));
    put32(j.target, int(r.target));
    put32(j.boundary, int(r.boundary));
    put64(j.sequence, std::int64_t(r.sequence));
    put64(j.generation, std::int64_t(r.generation));
    if (r.consumed > std::uint64_t(read64(j.consumed))) put64(j.consumed, std::int64_t(r.consumed));
    if (r.quit) put32(j.quit, 1);
    MemoryBarrier();
    put32(j.committed, int(r.committed));
    MemoryBarrier();
    put32(j.revision, revision + 2);
    return true;
}
}

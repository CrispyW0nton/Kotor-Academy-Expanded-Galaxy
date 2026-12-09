// The whipcord (left wrist, under the launcher). Shared by the host (.inl in bhgear02_host) and the JA peer. Included
// at global scope by the bridge unit, right after ordnance243_input_v001.h (apply_g2_v001.py).
// - quick_ordnance::whip57: the Alt+G wheel row (ids 0xfff9..0xfffe are taken).
// - Config / Cord: ini values and the cord's drawn timeline (out, taut, back).
// - WhipRecord / WhipChannel: host -> JA peer pull request, Local\KJA.BhWhip57.v1.<KJA_TEST_SHM_SUFFIX> (the
//   TRACKROCKET243 / BhMark57 seqlock pattern), one record = the latest bind.
#pragma once
#include <windows.h>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace quick_ordnance {
constexpr std::uint16_t whip57 = 0xfff8u;
}

namespace bhkit57_whip {
struct Config {
    bool enabled = true, clip = true, pull = true;
    float rangeM = 12.f;
    uint32_t cooldownMs = 8000;
};

struct V3 {
    float x = 0, y = 0, z = 0;
};

// Cord timeline in ms from the throw: out to the target, taut (longer while a JKA bind pulls), back to the wrist.
constexpr uint32_t outMs = 120, holdMs = 400, boundHoldMs = 700, backMs = 150, drawEveryMs = 40;
struct Cord {
    uint64_t start = 0, lastDraw = 0;
    uint32_t target = 0;
    bool bound = false;
    void cast(uint64_t now, uint32_t id, bool isBound) {
        start = now;
        lastDraw = 0;
        target = id;
        bound = isBound;
    }
    uint32_t span() const { return outMs + (bound ? boundHoldMs : holdMs) + backMs; }
    bool active(uint64_t now) const { return target && now >= start && now - start < span(); }
    // 0..1: how far the cord reaches from the wrist toward the target.
    float reach(uint64_t now) const {
        if (!active(now)) return 0.f;
        const uint64_t t = now - start, hold = bound ? boundHoldMs : holdMs;
        if (t < outMs) return float(t) / float(outMs);
        if (t < outMs + hold) return 1.f;
        return 1.f - float(t - outMs - hold) / float(backMs);
    }
    bool drawDue(uint64_t now) {
        if (!active(now) || (lastDraw && now - lastDraw < drawEveryMs)) return false;
        lastDraw = now;
        return true;
    }
    void clear() { *this = {}; }
};

// The cord leaves the RIGHT wrist: the user faces the target when firing, so "forward" is the planar direction to it.
// Fallback only: whip57Frame prefers the cuff exit. Until FPADS57 names a cord node under the launcher (kja_wl_cord),
// the wrist is this body-relative point.
inline V3 wristPoint(V3 user, V3 target) {
    float fx = target.x - user.x, fy = target.y - user.y;
    const float len = std::sqrt(fx * fx + fy * fy);
    if (!(len > 1e-3f)) {
        fx = 1.f;
        fy = 0.f;
    } else {
        fx /= len;
        fy /= len;
    }
    const float lx = fy, ly = -fx; // Right of forward, K2 is Z-up right-handed
    return {user.x + .30f * fx + .22f * lx, user.y + .30f * fy + .22f * ly, user.z + 1.15f};
}
inline V3 chestPoint(V3 target) {
    return {target.x, target.y, target.z + 1.10f};
}
inline V3 along(V3 a, V3 b, float t) {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

struct WhipRecord {
    uint32_t host = 0, area = 0, epoch = 0, serial = 0; // host = K2 process id, as trackrocket243::FireRequest
    uint32_t id = 0, generation = 0;                    // the bound creature (trackrocket243::Identity)
    uint64_t until = 0;                                 // GetTickCount64 ms; the peer ignores the record after this
};
static_assert(sizeof(WhipRecord) == 32, "WhipRecord layout is shared by host and peer");

struct WhipChannel {
    struct Box {
        volatile LONG seq;
        WhipRecord value;
    };
    HANDLE section = nullptr;
    Box* box = nullptr;
    WhipChannel() = default;
    WhipChannel(const WhipChannel&) = delete;
    WhipChannel& operator=(const WhipChannel&) = delete;
    ~WhipChannel() {
        if (box) UnmapViewOfFile(box);
        if (section) CloseHandle(section);
    }
    bool open(bool host) {
        if (box) return true;
        if (!section) {
            char suffix[48]{}, name[112]{};
            if (GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix) >= sizeof suffix) return false;
            std::snprintf(name, sizeof name, "Local\\KJA.BhWhip57.v1.%s", suffix);
            section = host ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Box), name)
                           : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        }
        if (section) box = static_cast<Box*>(MapViewOfFile(section, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Box)));
        return box != nullptr;
    }
    bool read(WhipRecord& out) const {
        if (!box) return false;
        const LONG before = InterlockedCompareExchange(&box->seq, 0, 0);
        if (!before || (before & 1)) return false;
        out = box->value;
        return before == InterlockedCompareExchange(&box->seq, 0, 0);
    }
    void post(const WhipRecord& value) {
        if (!box) return;
        const auto before = uint32_t(InterlockedCompareExchange(&box->seq, 0, 0));
        InterlockedExchange(&box->seq, LONG((before & ~1u) + 1u));
        box->value = value;
        InterlockedIncrement(&box->seq);
    }
};
inline WhipChannel& channel() {
    static WhipChannel bus;
    return bus;
}
} // namespace bhkit57_whip

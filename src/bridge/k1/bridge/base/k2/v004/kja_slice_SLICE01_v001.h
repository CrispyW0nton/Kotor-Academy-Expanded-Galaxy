#pragma once
//  GPL-2.0-only. SLICE01: value-only policy; identical in the bridge and JA.
//  CB02 verdict.reserved is zero in the baseline. SL/1 + variant is a cue receipt,
//  not damage authority. It adds no fields and changes no shared-memory offsets.
#include <cstdint>
namespace kja_slice {
constexpr uint32_t cue_tag = 0x534c0100u;
constexpr uint32_t native_contact_receipt = cue_tag | 4u;
constexpr bool native_contact(uint32_t receipt) {
    return receipt == native_contact_receipt;
}
constexpr uint32_t cue(uint32_t sequence) {
    return cue_tag | (1u + sequence % 3u);
}
constexpr unsigned sound(uint32_t receipt) {
    return (receipt & 0xffffff00u) == cue_tag && (receipt & 255u) >= 1u && (receipt & 255u) <= 3u ? receipt & 255u : 0u;
}
constexpr bool accepted(bool dispatch, bool fault, int native_result, bool rolled, int result, uint32_t kind) {
    return dispatch && !fault && native_result > 0 && rolled && result >= 1 && result <= 3 && kind == 1u;
}
constexpr bool finite(float x) {
    return x == x && x >= -3.402823466e38f && x <= 3.402823466e38f;
}
struct Trace {
    bool hit = false;
    float fraction = 0.f;
};
// Segment versus the existing BODY02 finite upright cylinder. Clip height first, find the XY minimum on that interval,
// then bisect the entry (no sample gaps). 24 bisections give sub-millimetre precision even at the existing 160-unit
// sweep limit.
constexpr Trace cylinder(const float* a, const float* b, const float* c, float r, float lo, float hi) {
    if (!finite(r) || !finite(lo) || !finite(hi) || r <= 0.f || lo > hi) return {};
    for (int j = 0; j < 3; ++j)
        if (!finite(a[j]) || !finite(b[j]) || !finite(c[j])) return {};
    float first = 0.f, last = 1.f;
    const float dz = b[2] - a[2];
    if (dz == 0.f) {
        if (a[2] < lo || a[2] > hi) return {};
    } else {
        float t0 = (lo - a[2]) / dz, t1 = (hi - a[2]) / dz;
        if (t0 > t1) {
            const float t = t0;
            t0 = t1;
            t1 = t;
        }
        if (t0 > first) first = t0;
        if (t1 < last) last = t1;
        if (first > last) return {};
    }
    const float x = a[0] - c[0], y = a[1] - c[1], dx = b[0] - a[0], dy = b[1] - a[1], rr = r * r;
    const float d2 = dx * dx + dy * dy;
    float nearest = d2 > 0.f ? -(x * dx + y * dy) / d2 : first;
    if (nearest < first) nearest = first;
    if (nearest > last) nearest = last;
    const float nx = x + dx * nearest, ny = y + dy * nearest;
    if (nx * nx + ny * ny > rr) return {};
    const float fx = x + dx * first, fy = y + dy * first;
    if (fx * fx + fy * fy <= rr) return {true, first};
    float outside = first, inside = nearest;
    for (int j = 0; j < 24; ++j) {
        const float t = (outside + inside) * .5f, px = x + dx * t, py = y + dy * t;
        if (px * px + py * py <= rr)
            inside = t;
        else
            outside = t;
    }
    return {true, inside};
}
}

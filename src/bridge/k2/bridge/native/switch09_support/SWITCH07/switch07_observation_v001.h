#pragma once
#include "../SWITCH06/switch06_visible_v001.h"
namespace switch07 {
#pragma pack(push, 1)
struct FrameSample {
    std::uint64_t index = 0;
    std::int64_t qpc = 0;
    double dt_ms = 0;
};
struct FrameProof {
    std::uint32_t magic_value = 0x3750574b, version = 1, bytes = sizeof(FrameProof);
    volatile LONG sequence = 0;
    switch06::IdWire self{};
    std::uint64_t written = 0, frequency = 0;
    FrameSample samples[256]{};
};
#pragma pack(pop)
static_assert(sizeof(FrameSample) == 24 && sizeof(FrameProof) == 6188, "SWITCH07 observation ABI");
}
inline bool switch07_observation_enabled = false; // Explicit candidate observation only; default inert.
#pragma comment(linker, "/EXPORT:Switch07FrameProof=_Switch07FrameProof,DATA")
extern "C" {
alignas(8) switch07::FrameProof Switch07FrameProof{};
}
inline void switch07_publish_frame() {
    if (!switch07_observation_enabled) return;
    auto& p = Switch07FrameProof;
    LARGE_INTEGER q{}, freq{};
    if (!QueryPerformanceCounter(&q) || !QueryPerformanceFrequency(&freq) || freq.QuadPart <= 0) return;
    if (!p.self.pid) {
        FILETIME a{}, b{}, c{}, d{};
        if (!GetProcessTimes(GetCurrentProcess(), &a, &b, &c, &d)) return;
        p.self = {GetCurrentProcessId(), (std::uint64_t(a.dwHighDateTime) << 32) | a.dwLowDateTime};
    }
    static LONGLONG previous = 0;
    const double dt = previous ? double(q.QuadPart - previous) * 1000.0 / double(freq.QuadPart) : 0;
    previous = q.QuadPart;
    InterlockedIncrement(&p.sequence);
    MemoryBarrier();
    const auto next = p.written + 1;
    p.samples[(next - 1) % 256] = {next, q.QuadPart, dt};
    p.frequency = std::uint64_t(freq.QuadPart);
    p.written = next;
    MemoryBarrier();
    InterlockedIncrement(&p.sequence);
}

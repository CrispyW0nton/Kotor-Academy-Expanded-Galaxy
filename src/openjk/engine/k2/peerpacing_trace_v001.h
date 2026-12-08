#pragma once

#include <windows.h>
#include <cstdint>

namespace peerpacing159 {

constexpr int BoundedBias(int bias, int elapsed, int nominal) {
    // Keep hidden pacing's correction within one nominal frame in either direction.
    const auto next = static_cast<std::int64_t>(bias) + elapsed - nominal;
    return next < -nominal ? -nominal : next > nominal ? nominal : static_cast<int>(next);
}

enum Phase {
    OuterWait, InputBridge, Config, Pace, SDLInput, Events1, Commands1,
    ModuleBridge, Server, Events2, Commands2, Client, HunkStart, Screen,
    Audio, Cinematic, Tail, SysPrint, ConsoleFile,
    ConfigSerialize, ConfigOpen, ConfigWrite, ConfigClose, EventRead, EventClientLoopback, EventServerLoopback, EventDispatch, PhaseCount
};

using Tick = std::int64_t;
constexpr int Capacity = 256;
constexpr Tick Magic = 0x39353150504a4b;

struct Sample {
    Tick serial, begin, end, previousEnd, cycles, engineFrame;
    Tick hidden, minimized, unfocused, busyWait, bounded;
    Tick elapsed, nominal, bias, target, warm, initialRemaining;
    Tick sleepCount, requestedMs, sleepTicks;
    Tick longestBegin, longestEnd, longestRequestMs;
    Tick phase[PhaseCount];
    Tick phaseBegin[PhaseCount];
    Tick phaseEnd[PhaseCount];
    Tick phaseCalls[PhaseCount];
    Tick phaseCycles[PhaseCount];
};

struct Trace {
    Tick magic, version, frequency, process, thread, capacity, sampleBytes, committed;
    Sample samples[Capacity];
};

static_assert(sizeof(Sample) == (23 + 5 * PhaseCount) * sizeof(Tick), "trace layout");
static_assert(sizeof(Trace) == 8 * sizeof(Tick) + Capacity * sizeof(Sample), "trace layout");

void Initialize();
bool ClampEnabled();
Tick Counter();
Sample* Current();

class Frame {
public:
    Frame();
    ~Frame();
    Frame(const Frame&) = delete;
    Frame& operator=(const Frame&) = delete;

private:
    Sample sample;
    ULONG64 startCycles;
    bool active;
};

class Scope {
public:
    explicit Scope(Phase phase) : sample(Current()), phase(phase), start(sample ? Counter() : 0) {
        if (sample && (phase == Config || phase == Events1 || phase == Events2 ||
                       phase == ConfigOpen || phase == ConfigWrite || phase == ConfigClose)) {
            QueryThreadCycleTime(GetCurrentThread(), &startCycles);
        }
    }
    ~Scope() {
        if (!sample) return;
        const Tick end = Counter();
        sample->phase[phase] += end - start;
        ++sample->phaseCalls[phase];
        ULONG64 cycles;
        if (startCycles && QueryThreadCycleTime(GetCurrentThread(), &cycles) && cycles >= startCycles) {
            sample->phaseCycles[phase] += static_cast<Tick>(cycles - startCycles);
        }
        if (end - start > sample->phaseEnd[phase] - sample->phaseBegin[phase]) {
            sample->phaseBegin[phase] = start;
            sample->phaseEnd[phase] = end;
        }
    }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

private:
    Sample* sample;
    Phase phase;
    Tick start;
    ULONG64 startCycles = 0;
};

class SleepSample {
public:
    explicit SleepSample(int ms) : sample(ms > 0 ? Current() : nullptr),
        request(ms), start(sample ? Counter() : 0) {}
    ~SleepSample() {
        if (!sample) return;
        const Tick end = Counter();
        ++sample->sleepCount;
        sample->requestedMs += request;
        sample->sleepTicks += end - start;
        if (end - start > sample->longestEnd - sample->longestBegin) {
            sample->longestBegin = start;
            sample->longestEnd = end;
            sample->longestRequestMs = request;
        }
    }
    SleepSample(const SleepSample&) = delete;
    SleepSample& operator=(const SleepSample&) = delete;

private:
    Sample* sample;
    int request;
    Tick start;
};

} // namespace peerpacing159

#if defined(PEERPACING159_IMPLEMENTATION)
namespace peerpacing159 {

namespace {
Trace* trace;
Tick previousEnd;
bool clampEnabled;
thread_local Sample* current;
}

void Initialize() {
    wchar_t flag[2] = {};
    clampEnabled = GetEnvironmentVariableW(L"KJA_PEERPACING159_CLAMP", flag, 2) == 1 &&
        flag[0] == L'1';
    wchar_t path[MAX_PATH] = {};
    const DWORD length = GetEnvironmentVariableW(L"KJA_PEERPACING159_TRACE", path, MAX_PATH);
    LARGE_INTEGER frequency;
    if (!length || length >= MAX_PATH || !QueryPerformanceFrequency(&frequency)) return;

    // Mapping and page initialization happen once, before the main loop.
    const HANDLE file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
        nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    const HANDLE mapping = CreateFileMappingW(file, nullptr, PAGE_READWRITE, 0,
        static_cast<DWORD>(sizeof(Trace)), nullptr);
    if (mapping) {
        trace = static_cast<Trace*>(MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, sizeof(Trace)));
        CloseHandle(mapping);
    }
    CloseHandle(file);
    if (!trace) return;
    ZeroMemory(trace, sizeof(Trace));
    trace->version = 2;
    trace->frequency = frequency.QuadPart;
    trace->process = GetCurrentProcessId();
    trace->thread = GetCurrentThreadId();
    trace->capacity = Capacity;
    trace->sampleBytes = sizeof(Sample);
    trace->magic = Magic;
}

bool ClampEnabled() { return clampEnabled; }
Sample* Current() { return current; }

Tick Counter() {
    LARGE_INTEGER value;
    QueryPerformanceCounter(&value);
    return value.QuadPart;
}

Frame::Frame() : active(trace != nullptr) {
    if (!active) return;
    sample = {};
    sample.begin = Counter();
    sample.previousEnd = previousEnd;
    if (!QueryThreadCycleTime(GetCurrentThread(), &startCycles)) startCycles = 0;
    current = &sample;
}

Frame::~Frame() {
    if (!active) return;
    current = nullptr;
    sample.end = Counter();
    previousEnd = sample.end;
    const Tick slow = trace->frequency / 20; // 50 ms
    if (sample.end - sample.begin < slow &&
        (!sample.previousEnd || sample.begin - sample.previousEnd < slow)) return;

    ULONG64 endCycles;
    sample.cycles = startCycles && QueryThreadCycleTime(GetCurrentThread(), &endCycles) &&
        endCycles >= startCycles ? static_cast<Tick>(endCycles - startCycles) : -1;
    sample.serial = trace->committed + 1;
    Sample& slot = trace->samples[(sample.serial - 1) % Capacity];
    slot.serial = 0;
    MemoryBarrier();
    const Tick serial = sample.serial;
    sample.serial = 0;
    slot = sample;
    MemoryBarrier();
    slot.serial = serial;
    MemoryBarrier();
    trace->committed = serial;
}

} // namespace peerpacing159
#endif

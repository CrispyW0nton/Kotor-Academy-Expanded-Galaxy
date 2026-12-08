#pragma once
#include <windows.h>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace wristair163 {
constexpr unsigned npcCount = 7;
constexpr unsigned playerSlot = npcCount, hookReady = playerSlot + 1, hookRequest = hookReady + 1;
constexpr unsigned firstPulse = hookRequest + 1, pulseCount = 3, slots = firstPulse + pulseCount;
constexpr uint32_t readyBit = 0x8000u;
enum Ability : uint32_t { Flame, Missile, Bolt, Grapple, AirMissile, Invalid };

struct Key {
    uint32_t host = 0, actor = 0, generation = 0, epoch = 0, area = 0, cue = 0;
    bool matches(const Key& b) const {
        return host && actor && epoch && area && cue && host == b.host && actor == b.actor &&
               generation == b.generation && epoch == b.epoch && area == b.area && cue == b.cue;
    }
};

#pragma pack(push, 8)
struct Sample {
    volatile LONG seq = 0;
    uint32_t frame = 0;
    uint64_t stamp = 0;
    Key key{};
    uint32_t target = 0, targetGen = 0, item = 0, kind = Invalid, elapsed = 0;
    float origin[3]{}, axis[3]{};
};
struct Shared {
    uint32_t magic = 0, bytes = 0, version = 0, pid = 0;
    Sample samples[slots];
};
#pragma pack(pop)
static_assert(sizeof(Sample) == 88 && sizeof(Shared) == 1160, "WRISTAIR163 paired layout");

inline float squared(const float* a) {
    return a[0] * a[0] + a[1] * a[1] + a[2] * a[2];
}

inline bool freshPose(const Sample& s, const Key& key, Ability kind, uint64_t now, uint64_t frequency) {
    const float length = squared(s.axis);
    return key.matches(s.key) && s.item && (s.kind == kind || (kind == Missile && s.kind == AirMissile)) && frequency &&
           s.stamp && s.stamp <= now && now - s.stamp <= frequency * 90 / 1000 && std::isfinite(squared(s.origin)) &&
           std::isfinite(length) && std::fabs(length - 1.f) < .005f;
}

inline bool qualified(const Sample& s, const Key& key, uint32_t target, uint32_t generation, Ability kind, uint64_t now,
                      uint64_t frequency) {
    return target && s.target == target && s.targetGen == generation && freshPose(s, key, kind, now, frequency);
}

inline bool pointsAt(const Sample& s, const float* point) {
    const float d[] = {point[0] - s.origin[0], point[1] - s.origin[1], point[2] - s.origin[2]};
    const float range = std::sqrt(squared(d));
    return std::isfinite(range) && range > .1f &&
           (d[0] * s.axis[0] + d[1] * s.axis[1] + d[2] * s.axis[2]) >= range * .9781476f; // 12 degrees
}

inline bool advances(uint32_t prior, uint32_t cue) {
    return cue && (!prior || (cue != prior && uint32_t(cue - prior) < 0x80000000u));
}

struct Channel {
    HANDLE handle = nullptr;
    Shared* data = nullptr;
    uint64_t nextOpen = 0;

    bool open(bool host) {
        if (data) return true;
        const auto now = GetTickCount64();
        if (now < nextOpen) return false;
        nextOpen = now + 500;
        char name[128] = "Local\\EGTEST01_v002.KotorJABridge.WristAir163.v1";
        char suffix[48]{};
        const auto count = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix);
        if (count >= sizeof suffix) return false;
        for (unsigned i = 0; i < count; ++i) {
            const char c = suffix[i];
            if (!(c == '_' || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) return false;
        }
        if (count) {
            strcat_s(name, ".");
            strcat_s(name, suffix);
        }
        constexpr DWORD access = FILE_MAP_READ | FILE_MAP_WRITE;
        handle = host ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name)
                      : OpenFileMappingA(access, FALSE, name);
        if (!handle) return false;
        const bool created = host && GetLastError() != ERROR_ALREADY_EXISTS;
        data = static_cast<Shared*>(MapViewOfFile(handle, access, 0, 0, sizeof(Shared)));
        constexpr uint32_t magic = 0x33364157;
        if (data && created) {
            std::memset(data, 0, sizeof(Shared));
            data->bytes = sizeof(Shared);
            data->version = 1;
            data->pid = GetCurrentProcessId();
            MemoryBarrier();
            data->magic = magic;
        }
        if (data && data->magic == magic && data->bytes == sizeof(Shared) && data->version == 1 &&
            (!host || data->pid == GetCurrentProcessId()))
            return true;
        if (data) UnmapViewOfFile(data);
        CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
        return false;
    }

    bool read(unsigned index, Sample& out) const {
        if (!data || index >= slots) return false;
        const auto& source = data->samples[index];
        for (unsigned i = 0; i < 4; ++i) {
            const auto seq = source.seq;
            if (seq & 1) continue;
            MemoryBarrier();
            std::memcpy(&out, &source, sizeof out);
            MemoryBarrier();
            if (seq == source.seq) return true;
        }
        return false;
    }

    void publish(unsigned index, const Sample& source, bool host = true) {
        const bool hostSlot = index <= hookReady;
        if (index >= slots || hostSlot != host || !open(host)) return;
        auto& dst = data->samples[index];
        InterlockedOr(&dst.seq, 1);
        MemoryBarrier();
        std::memcpy(&dst.frame, &source.frame, sizeof(Sample) - offsetof(Sample, frame));
        MemoryBarrier();
        InterlockedIncrement(&dst.seq);
    }
};
}

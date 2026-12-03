#pragma once
#include "mdjet13s1_wire_v002.h"

namespace kja_jetfall {
constexpr unsigned hitSlots = 7;
constexpr uint32_t hitMagic = 0x33464a4b;
struct Hit {
    volatile uint32_t seq = 0;
    uint32_t pad = 0;
    uint64_t qpc = 0; // Publication time.
    uint64_t contact = 0;
    uint32_t host = 0, id = 0, generation = 0, area = 0;
};
struct HitMailbox {
    volatile LONG magic;
    uint32_t bytes;
    Hit hits[hitSlots];
};
static_assert(sizeof(Hit) == 40 && sizeof(HitMailbox) == 288, "Jet-fall x86/x64 mailbox");

class HitChannel {
    HANDLE handle = nullptr;
    uint64_t nextOpen = 0;
    unsigned nextHit = 0;
public:
    HitMailbox* data = nullptr;

    bool open(bool owner) {
        if (data) return true;
        const auto now = GetTickCount64();
        if (now < nextOpen) return false;
        nextOpen = now + 200;
        char name[96] = "Local\\KotorJABridge.JetFall.v1";
        char suffix[48]{};
        const DWORD count = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
        if (count >= sizeof(suffix)) return false;
        for (DWORD i = 0; i < count; ++i) {
            const char c = suffix[i];
            if (!(c == '_' || (c >= 'a' && c <= 'z') ||
                  (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return false;
        }
        if (count) { strcat_s(name, "."); strcat_s(name, suffix); }
        handle = owner ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                             0, sizeof(HitMailbox), name)
                       : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        if (!handle) return false;
        const bool initialize = owner && GetLastError() != ERROR_ALREADY_EXISTS;
        data = static_cast<HitMailbox*>(MapViewOfFile(handle, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(HitMailbox)));
        if (data && initialize) {
            std::memset(data, 0, sizeof(*data));
            data->bytes = sizeof(*data);
            InterlockedExchange(&data->magic, hitMagic);
        }
        if (data && data->magic == hitMagic && data->bytes == sizeof(*data)) return true;
        if (data) UnmapViewOfFile(data);
        CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
        return false;
    }

    bool accept(uint32_t host, uint32_t id, uint32_t generation, uint32_t area, uint64_t contact, uint32_t cause = 0) {
        LARGE_INTEGER now{};
        if (!host || !contact || !QueryPerformanceCounter(&now) || !open(true)) return false;
        Hit hit{};
        hit.qpc = static_cast<uint64_t>(now.QuadPart);
        hit.contact = contact;
        hit.pad = cause; // Zero is the original confirmed Saber receipt.
        hit.host = host; hit.id = id; hit.generation = generation; hit.area = area;
        mdjet13s1_wire::write(data->hits[nextHit++ % hitSlots], hit);
        return true;
    }
};
}

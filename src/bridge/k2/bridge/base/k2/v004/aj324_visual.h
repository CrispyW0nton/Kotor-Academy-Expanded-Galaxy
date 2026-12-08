#pragma once
#include "throwfix02_wire_v001.h"

namespace aj324_visual {
struct Row {
    uint32_t caster, actor, ticket, epoch, player, stamp;
    float x, y, z, yaw;
    uint32_t fighting;
};
struct Snapshot {
    Row rows[16];
};
using Slot = kja_throwfix02::Slot<Snapshot>;
static_assert(sizeof(Row) == 44 && sizeof(Slot) == 712, "Ajunta projection ABI");

struct Channel {
    HANDLE handle = nullptr;
    Slot* slot = nullptr;
    uint64_t retry = 0;

    void close() {
        if (slot) UnmapViewOfFile(slot);
        if (handle) CloseHandle(handle);
        slot = nullptr;
        handle = nullptr;
    }
    ~Channel() { close(); }
    bool open(bool host) {
        if (slot) return true;
        const auto now = GetTickCount64();
        if (now < retry) return false;
        retry = now + 200;
        char suffix[48]{}, name[150]{};
        const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
        if (n >= sizeof(suffix)) return false;
        for (DWORD i = 0; i < n; ++i) {
            const char c = suffix[i];
            if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_')) return false;
        }
#if defined(KJA_LEVELPICK_K1) || defined(KJA_K1_CAMPAIGN)
        const char* campaign = "K1";
#else
        const char* campaign = "K2";
#endif
        std::snprintf(name, sizeof(name), "Local\\EGTEST01_v002.KotorJABridge.Ajunta324.%s.v1%s%s", campaign,
                      n ? "." : "", suffix);
        handle = host ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Slot), name)
                      : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        if (!handle) return false;
        slot = static_cast<Slot*>(MapViewOfFile(handle, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Slot)));
        if (!slot) {
            close();
            return false;
        }
        if (host) {
            // A surviving reader may still hold an interrupted predecessor's mapping.
            InterlockedExchange(&slot->seq, 1);
            std::memset(&slot->value, 0, sizeof(slot->value));
            MemoryBarrier();
            InterlockedExchange(&slot->seq, 2);
        }
        return true;
    }
};
}

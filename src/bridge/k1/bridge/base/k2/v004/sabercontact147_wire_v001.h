#pragma once
#include "sabercontact147_policy_v001.h"

namespace sabercontact147 {
using Slot = kja_throwfix02::Slot<Stream>;
static_assert(sizeof(Scope) == 32 && sizeof(Pose) == 32 && sizeof(Span) == 72 && sizeof(Stream) == 1192 &&
                  sizeof(Slot) == 1200,
              "SABERCONTACT147 x86/x64 wire");

struct Channel {
    HANDLE handle = nullptr;
    Slot* slot = nullptr;
    uint64_t host = 0, retry = 0;
    void close() {
        if (slot) UnmapViewOfFile(slot);
        if (handle) CloseHandle(handle);
        slot = nullptr;
        handle = nullptr;
    }
    ~Channel() { close(); }
    bool open(uint64_t identity, bool owner) {
        if (!identity) return false;
        if (slot && host == identity) return true;
        const auto now = GetTickCount64();
        if (identity == host && now < retry) return false;
        close();
        host = identity;
        retry = now + 200;
        char name[80]{};
        std::snprintf(name, sizeof(name), "Local\\KJA.SaberContact147.v1.%016llx",
                      static_cast<unsigned long long>(host));
        handle = owner ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Slot), name)
                       : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        if (!handle) return false;
        slot = static_cast<Slot*>(MapViewOfFile(handle, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Slot)));
        if (slot) return true;
        close();
        return false;
    }
};
}

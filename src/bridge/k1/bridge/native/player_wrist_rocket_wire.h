#pragma once
#include <windows.h>
#include <cstdint>
#include <cstdio>

namespace player_wrist_rocket {
struct Key {
    uint32_t pid, actor, area, epoch, profile, cue;
    bool same(const Key& x) const {
        return pid == x.pid && actor == x.actor && area == x.area && epoch == x.epoch && profile == x.profile &&
               cue == x.cue;
    }
};
enum Outcome : uint32_t { Reflected = 1, Caught = 2 };
struct Permit {
    Key key;
    uint32_t catcher, when;
};
struct Hit {
    Key key;
    uint32_t outcome, source, sourceGen, target, targetGen, when;
};
inline bool fresh(uint32_t then, uint32_t now, uint32_t interval) {
    return now - then <= interval;
}
template <class T> struct Mailbox {
    volatile LONG version;
    T value;
    void post(const T& next) {
        const LONG v = InterlockedCompareExchange(&version, 0, 0);
        InterlockedExchange(&version, LONG((uint32_t(v) & ~1u) + 1u));
        value = next;
        InterlockedIncrement(&version);
    }
    bool read(T& saved) {
        const LONG v = InterlockedCompareExchange(&version, 0, 0);
        if (!v || (v & 1)) return false;
        saved = value;
        return v == InterlockedCompareExchange(&version, 0, 0);
    }
};
struct Page {
    Mailbox<Permit> host;
    Mailbox<Hit> peer;
};
static_assert(sizeof(Key) == 24 && sizeof(Permit) == 32 && sizeof(Hit) == 48 && sizeof(Page) == 88);
struct Wire {
    HANDLE handle = nullptr;
    Page* page = nullptr;
    ~Wire() {
        if (page) UnmapViewOfFile(page);
        if (handle) CloseHandle(handle);
    }
    bool open(bool owner) {
        if (page) return true;
        if (!handle) {
            char suffix[48]{}, name[112]{};
            if (GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix) >= sizeof suffix) return false;
            std::snprintf(name, sizeof name, "Local\\KJA.PlayerWristRocket.v1.%s", suffix);
            handle = owner ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Page), name)
                           : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        }
        if (handle) page = static_cast<Page*>(MapViewOfFile(handle, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Page)));
        return page != nullptr;
    }
};
}

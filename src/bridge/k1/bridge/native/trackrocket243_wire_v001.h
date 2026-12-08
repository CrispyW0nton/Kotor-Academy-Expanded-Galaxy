#pragma once
#include <windows.h>
#include <cstdio>
#include "trackrocket243_policy_v001.h"

namespace trackrocket243 {
static_assert(sizeof(Identity) == 8 && sizeof(Blast) == 832);
struct FireRequest {
    uint32_t host = 0, area = 0, actor = 0, epoch = 0, item = 0, when = 0;
    uint64_t edge = 0;
    Mode mode = Mode::Normal;
    Vec aim{};
    bool matches(uint32_t pid, uint32_t map, uint32_t owner, uint32_t lease, uint32_t worn, uint64_t request,
                 uint32_t variant) const {
        return edge && edge == request && host == pid && area == map && actor == owner && epoch == lease &&
               item == worn && uint32_t(mode) == variant;
    }
};
static_assert(sizeof(FireRequest) == 48);
template <class T> struct Mailbox {
    volatile LONG seq;
    T value;
};
struct Page {
    Mailbox<Blast> blasts[blastSlots];
    Mailbox<FireRequest> fire;
};
struct Channel {
    HANDLE section = nullptr;
    Page* page = nullptr;
    Channel() = default;
    Channel(const Channel&) = delete;
    Channel& operator=(const Channel&) = delete;
    ~Channel() {
        if (page) UnmapViewOfFile(page);
        if (section) CloseHandle(section);
    }
    bool open(bool host) {
        if (page) return true;
        if (!section) {
            char suffix[48]{}, name[112]{};
            if (GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix) >= sizeof suffix) return false;
            std::snprintf(name, sizeof name, "Local\\KJA.TrackRocket243.v1.%s", suffix);
            section = host ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Page), name)
                           : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        }
        if (section) page = static_cast<Page*>(MapViewOfFile(section, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Page)));
        return page != nullptr;
    }
    template <class T> static bool readBox(Mailbox<T>& box, T& out) {
        const LONG before = InterlockedCompareExchange(&box.seq, 0, 0);
        if (!before || (before & 1)) return false;
        out = box.value;
        return before == InterlockedCompareExchange(&box.seq, 0, 0);
    }
    template <class T> static void postBox(Mailbox<T>& box, const T& value) {
        const auto before = uint32_t(InterlockedCompareExchange(&box.seq, 0, 0));
        InterlockedExchange(&box.seq, LONG((before & ~1u) + 1u));
        box.value = value;
        InterlockedIncrement(&box.seq);
    }
    bool read(unsigned slot, Blast& out) const { return page && slot < blastSlots && readBox(page->blasts[slot], out); }
    void post(unsigned slot, const Blast& value) {
        if (page && slot < blastSlots) postBox(page->blasts[slot], value);
    }
    bool readFire(FireRequest& out) const { return page && readBox(page->fire, out); }
    void postFire(const FireRequest& value) {
        if (page) postBox(page->fire, value);
    }
};
inline Channel& channel() {
    static Channel bus;
    return bus;
}
}

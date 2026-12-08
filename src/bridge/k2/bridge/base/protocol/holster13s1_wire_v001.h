#pragma once
// Separate sideband: no keymap, EQ12, NPC v2 or pose ABI changes.
#include <cstdint>
#include <cstring>
namespace kja_h13 {
constexpr uint32_t wire_magic = 0x3148334b, wire_version = 1, actors = 3;
constexpr uint32_t input_busy = 1u << 16; // additive INPUT02 capabilities; old readers ignore it
struct WireActor {
    uint32_t actor = 0, area = 0, right = 0, left = 0, revision = 0;
    uint32_t drawn = 0, sheath = 0, serial = 0, controlled = 0, blocked = 0;
    uint32_t generation = 0, epoch = 0;
};
struct Packet {
    uint32_t magic = wire_magic, version = wire_version, bytes = sizeof(Packet), enabled = 0;
    uint32_t producer = 0, session = 0, area = 0, count = 0;
    uint64_t qpc = 0;
    WireActor actor[actors]{};
};
static_assert(sizeof(WireActor) == 48 && sizeof(Packet) == 184, "HOLSTER13S1 fixed cross-bitness wire");
inline bool fresh(const Packet& p, uint64_t now, uint64_t freq) {
    return p.magic == wire_magic && p.version == wire_version && p.bytes == sizeof(Packet) && p.enabled == 1 &&
           p.producer && p.session && p.area && p.count <= actors && p.qpc && freq && p.qpc <= now &&
           now - p.qpc <= freq / 4;
}
inline const WireActor* find(const Packet& p, uint32_t actor, uint32_t right, uint32_t left, uint32_t revision) {
    for (uint32_t i = 0; i < p.count && i < actors; ++i) {
        const auto& a = p.actor[i];
        if (a.actor == actor && a.area == p.area && a.right == right && a.left == left && a.revision == revision &&
            a.drawn <= 1 && a.sheath <= 4 && a.controlled <= 1 && a.blocked <= 1)
            return &a;
    }
    return nullptr;
}
}
#ifdef _WIN32
#include <windows.h>
namespace kja_h13 {
struct Shared {
    volatile LONG sequence = 0;
    uint32_t pad = 0;
    Packet packet{};
};
static_assert(sizeof(Shared) == 192, "HOLSTER13S1 mapping bytes");
class Channel {
    HANDLE handle_ = nullptr;
    Shared* data_ = nullptr;

public:
    Channel() = default;
    Channel(const Channel&) = delete;
    Channel& operator=(const Channel&) = delete;
    ~Channel() { close(); }
    void close() {
        if (data_) UnmapViewOfFile(data_);
        if (handle_) CloseHandle(handle_);
        data_ = nullptr;
        handle_ = nullptr;
    }
    bool open(bool writer) {
        if (data_) return true;
        constexpr auto key = L"Local\\KJA.holster13s1.v1";
        handle_ = writer ? CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), key)
                         : OpenFileMappingW(FILE_MAP_READ, FALSE, key);
        if (!handle_) return false;
        data_ = static_cast<Shared*>(
            switch08::ipc::map_slot(handle_, data_, writer ? FILE_MAP_ALL_ACCESS : FILE_MAP_READ, 0, 0, sizeof(Shared),
                                    "holster13s1_wire_v001.h:48", [this, writer] { return open(writer); }));
        if (!data_) {
            close();
            return false;
        }
        return true;
    }
    void write(const Packet& p) {
        if (!data_) return;
        // A prior crashed writer can leave an odd sequence. There is one K2 producer; its new session repairs that
        // abandoned write before use.
        if (data_->sequence & 1) InterlockedIncrement(&data_->sequence);
        InterlockedIncrement(&data_->sequence);
        MemoryBarrier();
        std::memcpy(&data_->packet, &p, sizeof(p));
        MemoryBarrier();
        InterlockedIncrement(&data_->sequence);
    }
    bool read(Packet& p) const {
        if (!data_) return false;
        // One bounded read; a writer in progress is simply unavailable now.
        const LONG a = data_->sequence;
        if (a & 1) return false;
        MemoryBarrier();
        std::memcpy(&p, &data_->packet, sizeof(p));
        MemoryBarrier();
        return a == data_->sequence;
    }
};
}
#endif

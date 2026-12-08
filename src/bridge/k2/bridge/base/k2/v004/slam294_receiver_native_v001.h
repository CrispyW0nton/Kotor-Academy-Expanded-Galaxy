#pragma once
#include <windows.h>
#include <vector>
#include "slam294_receiver_gate_v001.h"
#include "saber_rebuild_resource_pins_SBR2_v001.h"
#include "saber_rebuild_sha_SBR2_v001.h"
#include "appearance_data_APPEAR01b_v001.h"

namespace kja_slam294 {
inline Selection selection;
inline DWORD thread = 0;

inline bool configure(bool k1, const wchar_t* ini, DWORD gameThread) {
    thread = gameThread;
    return selection.configure(k1, [ini](const wchar_t* key) {
        wchar_t value[4]{};
        return GetPrivateProfileStringW(L"slam270b_receivers", key, L"", value, 4, ini) == 1 && approved(value);
    });
}

namespace resources {
namespace tn = kja_droid_native;
inline bool fault = false;
inline bool& resource_fault() {
    return fault;
}
// Same game-thread CRes reader and guarded reference/demand lifecycle as SBR2.
#include "resource_lease_native_RESLEASE01_v001.inl"

inline bool ready(DWORD ownerThread) {
    if (fault || !ownerThread || GetCurrentThreadId() != ownerThread ||
        reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) != 0x400000)
        return false;
    __try {
        for (const auto& pin : kja_sbr2_resources::pins)
            if (std::memcmp(reinterpret_cast<const void*>(pin.address), pin.bytes, pin.size)) return false;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
        return false;
    }
}

inline bool read(const Lease& lease, std::uint32_t size, void* bytes) {
    __try {
        reinterpret_cast<void(__thiscall*)(uintptr_t, std::uint32_t, void*)>(0x711200)(lease.resource, size, bytes);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
        return false;
    }
}

inline bool matchResource(const char* name, const Leaf& leaf, bool borrowed) {
    struct Request {
        const char* name;
        std::uint16_t type;
        std::uint32_t size;
    };
    // Each requested length is a pinned exact count, bounded before allocation.
    if (fault || !leaf.size) return false;
    if (leaf.size > 8u * 1024u * 1024u) {
        // Permit large MDLs only by identity of the exact compiled chain pin.
        bool pinned = false;
        if (borrowed)
            for (const auto& row : receivers)
                if (row.parent && &row.mdl == &leaf && !std::strcmp(row.name, name)) pinned = true;
        if (!pinned) return false;
    }
    Lease lease;
    bool ok = acquire(lease, Request{name, leaf.type, leaf.size});
    if (ok) {
        try {
            std::vector<unsigned char> bytes(leaf.size);
            ok = read(lease, leaf.size, bytes.data()) &&
                 (borrowed ? kja_appear::sha256(bytes.data(), bytes.size())
                           : kja_sbr2_resources::sha256_hex(bytes.data(), bytes.size())) == leaf.sha;
        } catch (...) {
            ok = false;
        }
    }
    return close(lease) && ok && !fault;
}

inline bool matches(const char* name, const Leaf& leaf) {
    return matchResource(name, leaf, false);
}
inline bool matchesBorrowed(const char* name, const Leaf& leaf) {
    return matchResource(name, leaf, true);
}
}

inline bool verify_effective_chain(const Receiver& body) {
    return resources::ready(thread) && verifyBorrowedChain(body, resources::matchesBorrowed);
}

inline bool verify_effective_pair(const Receiver& receiver, DWORD ownerThread = thread) {
    return resources::ready(ownerThread) && verify(receiver, resources::matches);
}
}

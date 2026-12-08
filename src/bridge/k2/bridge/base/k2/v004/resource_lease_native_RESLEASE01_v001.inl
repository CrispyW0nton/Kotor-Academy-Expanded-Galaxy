// Included once inside each reader's namespace, after resource_fault. No guard: TRABORT and SBR2 each retain their own
// bounded fault/quarantine state.
#include "resource_lease_core_RESLEASE01_v001.inl"
using Lease = lease_core::Lease;
inline Lease quarantined_lease{};
inline bool lease_faulted = false;
struct LeaseOps {
    void quarantine(const Lease& l) {
        if (!lease_faulted) quarantined_lease = l;
        lease_faulted = true;
        resource_fault() = true;
    }
    bool counts(const Lease& l, lease_core::Counts& c) {
        __try {
            c.demands = tn::at<uint16_t>(l.resource, 4);
            c.references = tn::at<uint32_t>(l.resource, 0x1c);
            const auto key = tn::at<uintptr_t>(l.resource, 0x14);
            c.attached = key && tn::at<uintptr_t>(key, 0x10) == l.resource;
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool release_demand(const Lease& l) {
        __try {
            reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x7112b0)(l.resource);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool release_reference(const Lease& l) {
        __try {
            reinterpret_cast<uint32_t(__thiscall*)(uintptr_t, uintptr_t)>(0x713010)(l.manager, l.resource);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool destroy_borrowed(const Lease& l) {
        __try {
            const auto table = tn::at<uintptr_t>(l.resource, 0);
            reinterpret_cast<void*(__thiscall*)(uintptr_t, unsigned)>(tn::at<uintptr_t>(table, 0))(l.resource, 1);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool destroy_constructed(const Lease& l) {
        __try {
            reinterpret_cast<void(__thiscall*)(void*)>(0x7111a0)(reinterpret_cast<void*>(l.storage));
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool free_storage(const Lease& l) {
        __try {
            return HeapFree(GetProcessHeap(), 0, reinterpret_cast<void*>(l.storage)) != 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
};
template <class Resource> inline bool acquire(Lease& l, const Resource& r) {
    if (lease_faulted || resource_fault() || l.resource || l.storage || l.closed || l.quarantined) return false;
    __try {
        l.manager = *reinterpret_cast<uintptr_t*>(0xa1b490);
        if (!l.manager) return false;
        char ref[16]{};
        const size_t n = strnlen(r.name, 17);
        if (!n || n > 16) return false;
        memcpy(ref, r.name, n);
        l.uncertain = true;
        l.resource = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, const void*, uint16_t)>(0x712970)(l.manager,
                                                                                                          ref, r.type);
        l.uncertain = false;
        if (l.resource) {
            l.borrowed = true;
            l.reference_owned = true;
        } else {
            l.storage = reinterpret_cast<uintptr_t>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 0x28));
            if (!l.storage) return false;
            l.uncertain = true;
            reinterpret_cast<void(__thiscall*)(void*)>(0x7110d0)(reinterpret_cast<void*>(l.storage));
            l.constructed = true;
            l.resource = l.storage;
            reinterpret_cast<void(__thiscall*)(uintptr_t, const void*, uint16_t, uintptr_t)>(0x712b60)(
                l.manager, ref, r.type, l.resource);
            const auto key = tn::at<uintptr_t>(l.resource, 0x14);
            l.reference_owned = key && tn::at<uintptr_t>(key, 0x10) == l.resource;
            l.uncertain = false;
            if (!l.reference_owned) return false;
        }
        const uint16_t before = tn::at<uint16_t>(l.resource, 4);
        if (before == 0xffffu) return false; // never overflow a native ushort demand counter
        l.uncertain = true;
        const auto data = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x7111e0)(l.resource);
        const uint16_t after = tn::at<uint16_t>(l.resource, 4);
        if (after != before && after != uint32_t(before) + 1) return false; // uncertain: quarantine
        l.demanded = after == uint32_t(before) + 1;
        l.uncertain = false;
        return data && l.demanded && tn::at<uint32_t>(l.resource, 0x18) == r.size;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        l.uncertain = true;
        resource_fault() = true;
        return false;
    }
}
inline bool close(Lease& l) {
    LeaseOps ops;
    return lease_core::close(l, ops);
}

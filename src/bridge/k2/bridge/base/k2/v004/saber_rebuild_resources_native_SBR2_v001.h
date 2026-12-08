#pragma once
// Included inside kja_sabergui_native::sbr2host, after its Context definition. Exact retail CRes raw reader: engine
// effective key lookup (including module precedence), no speculative GFF parser or filesystem-only qualification.
namespace resources_native {
inline bool& resource_fault() {
    return context.faulted;
}
#include "resource_lease_native_RESLEASE01_v001.inl"
inline bool read(Lease& l, void* output, uint32_t size) {
    __try {
        reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t, void*)>(0x711200)(l.resource, size, output);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        context.faulted = true;
        return false;
    }
}

struct Reader {
    bool matches(const kja_sbr2_resources::Resource& r) {
        if (!context.allowed() || !r.size || r.size > 2 * 1024 * 1024) return false;
        for (const auto& p : kja_sbr2_resources::pins)
            if (!sb::bytes(context, p.address, p.bytes, p.size)) return false;
        Lease l;
        bool ok = acquire(l, r);
        if (ok) try {
                std::vector<unsigned char> bytes(r.size, 0);
                ok = read(l, bytes.data(), r.size) &&
                     kja_sbr2_resources::sha256_hex(bytes.data(), bytes.size()) == r.sha;
            } catch (...) {
                ok = false;
            }
        const bool closed = close(l);
        return ok && closed && context.allowed();
    }
};
inline kja_sbr2_resources::Check check;
inline bool qualify() {
    Reader reader;
    const bool was_refused = check.refused;
    const bool ok = check.step(reader);
    if (check.refused && !was_refused)
        notef("SBR2 effective resource refused: %s type=%u (%u/200)", kja_sbr2_resources::manifest[check.next].name,
              kja_sbr2_resources::manifest[check.next].type, unsigned(check.next));
    return ok;
}
}

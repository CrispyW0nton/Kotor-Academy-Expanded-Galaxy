#pragma once
// Session-only extension to the same membership seam used by MINDTRICK13O.
namespace kja_su02_allies {
struct Entry {
    uint32_t id = 0, area = 0;
    uintptr_t identity = 0;
};
inline Entry entries[24]{};
inline bool enabled = false;
inline bool member(uint32_t id) {
    if (!enabled) return false;
    for (const auto& e : entries)
        if (e.id == id && e.identity) {
            __try {
                auto c = kja_cb_native::creature(kja_cb_native::server(), id);
                return c == e.identity && kja_cb_native::field<uint32_t>(c, 0x90) == e.area;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return false;
            }
        }
    return false;
}
inline bool add(uint32_t id, uint32_t area, uintptr_t identity) {
    for (auto& e : entries)
        if (!e.id || e.id == id) {
            e = {id, area, identity};
            return true;
        }
    return false;
}
inline void clear() {
    for (auto& e : entries) e = {};
}
}

#pragma once
// Explicit console-route test context only. Never changes the tables or an untracked actor's module identity.
namespace kja_consolefix3_bind {
inline bool enabled = true;
struct Binding {
    uint32_t id = 0, area = 0;
    uintptr_t identity = 0;
    unsigned index = 0;
    bool flyer = false;
};
inline Binding rows[24]{};
inline void clear() {
    for (auto& b : rows) b = {};
}
inline void erase(uint32_t id) {
    for (auto& b : rows)
        if (b.id == id) b = {};
}
inline bool bind(uint32_t id, uint32_t area, uintptr_t identity, unsigned index, bool flyer) {
    if (!enabled || !identity) return false;
    erase(id);
    for (auto& b : rows)
        if (!b.id) {
            b = {id, area, identity, index, flyer};
            return true;
        }
    return false;
}
template <class Rows>
auto match(const Rows& table, uint32_t id, uint32_t area, uintptr_t identity, bool flyer, unsigned appearance,
           const char* model, const char* tag) -> decltype(&table[0]) {
    if (!enabled || !identity || !model || !tag) return nullptr;
    for (const auto& b : rows)
        if (b.id == id && b.area == area && b.identity == identity && b.flyer == flyer)
            for (const auto& r : table)
                if (r.index == b.index && r.appearance == appearance && r.model == model && r.tag == tag) return &r;
    return nullptr;
}
} // namespace kja_consolefix3_bind

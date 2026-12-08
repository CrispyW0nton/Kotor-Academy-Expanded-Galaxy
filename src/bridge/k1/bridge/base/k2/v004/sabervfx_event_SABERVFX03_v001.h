#pragma once
#include <cstdint>
#include <cstddef>
#include <type_traits>
namespace kja_sabervfx03 {
constexpr uint32_t tag = 0x5ab30000u, capability = 0x08000000u;
enum Cause : uint32_t { none = 0, heavy = 1, kill = 2, lock_break = 3 };
// Value event transported in an existing VFX02 SWING slot. The ring remains single-writer, whole-block seqlocked; no
// ABI, mapping or native address added.
struct Event {
    uint32_t cause = 0, attacker = 0, victim = 0, sequence = 0, session = 0, color = 0;
    uint64_t qpc = 0;
    float point[3]{};
    uint32_t point_known = 0;
};
static_assert(sizeof(Event) == 48 && offsetof(Event, qpc) == 24, "SABERVFX03 fixed event ABI");
static_assert(std::is_trivially_copyable<Event>::value && std::is_standard_layout<Event>::value,
              "SABERVFX03 value event");
constexpr bool tagged(uint32_t word) {
    return (word & 0xffff0000u) == tag;
}
constexpr uint32_t accepted_cause(unsigned status, unsigned result, int damage, unsigned kind, bool killed, int power) {
    return status == 0 && result >= 1 && result <= 3 && damage > 0 && kind == 1 ? (killed       ? kill
                                                                                   : power >= 3 ? heavy
                                                                                                : none)
                                                                                : none;
}
constexpr double weight(uint64_t born, uint64_t now, uint64_t frequency) {
    return !born || !frequency || now < born || double(now - born) * 1000.0 / frequency >= 120.0
               ? 0.0
               : 1.0 - double(now - born) * 1000.0 / frequency / 120.0;
}
constexpr float amplitude(double gain) {
    return !(gain > 0) ? 0.f : float(gain >= 2 ? .6 : .3 * gain);
}
constexpr bool flash_live(unsigned draws, double age) {
    return draws < 2 && age >= 0 && age < 120;
}
}

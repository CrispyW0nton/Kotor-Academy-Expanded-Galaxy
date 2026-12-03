#pragma once

namespace sboption01 {

// A host snapshots this value at admission and sends it only to the
// campaign-owned child. Bit 1 keeps the preference when bit 0 is off.
struct Options {
    bool battles = false;
    bool random = false;

    constexpr bool kja_space_battles_enabled() const { return battles; }
    constexpr bool kja_space_encounters_enabled() const { return battles && random; }
    constexpr char wire() const { return char('0' + int(battles) + 2 * int(random)); }
};

inline Options from_wire(const char* value)
{
    if (!value || value[0] < '0' || value[0] > '3' || value[1] != '\0') return {};
    const int flags = value[0] - '0';
    return {(flags & 1) != 0, (flags & 2) != 0};
}

inline constexpr char witness_cvar[] = "kja_sboption_v1";
inline constexpr wchar_t witness_cvar_w[] = L"kja_sboption_v1";

} // namespace sboption01

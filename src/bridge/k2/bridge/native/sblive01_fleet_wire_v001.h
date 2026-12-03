// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <charconv>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>

namespace sblive01 {
enum class FleetScene { taris, peragus, dxun, starForgeLight, starForgeDark, telos };
enum class Terminal { jump, clear, retreat, defeat };

struct FleetSpec {
    FleetScene scene;
    const char* id;
    const char* config;
    const char* mission;
    Terminal success;
    int minimumCredits;
    int maximumCredits;
};

inline constexpr FleetSpec fleetScenes[] = {
    {FleetScene::taris, "taris", "sbtaris01_v001.cfg", "sbtaris01", Terminal::jump, 5, 128},
    {FleetScene::peragus, "peragus", "peragusrun01_rehearsal_v001.cfg", "peragusrun01", Terminal::jump, 0, 0},
    {FleetScene::dxun, "dxun", "sb12b_dxun_v001.cfg", "dxun", Terminal::clear, 6, 6},
    {FleetScene::telos, "telos", "sb09_telos_v001.cfg", "telos_ravager_v001", Terminal::clear, 0, 0}
};

inline const FleetSpec* fleetSpec(std::string_view id)
{
    for (const auto& entry : fleetScenes)
        if (id == entry.id) return &entry;
    return nullptr;
}

inline std::string_view terminalName(Terminal terminal)
{
    switch (terminal) {
    case Terminal::jump: return "jump";
    case Terminal::clear: return "clear";
    case Terminal::retreat: return "retreat";
    case Terminal::defeat: return "defeat";
    }
    return {};
}

inline bool lowerHex(std::string_view value, std::size_t size)
{
    return value.size() == size && value.find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

struct FleetIdentity {
    std::uint64_t checkpoint = 0;
    std::uint64_t visit = 0;
    std::string ticket;
    std::string package;
    const FleetSpec* spec = nullptr;

    bool valid() const
    {
        return checkpoint && visit && spec && fleetSpec(spec->id) == spec &&
            lowerHex(ticket, 32) && lowerHex(package, 64);
    }
};

inline bool acceptsTerminal(const FleetSpec& spec, Terminal terminal, int credited)
{
    if (credited < 0 || credited > spec.maximumCredits) return false;
    return terminal == Terminal::defeat || terminal == Terminal::retreat ||
        (terminal == spec.success && credited >= spec.minimumCredits);
}

inline std::string fleetReceipt(const FleetIdentity& identity, Terminal terminal, int credited)
{
    if (!identity.valid() || !acceptsTerminal(*identity.spec, terminal, credited)) return {};
    return "SBLIVE01/1 " + identity.ticket + " " + identity.package + " " +
        std::to_string(identity.checkpoint) + " " + std::to_string(identity.visit) + " " +
        identity.spec->id + " " + std::string(terminalName(terminal)) + " " +
        std::to_string(credited) + "\n";
}

inline bool readFleetReceipt(std::string_view input, const FleetIdentity& identity,
                            Terminal& terminal, int& credited)
{
    if (!identity.valid() || input.empty() || input.size() > 224 || input.back() != '\n') return false;
    const auto scoreAt = input.rfind(' ');
    if (scoreAt == std::string_view::npos) return false;
    const auto score = input.substr(scoreAt + 1, input.size() - scoreAt - 2);
    int parsed = -1;
    const auto conversion = std::from_chars(score.data(), score.data() + score.size(), parsed);
    if (conversion.ec != std::errc{} || conversion.ptr != score.data() + score.size()) return false;
    for (auto candidate : {Terminal::jump, Terminal::clear, Terminal::retreat, Terminal::defeat}) {
        if (input == fleetReceipt(identity, candidate, parsed)) {
            terminal = candidate;
            credited = parsed;
            return true;
        }
    }
    return false;
}
} // namespace sblive01

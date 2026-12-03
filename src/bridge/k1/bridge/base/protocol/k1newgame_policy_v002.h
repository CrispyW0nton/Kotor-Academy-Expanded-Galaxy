#pragma once

namespace kja_k1newgame {
constexpr unsigned HeldNoclip = 2;

constexpr bool enemy_allowed(bool party, bool hostile, bool body) {
    return !party && hostile && body;
}

constexpr bool incoming_allowed(bool party, bool hostile, bool body, bool owned, bool presented) {
    return owned && presented && enemy_allowed(party, hostile, body);
}

constexpr bool keep_noclip(bool armed, bool latched, bool world_safe, bool same_actor) {
    return armed && latched && world_safe && same_actor;
}
}

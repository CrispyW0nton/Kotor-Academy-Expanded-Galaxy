//  SPDX-License-Identifier: GPL-2.0-only
//  Generated from the sealed FLIGHTFINAL150 private archives.
#pragma once
#include <string_view>
#include "FLIGHTHOST306_PINS.h"
namespace kja::space_campaign158 {
struct PackRow {
    std::string_view mission, from, to;
    const char* target;
    const char* archiveSha;
    const char* sceneSha;
    int credits;
    bool travel, ready;
};
inline constexpr PackRow packs[] = {
    {"k1.taris_escape.v1", "stunt_07", "ebo_m12aa", "content/packs/authored/k1.taris_escape.v1.zip",
     flight_pins306::k1_taris_escape_v1_pack, flight_pins306::k1_taris_escape_v1_scene, 6, false, false},
    {"k1.leviathan_escape.v1", "m40ad", "ebo_m40ad", "content/packs/authored/k1.leviathan_escape.v1.zip",
     flight_pins306::k1_leviathan_escape_v1_pack, flight_pins306::k1_leviathan_escape_v1_scene, 6, false, false},
    {"k1.unknown_world_arrival.v1", "stunt_34", "stunt_35", "content/packs/authored/k1.unknown_world_arrival.v1.zip",
     flight_pins306::k1_unknown_world_arrival_v1_pack, flight_pins306::k1_unknown_world_arrival_v1_scene, 6, false,
     false},
    {"k1.hk47_simulation.v1", "ebo_m12aa", "ebo_m12aa", "content/packs/authored/k1.hk47_simulation.v1.zip",
     flight_pins306::k1_hk47_simulation_v1_pack, flight_pins306::k1_hk47_simulation_v1_scene, 6, false, false},
    {"k1.travel_sith.v1", "dantooine|kashyyyk|manaan|korriban|yavin", "tatooine",
     "content/packs/travel/k1.travel_sith.v1.tatooine.6.zip", flight_pins306::k1_travel_sith_v1_tatooine_6_pack,
     flight_pins306::k1_travel_sith_v1_tatooine_6_scene, 6, true, true},
    {"k1.travel_pursuer.v1", "dantooine|tatooine|kashyyyk|manaan|yavin", "korriban",
     "content/packs/travel/k1.travel_pursuer.v1.korriban.0.zip", flight_pins306::k1_travel_pursuer_v1_korriban_0_pack,
     flight_pins306::k1_travel_pursuer_v1_korriban_0_scene, 0, true, true},
    {"k1.travel_pursuer.v1", "dantooine|kashyyyk|korriban|manaan|tatooine|yavin", "dantooine|kashyyyk|manaan|tatooine",
     "content/packs/travel/k1.travel_pursuer.v1.deepspace.0.zip", flight_pins306::k1_travel_pursuer_v1_deepspace_0_pack,
     flight_pins306::k1_travel_pursuer_v1_deepspace_0_scene, 0, true, true},
};
}

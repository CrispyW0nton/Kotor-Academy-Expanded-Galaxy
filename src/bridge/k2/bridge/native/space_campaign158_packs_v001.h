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
    {"k2.peragus_chase.v1", "003ebo", "003ebo", "content/packs/authored/k2.peragus_chase.v1.zip",
     flight_pins306::k2_peragus_chase_v1_pack, flight_pins306::k2_peragus_chase_v1_scene, 0, false, false},
    {"k2.telos_ravager.v1", "222tel", "851nih", "content/packs/authored/k2.telos_ravager.v1.zip",
     flight_pins306::k2_telos_ravager_v1_pack, flight_pins306::k2_telos_ravager_v1_scene, 0, false, true},
    {"k2.travel_exchange.v1",
     "dantooine|tatooine|kashyyyk|manaan|korriban|yavin|telos|citadel|m478|sleheyron|coruscant", "narshaddaa",
     "content/packs/travel/k2.travel_exchange.v1.narshaddaa.2.zip",
     flight_pins306::k2_travel_exchange_v1_narshaddaa_2_pack, flight_pins306::k2_travel_exchange_v1_narshaddaa_2_scene,
     2, true, true},
    {"k2.travel_exchange.v1",
     "dantooine|tatooine|kashyyyk|manaan|korriban|yavin|telos|citadel|m478|sleheyron|coruscant", "narshaddaa",
     "content/packs/travel/k2.travel_exchange.v1.narshaddaa.3.zip",
     flight_pins306::k2_travel_exchange_v1_narshaddaa_3_pack, flight_pins306::k2_travel_exchange_v1_narshaddaa_3_scene,
     3, true, true},
    {"k2.travel_exchange.v1",
     "dantooine|tatooine|kashyyyk|manaan|korriban|yavin|telos|citadel|m478|sleheyron|coruscant", "narshaddaa",
     "content/packs/travel/k2.travel_exchange.v1.narshaddaa.4.zip",
     flight_pins306::k2_travel_exchange_v1_narshaddaa_4_pack, flight_pins306::k2_travel_exchange_v1_narshaddaa_4_scene,
     4, true, true},
    {"k2.travel_hunters.v1",
     "dantooine|tatooine|kashyyyk|manaan|yavin|telos|citadel|narshaddaa|m478|sleheyron|coruscant", "korriban",
     "content/packs/travel/k2.travel_hunters.v1.korriban.2.zip", flight_pins306::k2_travel_hunters_v1_korriban_2_pack,
     flight_pins306::k2_travel_hunters_v1_korriban_2_scene, 2, true, true},
    {"k2.travel_hunters.v1",
     "dantooine|tatooine|kashyyyk|manaan|yavin|telos|citadel|narshaddaa|m478|sleheyron|coruscant", "korriban",
     "content/packs/travel/k2.travel_hunters.v1.korriban.3.zip", flight_pins306::k2_travel_hunters_v1_korriban_3_pack,
     flight_pins306::k2_travel_hunters_v1_korriban_3_scene, 3, true, true},
    {"k2.travel_hunters.v1",
     "dantooine|tatooine|kashyyyk|manaan|yavin|telos|citadel|narshaddaa|m478|sleheyron|coruscant", "korriban",
     "content/packs/travel/k2.travel_hunters.v1.korriban.4.zip", flight_pins306::k2_travel_hunters_v1_korriban_4_pack,
     flight_pins306::k2_travel_hunters_v1_korriban_4_scene, 4, true, true},
    {"k2.travel_krail.v1", "tatooine|kashyyyk|manaan|korriban|yavin|telos|citadel|narshaddaa|m478|sleheyron|coruscant",
     "dantooine", "content/packs/travel/k2.travel_krail.v1.dantooine.1.zip",
     flight_pins306::k2_travel_krail_v1_dantooine_1_pack, flight_pins306::k2_travel_krail_v1_dantooine_1_scene, 1, true,
     true},
    {"k2.travel_krail.v1",
     "citadel|coruscant|dantooine|kashyyyk|korriban|m478|manaan|narshaddaa|sleheyron|tatooine|telos|yavin",
     "korriban|narshaddaa", "content/packs/travel/k2.travel_krail.v1.deepspace.1.zip",
     flight_pins306::k2_travel_krail_v1_deepspace_1_pack, flight_pins306::k2_travel_krail_v1_deepspace_1_scene, 1, true,
     true},
    {"k2.travel_vexa.v1",
     "citadel|coruscant|dantooine|kashyyyk|korriban|m478|manaan|narshaddaa|sleheyron|tatooine|telos|yavin",
     "dantooine|korriban|narshaddaa", "content/packs/travel/k2.travel_vexa.v1.deepspace.1.zip",
     flight_pins306::k2_travel_vexa_v1_deepspace_1_pack, flight_pins306::k2_travel_vexa_v1_deepspace_1_scene, 1, true,
     true},
};
}

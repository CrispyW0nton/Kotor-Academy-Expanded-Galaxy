#pragma once
#include "FLIGHTHOST306_PINS.h"
namespace kja::telos_return203 {
inline constexpr bool pinsBound = true; // Product admission compares every digest before use.
inline constexpr auto& packSha = flight_pins306::k2_telos_ravager_v1_pack;
inline constexpr auto& sceneSha = flight_pins306::k2_telos_ravager_v1_scene;
inline constexpr auto& exeSha = flight_pins306::exe;
inline constexpr auto& setupSha = flight_pins306::setup;
inline constexpr auto& stageSha = flight_pins306::stage;
inline constexpr auto& localSha = flight_pins306::local;
}

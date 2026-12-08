#pragma once

namespace kja_ranged02 {
constexpr unsigned BashTag = 0xc5020000u;
enum Kit : unsigned { Heal = 1, Stim = 2, Shield = 4, Repair = 8, ForceTell = 16, BashTell = 32 };
enum KitPhase : unsigned { KitIdle = 0, KitTell = 1, KitReady = 2 };
}

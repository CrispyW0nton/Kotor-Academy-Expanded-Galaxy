#pragma once
//  GPL-2.0-only. Pure multiplier policy for the existing CONSOLE01 noclip lease.
#include <cmath>
namespace kja_spawnpick_flight {
inline bool scale(bool enabled,bool owned,bool fresh,bool foreground,bool fast,bool slow,float& value){
 if(!enabled||!owned||!fresh||!foreground||!std::isfinite(value)||value<0)return false;
 value*=slow?.25f:fast?4.f:1.f;return true; // Ctrl brakes even when Shift is held.
}
}
#ifdef KJA_BRIDGE
bool KJA_SpawnpickFlightScale(float&);
#else
inline bool KJA_SpawnpickFlightScale(float&){return false;}
#endif

#pragma once
#include <cstdint>
#include <cmath>
namespace kja_charge_heat {
struct Tune {
    float power_shot_multiplier=7.f;
    bool suspend_power_cooling_while_charging=true;
    bool valid()const{return std::isfinite(power_shot_multiplier)&&power_shot_multiplier>=1.f&&power_shot_multiplier<=10.f;}
};
inline float accepted_power_multiplier(const Tune& t){return t.valid()?t.power_shot_multiplier:7.f;}
inline float cooling_delta(float dt,const Tune& t,bool power,bool same_live_owner,bool charging,bool locked_or_venting){
    if(!std::isfinite(dt)||dt<0)return 0;
    // This never adds heat and never freezes overheat lockout/vent clocks.
    return t.valid()&&t.suspend_power_cooling_while_charging&&power&&same_live_owner&&charging&&!locked_or_venting?0.f:dt;
}
}

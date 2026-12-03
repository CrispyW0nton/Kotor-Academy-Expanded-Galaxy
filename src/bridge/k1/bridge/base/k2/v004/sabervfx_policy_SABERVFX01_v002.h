#pragma once
// SABERVFX01 policy v002 (13m SABERFX13M) = v001 unchanged plus the lock tick kind and the 13m meaning of the spare
// fields. Byte-identical copies: bridge base/k2/v004 and JA ja/openjk/code/kja. v001 stays included by its other users.
// The additions live in their own namespace: the bridge root includes this inside an anonymous namespace while v001 was
// already included at global scope (combat_runtime_CB01_v001.h), so v001 names are always reached as ::kja_sabervfx.
#include "sabervfx_policy_SABERVFX01_v001.h"
namespace kja_sabervfx13m {
// Kind 6 rides the same reserved SWING subtype (tag 0x5ab1). Kinds 4 (bolt) and 5 (hit) stay bridge-internal.
// An old bridge drops kind 6 in tagged(), and VFX01 consumes every 0x5ab1 word before first-person input.
constexpr unsigned lock_tick=6;
constexpr bool tagged13m(uint32_t v){return ::kja_sabervfx::tagged(v)||v==(::kja_sabervfx::tag|lock_tick);}
// 13m field meanings for tag 0x5ab1 (K2 metres; an old JA leaves them zero, an old bridge ignores them):
//   clash, lock, lock_tick: velocity = blade sweep of the contact point in m/s;
//                           endpoint = JA floor trace below the point, valid only with KJA_VFX_ALT.
//   lock_tick:              position = closest point between the two locked blades; normal = unit(cross(bladeA, bladeB)).
//                           Emitted every 50 ms per locked pair by one side only (presentation; the lock itself stays JA's).
//   wall:                   velocity = blade sweep; endpoint = the same blade's previous contact on the same surface,
//                           valid only with KJA_VFX_ALT (then the two points join into one scorch line).
// Join distance grows with blade speed: a 50 ms tick at 10 m/s moves the contact ~0.5 m.
constexpr double join_limit_m(double speed_mps,double age_s){
    const double s=speed_mps>0&&speed_mps<100?speed_mps:0,a=age_s>0&&age_s<1?age_s:0,l=.1+1.3*s*a;
    return l<.35?.35:l>1.2?1.2:l;
}
constexpr bool join13m(double dist_m,double speed_mps,double age_s){return dist_m>.002&&dist_m<=join_limit_m(speed_mps,age_s)&&age_s>0&&age_s<=.12;}
static_assert(tagged13m(::kja_sabervfx::tag|::kja_sabervfx::clash)&&tagged13m(::kja_sabervfx::tag|::kja_sabervfx::wall)&&
              tagged13m(::kja_sabervfx::tag|::kja_sabervfx::lock)&&tagged13m(::kja_sabervfx::tag|lock_tick),"13m kinds are tagged");
static_assert(!tagged13m(::kja_sabervfx::tag|::kja_sabervfx::bolt)&&!tagged13m(::kja_sabervfx::tag|::kja_sabervfx::hit)&&
              !::kja_sabervfx::tagged(::kja_sabervfx::tag|lock_tick),"bolt/hit stay internal; v001 drops kind 6");
static_assert(join_limit_m(0,.05)==.35&&join_limit_m(10,.05)>.74&&join_limit_m(50,.12)==1.2,"join scales with sweep");
}

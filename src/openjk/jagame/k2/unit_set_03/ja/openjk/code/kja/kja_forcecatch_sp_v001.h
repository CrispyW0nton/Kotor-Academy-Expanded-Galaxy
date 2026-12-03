#pragma once
#include "kja_forcefix03_v001.h"

struct gentity_s;
namespace kja_forcefix03 {
// Adapter owns the paid effect. claim reserves sole terminal authority for the
// original token and detaches the original terminal route. It may decline.
// current checks the producer's exact lease, area, generations and missile.
// terminal retires the paid effect once. A zero outcome is cancellation.
struct SpSettlement {
    bool (*current)(const ProjectileKey&,const gentity_s*)=nullptr;
    bool (*claim)(const ProjectileKey&,const gentity_s*)=nullptr;
    void (*terminal)(const ProjectileKey&,ReturnImpact,Point)=nullptr;
};
}
bool KJA_ForceCatchOffer(gentity_s* missile,gentity_s* catcher,gentity_s* thrower,
                        const kja_forcefix03::ProjectileKey&,const kja_forcefix03::CatchOffer&,
                        kja_forcefix03::CatchReceiver&,kja_forcefix03::CatchCooldown&,
                        const kja_forcefix03::SpSettlement&,int* drawn_roll=nullptr);
void KJA_ForceCatchPaidGrenade(gentity_s*);
kja_forcefix03::CatchCooldown& KJA_ForceCatchSharedCooldown();
bool KJA_ForceCatchRunMissile(gentity_s*);
void KJA_ForceCatchFree(gentity_s*);

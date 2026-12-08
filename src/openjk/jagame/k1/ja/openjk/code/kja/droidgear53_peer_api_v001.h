#pragma once

struct DroidGearFire53 {
    bool telling=false;
    int rapid_at=0;
};

unsigned KJA_DroidGear53SniperMinCm(gentity_t* e);
DroidGearFire53 KJA_DroidGear53Plan(gentity_t* e);
void KJA_DroidGear53Aim(gentity_t* e,bool aligned,bool ready);


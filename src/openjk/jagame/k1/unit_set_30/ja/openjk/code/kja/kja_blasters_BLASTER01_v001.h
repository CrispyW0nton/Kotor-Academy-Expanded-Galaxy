#pragma once
struct gentity_s;
int KJA_BlasterWeapon(unsigned revision,unsigned weaponClass,int fallback);
bool KJA_BlasterInput(gentity_s* actor,int& buttons);
bool KJA_BlasterBegin(gentity_s* actor,bool alt);
int KJA_BlasterFireCharge(); float KJA_BlasterHeatInterval(); float KJA_BlasterHeatSpread(); void KJA_BlasterHeatFrame(gentity_s* pl); // MODES02
int KJA_BlasterFireFamily(); // RAPID01: Normal 0, Rapid 1, Sniper 2, Power 3; -1 outside a KJA fire
void KJA_BlasterEnd();
int KJA_BlasterSaberGate(gentity_s* missile,gentity_s* saber);
void KJA_BlasterReflected(gentity_s* missile,gentity_s* defender);
bool KJA_BlasterAimReflect(gentity_s* missile);

// ENEMY03 equipment veto applies even when the ranged extension is disabled/stale.
bool KJA_MeleeCannotDeflect(const gentity_t* ent);

// GUNPLAY01 opt-in, player only; legacy policy remains default.
struct usercmd_s;
bool KJA_BlasterChargeEnabled();
void KJA_BlasterChargeCancel();
void KJA_BlasterChargeInput(gentity_s*,usercmd_s*,int physical_buttons,bool allowed);
bool KJA_BlasterChargeAllow(gentity_s*);
bool KJA_BlasterChargeTake(gentity_s*);
float KJA_BlasterRapidHeatMultiplier();

float KJA_BlasterPowerHeatMultiplier();
float KJA_BlasterChargeCoolingDelta(float dt);

void KJA_GunplayCloseFeedback();

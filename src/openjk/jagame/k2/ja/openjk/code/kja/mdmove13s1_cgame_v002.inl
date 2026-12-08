#include <cmath>
#include <algorithm>
// Included by cg_players.cpp. The existing sound-on edge stays its sole owner.
extern bool KJA_MDMoveTimingEnabled(gentity_t*);
static float CG_MDMove13S1BladeDelta(centity_t* cent,int saberNum,int bladeNum,bool on){
 const auto& saber=cent->gent->client->ps.saber[saberNum];
 const float maximum=saber.blade[bladeNum].lengthMax;
 if(KJA_MDMoveTimingEnabled(cent->gent)){
  const int index=on?saber.soundOn:saber.soundOff;
  // Same registered sample used by the existing emitter. Missing/unavailable sound fails to stock rate.
  if(index>0&&index<MAX_SOUNDS){
   const float ms=cgi_S_GetSampleLength(cgs.sound_precache[index]);
   if(std::isfinite(ms)&&ms>=20&&ms<=3000)return maximum*std::max(0,cg.frametime)/ms;
  }
 }
 return maximum/10*cg.frametime/100;
}

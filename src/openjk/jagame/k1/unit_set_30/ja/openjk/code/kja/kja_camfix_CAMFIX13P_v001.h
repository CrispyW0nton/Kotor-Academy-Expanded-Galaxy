// GPL-2.0-only. CAMFIX13P v001. Included before DUELCAM/CAM02/CAM01 in kja_game.cpp.
#include "kja_camfix_core_CAMFIX13P_v001.h"
void CG_CamFix13pTrace(trace_t*, const vec3_t, const vec3_t, const vec3_t, const vec3_t, int, int);
namespace camfix13p_ja {
static cvar_t *world=nullptr,*framing=nullptr,*followCam=nullptr,*height=nullptr,*focus=nullptr;
static uint32_t actorSkips=0, worldHits=0, capped=0;
static void Read() {
    if(!world){world=gi.cvar("kja_camfix13p_world","1",0); framing=gi.cvar("kja_camfix13p_frame","1",0);
        followCam=gi.cvar("kja_camfix13p_follow","1",0); height=gi.cvar("kja_camfix13p_height_cm","320",0);
        focus=gi.cvar("kja_camfix13p_focus_cm","130",0);}
    static int old=-1;
    const int bits=(world&&world->integer?1:0)|(framing&&framing->integer?2:0)|(followCam&&followCam->integer?4:0);
    if(bits!=old){old=bits;gi.Printf("CAMFIX13P JA config world=%d frame=%d follow=%d actor_fade=unavailable_left_drawn first_person=unchanged\n",bits&1,(bits>>1)&1,(bits>>2)&1);}
}
static bool Owns(){return mapping.data&&live&&!follow&&!frozen&&kja::fresh(input)&&input.player_owner==KJA_OWNER_JA
    &&input.combat_mode==KJA_COMBAT_ACTION&&!kja_script_blocked(&input)&&cg.renderingThirdPerson;}
static bool Frame(){Read();return framing&&framing->integer&&Owns()&&!kja_droid_ja::active;}
static bool Follow(){Read();return followCam&&followCam->integer&&Owns();}
static float Height(){Read();return height&&std::isfinite(height->value)?std::clamp(height->value*.01f,2.5f,5.f):3.2f;}
static float Focus(){Read();return focus&&std::isfinite(focus->value)?std::clamp(focus->value*.01f,.9f,1.7f):1.3f;}
}
bool KJA_CamFix13pWorldOnly(){camfix13p_ja::Read();return camfix13p_ja::world&&camfix13p_ja::world->integer&&camfix13p_ja::Owns();}
void KJA_CamFix13pActorSkip(){++camfix13p_ja::actorSkips;}
void KJA_CamFix13pWorldHit(){++camfix13p_ja::worldHits;}

// FOUNDRYAI01 v001 (Claude lane, 2026-11-07): aimed deflection for the PLAYER's saber. Included once at the end of
// kja_combat_impl_CB01_v001.cpp; called from g_missile.cpp right after the KJA-gated G_ReflectMissile (BLASTER01 gate = 1,
// i.e. K2's deflect roll already passed and the bolt is deflectable; red unblockables and non-deflectable sources never get
// here). Stock G_ReflectMissile aimed at the player's 'enemy' (often unset in KJA) or a random enemy in a cone, else threw the
// bolt back with +-0.2..0.7 per-axis noise: it rarely went back at the shooter. Now the bolt goes back at the ORIGINAL
// shooter's chest (velocity-led), inside a cone whose half-angle scales with: K2's aimed-reflect roll (kja_deflect_aimed_deg,
// default 2.5) vs a plain deflect (kja_deflect_wild_deg, default 9), an active block / timed parry (auto-block parry or
// reflect move up: x0.5), being caught mid-swing (x1.6) and the player's K2-derived saber defense level (x1.3-0.15*level).
// Damage stays K2's: KJA_BlasterReflected already re-tagged the shot as the player's reflected contact (d20 on hit).
// cvars: kja_deflect_aim 1 (0 = stock reflection), kja_deflect_aimed_deg, kja_deflect_wild_deg, kja_deflect_log 1.
#include "kja_squad_FOUNDRYAI01_v001.h"
extern qboolean PM_SaberInParry(int move);
extern qboolean PM_SaberInReflect(int move);
extern qboolean PM_SaberInAttack(int move);
extern qboolean PM_SaberInTransitionAny(int move);
namespace kja_fai01_deflect {
cvar_t *on=nullptr,*aimedDeg=nullptr,*wildDeg=nullptr,*logOn=nullptr;int logAt=0;uint32_t count=0;
gentity_t* coneTarget(gentity_t* d){
    vec3_t fwd,ang={0,d->client->ps.viewangles[YAW],0};AngleVectors(ang,fwd,nullptr,nullptr);gentity_t* best=nullptr;float bestDot=.5f;
    for(int n=1;n<ENTITYNUM_WORLD;++n){gentity_t* e=&g_entities[n];
        if(!e->inuse||!e->client||!e->NPC||e->health<=0||!KJA_CompOpponents(d,e))continue;
        vec3_t to;VectorSubtract(e->currentOrigin,d->currentOrigin,to);to[2]=0;if(VectorNormalize(to)<1.f)continue;
        const float dot=DotProduct(to,fwd);if(dot>bestDot){bestDot=dot;best=e;}}
    return best;
}
}
void KJA_ReflectAim(gentity_t* missile,gentity_t* defender,bool aimed){
    using namespace kja_fai01_deflect;
    if(!on){on=gi.cvar("kja_deflect_aim","1",0);aimedDeg=gi.cvar("kja_deflect_aimed_deg","2.5",0);
        wildDeg=gi.cvar("kja_deflect_wild_deg","9",0);logOn=gi.cvar("kja_deflect_log","1",0);}
    if(!on->integer||!missile||!missile->inuse||!defender||defender->s.number!=0||!defender->client)return;
    gentity_t* shooter=missile->lastEnemy;   // G_ReflectMissile stored the original owner before taking the bolt over
    if(!shooter||!shooter->inuse||!shooter->client||shooter->health<=0||shooter==defender)shooter=coneTarget(defender);
    if(!shooter)return;                      // nobody to send it back to: keep the stock reflection
    const float speed=VectorLength(missile->s.pos.trDelta);if(speed<1.f)return;
    vec3_t aim;CalcEntitySpot(shooter,SPOT_CHEST,aim);
    const float t=Distance(aim,missile->currentOrigin)/speed;
    for(int a=0;a<2;++a){float l=shooter->client->ps.velocity[a]*t;l=l>54.f?54.f:l<-54.f?-54.f:l;aim[a]+=l;}   // <= 1.5 m lead
    const playerState_t& ps=defender->client->ps;
    const bool active=PM_SaberInParry(ps.saberMove)||PM_SaberInReflect(ps.saberMove);
    const bool swinging=PM_SaberInAttack(ps.saberMove)||PM_SaberInTransitionAny(ps.saberMove);
    const float spread=kja_fai01::deflect_spread(aimed,active,swinging,ps.forcePowerLevel[FP_SABER_DEFENSE],aimedDeg->value,wildDeg->value);
    vec3_t dir;VectorSubtract(aim,missile->currentOrigin,dir);VectorNormalize(dir);
    // uniform direction inside the cone (half-angle 'spread')
    vec3_t right,up;PerpendicularVector(right,dir);CrossProduct(dir,right,up);
    const float cosMax=cosf(DEG2RAD(spread)),cz=1.f-Q_flrand(0.f,1.f)*(1.f-cosMax),sz=sqrtf(1.f-cz*cz>0.f?1.f-cz*cz:0.f),ph=Q_flrand(0.f,2.f*float(M_PI));
    vec3_t out;for(int a=0;a<3;++a)out[a]=dir[a]*cz+(right[a]*cosf(ph)+up[a]*sinf(ph))*sz;VectorNormalize(out);
    VectorScale(out,speed,missile->s.pos.trDelta);VectorCopy(missile->currentOrigin,missile->s.pos.trBase);missile->s.pos.trTime=level.time-10;
    ++count;
    if(logOn->integer&&level.time>=logAt){logAt=level.time+500;
        gi.Printf("FOUNDRYAI01 deflect shooter=%d aimed=%d active=%d swinging=%d def=%d spread_deg=%.1f err_deg=%.1f dist=%.1f n=%u\n",shooter->s.number,
            int(aimed),int(active),int(swinging),ps.forcePowerLevel[FP_SABER_DEFENSE],spread,RAD2DEG(acosf(cz>1.f?1.f:cz)),
            Distance(aim,missile->currentOrigin)/(metres>1.f?metres:KJA_DEFAULT_UNITS_PER_METRE),count);}
}

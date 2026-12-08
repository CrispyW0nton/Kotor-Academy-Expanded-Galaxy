//  GPL-2.0-only. Included once by kja_game.cpp after mapping/input state.
#include "../../../../protocol/kja_playdroid_win_PLAYDROID01_v001.h"
namespace kja_droid_ja {
static kja_playdroid::Channel channel;
static kja_playdroid::Packet body;
static bool active=false,saved=false;
static float units=36,feet=24,yaw=0;
static int time=0;
static uint32_t actor=KJA_ITEM_NONE,epoch=0;
static vec3_t oldMins,oldMaxs;
static int oldStand=0,oldCrouch=0,oldView=0;
static void restore(gentity_t* ent){
    if(saved&&ent&&ent->client){VectorCopy(oldMins,ent->mins);VectorCopy(oldMaxs,ent->maxs);
        ent->client->standheight=oldStand;ent->client->crouchheight=oldCrouch;ent->client->ps.viewheight=oldView;
        gi.linkentity(ent);}
    saved=active=false;actor=KJA_ITEM_NONE;epoch=0;time=0;
}
static void frame(gentity_t* ent,const kja_k2_block& in,bool live,bool frozen,float scale,float feetOffset){
    kja_loadout gear{};kja_get_loadout(&in,&gear);kja_playdroid::Packet p;
    const bool ok=ent&&ent->client&&channel.open(false,GetTickCount64())&&channel.read(p)
        &&kja::fresh(in)&&kja_playdroid::valid(p,kja::now(),kja::frequency(),gear,in.module_name)
        &&p.family!=kja_playdroid::organic;
    if(!ok||!live||frozen){restore(ent);return;}
    units=scale;feet=feetOffset;
    if(!std::isfinite(units)||units<=0||!std::isfinite(feet)){restore(ent);return;}
    if(actor!=p.player||epoch!=p.epoch){
        restore(ent);actor=p.player;epoch=p.epoch;yaw=in.player_yaw_k2;time=level.time;
        ent->client->ps.forceJumpCharge=0;ent->client->ps.forceJumpZStart=0;
        ent->client->ps.pm_flags&=~(PMF_JUMP_HELD|PMF_DUCKED);
        gi.Printf("PLAYDROID01 ja control id=%08x family=%s caps=nojump radius=%.3f height=%.3f\n",p.player,kja_playdroid::family_name(p.family),p.radius,p.height);
    }
    if(!saved){VectorCopy(ent->mins,oldMins);VectorCopy(ent->maxs,oldMaxs);oldStand=ent->client->standheight;
        oldCrouch=ent->client->crouchheight;oldView=ent->client->ps.viewheight;saved=true;}
    body=p;active=true;
    ent->mins[0]=ent->mins[1]=-p.radius*units;ent->mins[2]=-feet;
    ent->maxs[0]=ent->maxs[1]=p.radius*units;ent->maxs[2]=p.height*units-feet;
    ent->client->standheight=ent->client->crouchheight=int(ent->maxs[2]);
    ent->client->ps.viewheight=int(p.eye*units-feet);
    gi.linkentity(ent);
}
static void command(gentity_t* ent,usercmd_t* cmd){
    if(!active||!ent||!ent->client||!cmd)return;
    cmd->upmove=0; // jump and crouch-roll inputs both forbidden; gravity/knockback remain physical
    auto& ps=ent->client->ps;ps.forceJumpCharge=0;ps.forceJumpZStart=0;ps.pm_flags&=~(PMF_JUMP_HELD|PMF_DUCKED);
}
static float body_yaw(float wanted){
    if(!active)return wanted;
    const float dt=(level.time-time)*.001f;time=level.time;
    if(dt>0)yaw=kja_playdroid::turn_toward(yaw,wanted,body.turn,dt);
    return yaw;
}
}
bool KJA_DroidActive(gentity_t* ent){return ent&&ent->s.number==0&&kja_droid_ja::active;}
bool KJA_DroidCanJump(gentity_t* ent){return !KJA_DroidActive(ent)||!(kja_droid_ja::body.caps&kja_playdroid::no_jump);}
float KJA_DroidSpeed(gentity_t* ent,usercmd_t* cmd,float original){
    if(!KJA_DroidActive(ent))return original;
    return ((cmd->buttons&BUTTON_WALKING)?kja_droid_ja::body.walk:kja_droid_ja::body.run)*kja_droid_ja::units;
}
bool KJA_DroidBounds(gentity_t* ent,vec3_t mins,vec3_t maxs,int* viewheight){
    if(!KJA_DroidActive(ent))return false;
    VectorCopy(ent->mins,mins);VectorCopy(ent->maxs,maxs);*viewheight=int(kja_droid_ja::body.eye*kja_droid_ja::units-kja_droid_ja::feet);
    return true;
}

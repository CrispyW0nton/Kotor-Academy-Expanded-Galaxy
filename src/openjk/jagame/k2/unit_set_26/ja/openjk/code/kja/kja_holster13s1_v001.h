#pragma once
// JA presentation adapter only. K2 d20 and equipped inventory remain untouched.
#include "protocol/holster13s1_wire_v001.h"
#include "protocol/kja_npc_ENEMY01_v002.h"
#include "protocol/kja_companion_COMP01a_v001.h"
extern void G_AddWeaponModels(gentity_t*);
namespace kja_holster13s1_ja {
static kja_h13::Channel channel;
inline bool sample(kja_h13::Packet& p) {
    return channel.open(false)&&channel.read(p)&&kja_h13::fresh(p,kja::now(),kja::frequency());
}
inline bool busy(const gentity_t* ent) {
    if(!ent||!ent->client)return false;const auto& ps=ent->client->ps;
    const bool blade=ps.weapon==WP_SABER;
    const bool motion=ps.saberMove!=LS_NONE&&ps.saberMove!=LS_READY&&ps.saberMove!=LS_DRAW&&ps.saberMove!=LS_PUTAWAY;
    return ps.saberInFlight||(ps.weaponTime>0&&ps.weaponstate!=WEAPON_RAISING&&ps.weaponstate!=WEAPON_DROPPING&&(!blade||motion));
}
inline bool controlled(const kja_loadout& gear,bool& drawn,bool& blocked) {
    kja_h13::Packet p;if(!sample(p))return false;
    const auto a=kja_h13::find(p,gear.player_id,gear.right.object_id,gear.left.object_id,gear.revision);
    if(!a||!a->controlled)return false;drawn=a->drawn!=0;blocked=a->blocked!=0;return true;
}
inline void blade_animation(gentity_t* ent,bool drawn) {
    auto& ps=ent->client->ps;
    const int anim=ps.dualSabers?(drawn?BOTH_S1_S6:BOTH_S6_S1):
        ps.saber[0].type==SABER_STAFF?(drawn?BOTH_S1_S7:BOTH_S7_S1):
        (drawn?BOTH_STAND1TO2:BOTH_STAND2TO1);
    NPC_SetAnim(ent,SETANIM_TORSO,anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
}
struct NpcState {
    uint32_t actor=0,generation=0,epoch=0,session=0,producer=0;
    int entity=-1,weapon=WP_NONE;bool used=false,drawn=true;
};
static NpcState npcs[MAX_GENTITIES]; // scalar identity per JA entity; no cache exhaustion on re-grants
inline void restore(NpcState& n,gentity_t* ent,usercmd_t* cmd) {
    if(!n.drawn&&n.weapon!=WP_NONE) {
        auto& ps=ent->client->ps;
        if(ps.weapon==WP_NONE){ps.weapon=n.weapon;ent->s.weapon=cmd->weapon=ps.weapon;
            if(ps.weapon!=WP_SABER)G_AddWeaponModels(ent);}
        if(ps.weapon==WP_SABER&&n.weapon==WP_SABER)ps.SaberActivate();
    }n={};
}
inline void companion(gentity_t* ent,usercmd_t* cmd,const kja_npc_grant& grant) {
    if(!ent||!ent->client||!cmd||!kja_companion::ally(grant))return;
    if(ent->s.number<=0||ent->s.number>=MAX_GENTITIES)return;
    auto& n=npcs[ent->s.number];auto& ps=ent->client->ps;
    kja_h13::Packet p;
    const bool valid=sample(p);const auto a=valid?kja_h13::find(p,grant.object_id,grant.right.object_id,grant.left.object_id,grant.loadout_revision):nullptr;
    bool fresh355=false; // POSE355
    if(!a||a->controlled||!grant.generation||!grant.owner_epoch||a->generation!=grant.generation||a->epoch!=grant.owner_epoch) {
        if(n.used&&n.actor==grant.object_id&&n.generation==grant.generation&&n.epoch==grant.owner_epoch)restore(n,ent,cmd);
        else n={};return;
    }
    if(!n.used||n.actor!=grant.object_id||n.generation!=grant.generation||n.epoch!=grant.owner_epoch||n.session!=p.session||n.producer!=p.producer) {
        if(n.used&&n.actor==grant.object_id&&n.generation==grant.generation&&n.epoch==grant.owner_epoch)restore(n,ent,cmd);
        else n={};
        n.used=true;n.actor=grant.object_id;n.generation=grant.generation;n.epoch=grant.owner_epoch;
        n.session=p.session;n.producer=p.producer;n.entity=ent->s.number;n.weapon=ps.weapon;fresh355=true;
    }
    if(a->blocked){restore(n,ent,cmd);return;}
    const bool saber=ps.weapon==WP_SABER||n.weapon==WP_SABER;
    const bool urgent=(ent->enemy&&ent->enemy->health>0)||
        (cmd->buttons&(BUTTON_ATTACK|BUTTON_ALT_ATTACK))!=0||busy(ent);
    const bool drawn=a->drawn!=0||urgent;
    // The sim's equipment is restored from the current grant on each frame.
    // An NPC's transient WP_NONE is never published back as K2 equipment.
    if(ps.weapon!=WP_NONE)n.weapon=ps.weapon;
    if(fresh355&&!drawn){if(!saber)G_RemoveWeaponModels(ent);n.drawn=false;} // POSE355: already away, nothing to play
    if(!drawn) {
        cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
        if(ps.SaberActive()) {ps.saber[0].Deactivate();if(ps.dualSabers)ps.saber[1].Deactivate();}
        if(n.drawn) {
            if(saber)blade_animation(ent,false);
            else {G_RemoveWeaponModels(ent);NPC_SetAnim(ent,SETANIM_TORSO,TORSO_DROPWEAP1,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);}
            ps.weaponChargeTime=0;ent->client->fireDelay=0;
        }
        if(!saber)ps.weapon=ent->s.weapon=cmd->weapon=WP_NONE;
    } else {
        if(ps.weapon==WP_NONE)ps.weapon=n.weapon;
        ent->s.weapon=cmd->weapon=ps.weapon;
        if(!n.drawn) {
            // Ready on this same command. An attack keeps its own torso motion and timing.
            if(saber) {
                ps.SaberActivate();
                if(!urgent)blade_animation(ent,true);
            } else {
                G_AddWeaponModels(ent);
                if(!urgent)NPC_SetAnim(ent,SETANIM_TORSO,TORSO_RAISEWEAP1,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
            }
        }
    }
    n.drawn=drawn;
}
}

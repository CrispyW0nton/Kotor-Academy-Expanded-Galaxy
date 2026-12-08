//  GPL-2.0-only, like OpenJK. One acknowledged request, one native kata evaluation.
#pragma once
#include "kja_mapping.h"
#include "kja_throw_THROWNATIVE_v001.h"
#include "kja_equipment_v001.h"
#include <cstdio>
#include <cmath>
namespace kja_specialrc_ja {
struct Request {
    uint32_t seq=0,player=0,area=0,revision=0,target=0,right=0,left=0;
    unsigned long long issued=0;
    float dist=-1.f;bool pending=false,armed=false,done=false;
    char module[32]{};
};
inline Request request;
inline const char* move_name(int move){
    switch(move){
    case LS_DUAL_SPIN_PROTECT:return "LS_DUAL_SPIN_PROTECT";
    case LS_STAFF_SOULCAL:return "LS_STAFF_SOULCAL";
    case LS_A1_SPECIAL:return "LS_A1_SPECIAL";
    case LS_A2_SPECIAL:return "LS_A2_SPECIAL";
    case LS_A3_SPECIAL:return "LS_A3_SPECIAL";
    default:return "saber_definition_override";
    }
}
inline void finish(bool started,int move,const char* reason){
    if(request.done)return;
    gi.Printf("SPECIALRC01 rmb v002 dist=%.3f target=%08x nearest=%08x decision=%s move=%s reason=%s seq=%u move_id=%d\n",
        double(request.dist),request.target,request.target,started?"special":"refused",started?move_name(move):"none",
        reason,request.seq,move);
    request.pending=false;request.armed=false;request.done=true;
}
inline bool receive(const kja_k2_block& in){
    if(in.command!=KJA_CMD_EXEC||strncmp(in.command_text,"SPECIALRC01 ",12))return false;
    if(request.seq==in.command_seq)return true; // duplicate read before publication
    request={};request.seq=in.command_seq;request.pending=true;
    char text[129]{};memcpy(text,in.command_text,128);char extra=0;
    if(sscanf(text,"SPECIALRC01 %x %x %u %x %f %x %x %llu %c",&request.player,&request.area,&request.revision,
        &request.target,&request.dist,&request.right,&request.left,&request.issued,&extra)!=8||!std::isfinite(request.dist)||request.dist<0){
        finish(false,LS_NONE,"invalid_request");return true;
    }
    memcpy(request.module,in.module_name,sizeof(request.module));
    return true;
}
inline void prepare(gentity_t* ent,const kja_k2_block& in,usercmd_t* cmd,bool eligible){
    if(!request.pending)return;
    kja_loadout equipment{};kja_get_loadout(&in,&equipment);
    const char* why=nullptr;
    const uint64_t clock=kja::now();
    if(!request.issued||request.issued>clock||clock-request.issued>kja::frequency()*KJA_STALE_MS/1000)why="stale_request";
    else if(in.command_seq!=request.seq||!eligible||!cmd||!ent||!ent->client||ent->health<=0||!kja::fresh(in)||!kja::live(in)
       ||in.combat_mode!=KJA_COMBAT_ACTION)why="context_changed";
    else if(!kja_valid_loadout(&equipment)||equipment.player_id!=request.player||equipment.revision!=request.revision
       ||equipment.right.object_id!=request.right||equipment.left.object_id!=request.left
       ||memcmp(request.module,in.module_name,sizeof(request.module)))why="identity_changed";
    else if(ent->client->ps.weapon!=WP_SABER||!ent->client->ps.SaberActive())why="saber_not_drawn";
    else {const auto t=kja_get_throw(&in);if(kja_throw_busy(&t)||(t.flags&KJA_THROW_FORCE_CAST))why="native_cast_busy";}
    if(why){finish(false,LS_NONE,why);return;}
    cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_FORCE_FOCUS);
    request.armed=true; // consumed synchronously by this ClientThink's native Pmove
}
inline void publish(uint32_t& ack,uint32_t current_seq){
    // Publication follows simulation. No weapon pass means refusal, never a delayed retry.
    if(request.pending&&request.armed)finish(false,LS_NONE,"pmove_not_eligible");
    if(request.done){if(current_seq==request.seq)ack=request.seq;request.done=false;}
}
inline const char* refused_reason(const playerState_t& ps,const usercmd_t& cmd){
    if(ps.groundEntityNum==ENTITYNUM_NONE)return "airborne";
    if(ps.saberInFlight)return "saber_in_flight";
    if(ps.saberEventFlags&SEF_INWATER)return "saber_in_water";
    if(ps.weaponTime>0)return "weapon_cooldown";
    if(ps.forcePower<SABER_ALT_ATTACK_POWER)return "force_or_native_gate";
    if(cmd.rightmove||cmd.forwardmove<0||cmd.upmove>0)return "movement_gate";
    return "native_move_or_state_gate";
}
// Created at the real PM_WeaponLightsaber entry. No fake PM globals, state reset or direct move start.
struct WeaponAttempt {
    pmove_t* p;bool active=false,started=false;int before=LS_NONE;
    explicit WeaponAttempt(pmove_t* value):p(value){
        active=request.pending&&request.armed&&p&&p->gent&&p->gent->s.number==0;
        if(active){before=p->ps->saberMove;p->cmd.buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_FORCE_FOCUS);}
    }
    void chord(){if(active&&!(p->ps->saberEventFlags&SEF_INWATER))
        p->cmd.buttons|=BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_FORCE_FOCUS;}
    void accepted(){if(active)started=p->ps->saberMove!=before&&p->ps->weaponstate==WEAPON_FIRING&&p->ps->weaponTime>0;}
    ~WeaponAttempt(){if(!active)return;
        p->cmd.buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_FORCE_FOCUS);
        finish(started,p->ps->saberMove,started?"native_kata":refused_reason(*p->ps,p->cmd));
    }
};
}

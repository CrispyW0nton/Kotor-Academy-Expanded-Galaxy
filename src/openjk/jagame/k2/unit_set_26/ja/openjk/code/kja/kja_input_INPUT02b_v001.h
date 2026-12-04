// GPL-2.0-only, like OpenJK. No K2 native calls here.
#pragma once
#include "kja_input_win_INPUT02b_v001.h"
#include "kja_input_core_INPUT02b_v001.h"
#include "kja_party_PARTY01_v001.h"
#include "kja_actor_equipment_COMP01c_v001.h"
#include "kungfu01_policy_v001.h"
extern qboolean G_StandardHumanoid(gentity_t*);
extern void G_AddWeaponModels(gentity_t*);
extern void NPC_SetAnim(gentity_t*,int,int,int,int blend=SETANIM_BLEND_DEFAULT);
#include "kja_holster13s1_v001.h"
#include "drawsnd01_policy_v001.h"
namespace kja_input_ja02 {
static kja_input02::Channel channel;
static kja_party01::Drawn state;
static kja_party01::Diagnostic diagnostic;
static bool prior=false,applied=false;static uint32_t right=0,left=0,player=0;
static bool seeded_peer=false;
static bool log_valid=false,log_drawn=false,saber_waiting=false;static kja_loadout log_equipment{};
inline void close(){channel.close();state={};applied=false;diagnostic={};seeded_peer=false;log_valid=false;saber_waiting=false;}
inline void apply(gentity_t* ent,const kja_k2_block& in,usercmd_t* cmd,bool live){
    if(!ent||!ent->client||!kja_actor_equipment::player_entity(ent->s.number))return;
    kja_loadout e{};kja_get_loadout(&in,&e);
    if(!kja::fresh(in)){channel.close();state.toggle.step(false,false);saber_waiting=false;return;}
    if(!kja_valid_loadout(&e)){
        // Retire the previous actor immediately even while equipment is unreadable.
        // No capability means the bridge masks attacks, but never mistakes this for a stale old actor.
        if(cmd)cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
        state.memory.put(state.player,state.drawn);state.initialized=false;saber_waiting=false;
        state.toggle.step(false,false);applied=false;
        if(channel.open(true,GetTickCount64())){
            kja_input_state s{};s.magic=KJA_INPUT_MAGIC;s.version=KJA_INPUT_VERSION;s.bytes=sizeof(s);s.qpc=kja::now();
            s.player_id=e.player_id;s.equipment_revision=e.revision;
            s.signature=uint32_t(strtoul(gi.cvar("kja_input_signature","0",0)->string,nullptr,10));channel.write(s);
        }
        if(diagnostic.due(e.player_id,"invalid_loadout",GetTickCount64()))
            gi.Printf("PARTY01 switch from=%08x to=%08x drawn=%d valid=0 reason=invalid_loadout flags=%x rev=%u\n",
                diagnostic.from,e.player_id,state.drawn,e.flags,e.revision);
        return;
    }
    playerState_t& ps=ent->client->ps;
    const bool action_live=live&&in.combat_mode==KJA_COMBAT_ACTION;
    if(!action_live)applied=false; // native ownership can rebuild the hand model before JA resumes
    const bool equipment_changed=!applied||player!=e.player_id||right!=e.right.object_id||left!=e.left.object_id;
    const unsigned cls=e.right.weapon_class?e.right.weapon_class:e.left.weapon_class;
    const bool saber=cls>=KJA_W_SABER&&cls<=KJA_W_SHORT;
    const bool has_seed=kja_party01::seed(e)>=0;
    if(seeded_peer&&!has_seed){state={};applied=false;saber_waiting=false;} // bridge loading/world reset, even for same actor ID
    seeded_peer=has_seed;
    const bool switched=state.equipment(e.player_id,e.right.object_id,e.left.object_id,
        kja_party01::seed(e),(in.flags&KJA_K2_IN_COMBAT)!=0);
    if(switched){channel.next_open=0;saber_waiting=false;}
    bool key=false,eligible=false,busy=false;
    const bool bridge_owns=(in.flags&kja_party01::sheath_valid)!=0;
    bool h13drawn=false,h13blocked=false;
    const bool h13override=bridge_owns||kja_holster13s1_ja::controlled(e,h13drawn,h13blocked);
    if(h13override){
        state.drawn=bridge_owns?(in.flags&kja_party01::sheath_drawn)!=0:
            h13drawn||(!h13blocked&&kja_holster13s1_ja::busy(ent));
        state.memory.put(e.player_id,state.drawn);
    }
    if(cmd){
        const int dik=gi.cvar("kja_saber_dik","2",0)->integer;
        key=dik>0&&dik<256&&(in.keys_down[dik>>5]&(1u<<(dik&31)))!=0;
        eligible=live&&in.combat_mode==KJA_COMBAT_ACTION&&ent->health>0;
        const auto native_cast=kja_get_throw(&in);
        busy=ps.saberInFlight||kja_throw_busy(&native_cast);
        if(h13override)state.toggle.step(key,false);
        else state.step(key,eligible,busy,(in.flags&kja_party01::draw_request)!=0);
    }
    const char* why=busy?"busy":!live?"context":"ok";
    diagnostic.pending|=prior!=state.drawn;
    if(diagnostic.due(e.player_id,why,GetTickCount64()))
        gi.Printf("PARTY01 switch from=%08x to=%08x drawn=%d valid=1 reason=%s rev=%u key=%d request=%d cmd=%d live=%d\n",
            diagnostic.from,e.player_id,state.drawn,why,e.revision,key,(in.flags&kja_party01::draw_request)!=0,cmd!=nullptr,live);
    const bool changed=equipment_changed||prior!=state.drawn;
    const bool wait_saber=saber&&(in.flags&kja_party01::flourish_saber_wait)!=0;
    if(action_live){
        const bool empty=kja_kungfu01::bareHands(e.right.object_id,e.left.object_id,
            e.right.weapon_class,e.left.weapon_class,KJA_ITEM_NONE);
        const bool in_fight=(in.flags&KJA_K2_IN_COMBAT)!=0;
        const bool bare=ent->s.number==0&&G_StandardHumanoid(ent)&&kja_kungfu01::bareInput(
            gi.cvar("kja_kungfu01","1",CVAR_ARCHIVE)->integer!=0,true,empty,state.drawn,in_fight);
        if(!state.drawn&&!bare){
            if(cmd)cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
            if(ps.SaberActive()){
                if(changed&&ps.weapon==WP_SABER&&kja_drawsnd01::peer_retraction(ps))G_SoundOnEnt(ent,CHAN_WEAPON,"sound/weapons/saber/saberoffquick.wav");
                ps.saber[0].Deactivate();if(ps.dualSabers)ps.saber[1].Deactivate();
            }
            if(changed){
                ps.saberMove=ps.saberBounceMove=LS_READY;ps.saberBlocked=BLOCKED_NONE;
                ps.weaponstate=WEAPON_IDLE;ps.weaponTime=0;ps.weaponChargeTime=0;ent->client->fireDelay=0;
                const bool put_away=prior&&player==e.player_id; // POSE355: a resume with a holstered weapon plays nothing
                if(!saber){G_RemoveWeaponModels(ent);if(put_away)NPC_SetAnim(ent,SETANIM_TORSO,TORSO_DROPWEAP1,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);}
                else if(h13override&&put_away)kja_holster13s1_ja::blade_animation(ent,false);
            }
            if(!saber){
                // PM_Weapon's WP_NONE return prevents firing and leaves a lowered torso.
                // EQUIP01 restores the authorized weapon first on every call; we override only while holstered.
                ps.weapon=WP_NONE;ent->s.weapon=WP_NONE;cg.weaponSelect=WP_NONE;if(cmd)cmd->weapon=WP_NONE;
                if(ps.torsoAnimTimer<=0)NPC_SetAnim(ent,SETANIM_TORSO,BOTH_STAND1,SETANIM_FLAG_NORMAL);
            }
        }else{
            if(ps.weapon==WP_SABER&&!wait_saber&&(changed||saber_waiting||!ps.SaberActive()))ps.SaberActivate();
            if((changed||saber_waiting)&&saber&&h13override&&!wait_saber)kja_holster13s1_ja::blade_animation(ent,true);
            if(changed&&!saber){G_AddWeaponModels(ent);NPC_SetAnim(ent,SETANIM_TORSO,TORSO_RAISEWEAP1,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
                ps.weaponstate=WEAPON_RAISING;ps.weaponTime=ps.torsoAnimTimer;}
        }
    }
    if(!log_valid||log_drawn!=state.drawn||kja_actor_equipment::equipment_changed(e,log_equipment)){
        gi.Printf("KJA INPUT02 weapon drawn=%d class=%u player=%08x\n",state.drawn,cls,e.player_id);
        log_valid=true;log_drawn=state.drawn;log_equipment=e;
    }
    if(action_live){
        saber_waiting=state.drawn&&wait_saber;
        prior=state.drawn;applied=true;player=e.player_id;right=e.right.object_id;left=e.left.object_id;
    }
    if(channel.open(true,GetTickCount64())){
        kja_input_state s{};s.magic=KJA_INPUT_MAGIC;s.version=KJA_INPUT_VERSION;s.bytes=sizeof(s);s.qpc=kja::now();
        s.capabilities=KJA_INPUT_DRAWN_CAP|(h13override&&kja_holster13s1_ja::busy(ent)?kja_h13::input_busy:0u);s.drawn=state.drawn;s.weapon_class=cls;s.player_id=e.player_id;s.equipment_revision=e.revision;
        s.signature=uint32_t(strtoul(gi.cvar("kja_input_signature","0",0)->string,nullptr,10));channel.write(s);
    }
}
}

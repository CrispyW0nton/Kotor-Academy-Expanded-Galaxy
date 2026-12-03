// DOORBASH01 v001 game side (Claude 2026-10-06, round 15). GPL-2.0-only. Include in kja_game.cpp AFTER
// kja_module_game_DOOR08_v001.h (it reads kja_module_game_rt::objects, the DOOR08/MOD01b door and placeable binding).
//
// JA reports, never decides: while JA owns the player in Action mode and a K2 MELEE weapon (KJA_W_MELEE / _MELEE_STAFF,
// e.g. the plasma torch, which JA wields as the "kja_vibro" saber) is drawn and swinging, each active blade is traced
// (base->tip and the tip sweep, 2-unit box, CONTENTS_SOLID). The first DOOR08/MOD01b-bound door or placeable it touches
// (brush entity kja_d<N> / kja_p<N> with a bound K2 id, i.e. currently solid) is written ONCE PER SWING to the DOORBASH01
// ring (protocol/kja_doorbash_DOORBASH01_v001.h). K2 decides whether its own Bash is offered and what it does; DOOR08 then
// mirrors the K2 door state (open/destroyed -> passable) as before. Sabers (Use Lightsaber stays a wheel entry), ranged
// weapons, fists and the unqualified BATON01 class never report. No JA damage, effect or door state change happens here.
// cvar kja_doorbash (default 1; 0 = off). Log: "DOORBASH01 contact ..." (first 64, then every 16th).
#pragma once
#include "../../../../protocol/kja_doorbash_DOORBASH01_v001.h"
#include <cstdlib>
#include <cstring>
extern qboolean PM_SaberInAttack(int move);
extern qboolean PM_SaberInSpecialAttack(int anim);
namespace kja_doorbash_game {
static kja_doorbash_wire::Channel channel;
static kja_doorbash_wire::Swing swing;
static uint32_t producer=0,written=0,openLogged=0;
// targetname kja_d<N> / kja_p<N> -> the DOOR08 object with a bound K2 id (nullptr when unbound or not a module object).
static const kja_module_game_rt::Object* object_of(const gentity_t* e){
    if(!e||!e->inuse||!e->targetname||strncmp(e->targetname,"kja_",4))return nullptr;
    const char k=e->targetname[4];if(k!='d'&&k!='p')return nullptr;
    const char* digits=e->targetname+5;if(*digits<'0'||*digits>'9')return nullptr;
    char* end=nullptr;const unsigned long index=strtoul(digits,&end,10);if(!end||*end)return nullptr;
    for(const auto& o:kja_module_game_rt::objects)if(o.kind==k&&o.index==index)return o.bound?&o:nullptr;
    return nullptr;
}
static bool hit(const vec3_t a,const vec3_t b,int self,trace_t& tr){
    static const vec3_t mins={-2,-2,-2},maxs={2,2,2};
    gi.trace(&tr,a,mins,maxs,b,self,CONTENTS_SOLID,G2_NOCOLLIDE,0);
    return (tr.fraction<1.f||tr.startsolid)&&tr.entityNum>0&&tr.entityNum<ENTITYNUM_WORLD;
}
// Once per rendered frame (KJA_PublishView). owns = JA drives the player in Action mode (live, not frozen/following).
static void frame(gentity_t* ent,const kja_k2_block& input,bool owns,float scale){
    if(!ent||!ent->client||scale<=0)return;
    static cvar_t* enabled=gi.cvar("kja_doorbash","1",0);
    if(!enabled||!enabled->integer){swing=kja_doorbash_wire::Swing{};return;}
    playerState_t& ps=ent->client->ps;
    kja_loadout load{};kja_get_loadout(&input,&load);
    const bool valid=kja::fresh(input)&&kja_valid_loadout(&load);
    const bool attacking=owns&&valid&&ps.weapon==WP_SABER&&ps.SaberActive()
        &&(PM_SaberInAttack(ps.saberMove)||PM_SaberInSpecialAttack(ps.torsoAnim));
    swing.step(attacking,ps.saberMove);
    if(!swing.may_report())return;
    // Saber 0 carries the right hand (the left when the right is empty, as KJA_EquipmentApply), saber 1 the left in dual.
    const kja_equipped_weapon& first=load.right.weapon_class==KJA_W_NONE?load.left:load.right;
    for(int s=0;s<(ps.dualSabers?2:1);++s){
        const kja_equipped_weapon& w=s?load.left:first;
        if(!kja_doorbash_wire::melee_class(w.weapon_class))continue;
        for(int b=0;b<ps.saber[s].numBlades;++b){
            const auto& blade=ps.saber[s].blade[b];
            if(!blade.active&&blade.length==0)continue; // the WP_SabersDamageTrace rule
            vec3_t tip,tipOld;VectorMA(blade.muzzlePoint,blade.length,blade.muzzleDir,tip);
            VectorMA(blade.muzzlePointOld,blade.length,blade.muzzleDirOld,tipOld);
            trace_t tr;
            if(!hit(blade.muzzlePoint,tip,ent->s.number,tr)&&!hit(tipOld,tip,ent->s.number,tr))continue;
            const auto* o=object_of(&g_entities[tr.entityNum]);if(!o)continue;
            swing.mark(); // one contact per swing, even when the write fails
            if(!channel.open(true,GetTickCount64())){if(!openLogged++)gi.Printf("DOORBASH01 mapping unavailable: contact dropped\n");return;}
            if(!producer)producer=uint32_t(GetCurrentProcessId())^uint32_t(kja_doorbash_wire::qpc_now())|1u;
            kja_doorbash_contact c{};c.swing=swing.token;c.object_id=o->bound;
            c.kind=o->kind=='d'?KJA_DOORBASH_DOOR:KJA_DOORBASH_PLACEABLE;c.index=o->index;c.epoch=kja_module_game_rt::boundEpoch;
            c.player_id=load.player_id;c.item_id=w.object_id;c.weapon_class=w.weapon_class;c.hand=uint32_t(s);
            c.qpc=kja_doorbash_wire::qpc_now();c.point={tr.endpos[0]/scale,tr.endpos[1]/scale,tr.endpos[2]/scale};
            const bool pushed=channel.push(producer,c);++written;
            if(written<=64||written%16==0)
                gi.Printf("DOORBASH01 contact swing=%u obj=%08x kind=%c index=%u weapon=%u item=%08x hand=%d blade=%d move=%d seq=%u pushed=%d\n",
                    swing.token,o->bound,o->kind,o->index,w.weapon_class,w.object_id,s,b,ps.saberMove,
                    pushed?channel.data->ja.head:0u,int(pushed));
            return;
        }
    }
}
}

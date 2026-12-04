// SABERUNLOCK01 v001 game side (Claude 2026-10-06, round 15). GPL-2.0-only. Include in kja_game.cpp AFTER
// kja_doorbash_DOORBASH01_v001.h (it reuses kja_doorbash_game::object_of / hit, the DOOR08/MOD01b binding lookup and the
// blade trace) and kja_module_game_DOOR08_v001.h.
//
// Director (2026-10-06 ~17:40): the lightsaber's own "Use lightsaber" melts a locked door's controls, with its animation.
// JA reports, never decides: while JA owns the player in Action mode and a LIT K2 lightsaber (KJA_W_SABER/_STAFF/_SHORT) is
// swinging, each lit blade is traced base->tip and the tip sweep (DOORBASH01's trace). The first DOOR08/MOD01b-bound door
// or placeable it touches is written ONCE PER SWING to the SABERUNLOCK01 mapping (protocol/kja_saberunlock_SABERUNLOCK01_v001.h,
// DOORBASH01 record ABI, flags = KJA_SABERUNLOCK_LIT). K2 decides whether its own Use Lightsaber is listed and runs it;
// DOOR08 then mirrors the opened door as passable. Melee/ranged/fists never report here (DOORBASH01 owns melee), an unlit
// blade never reports, creatures are never module objects. No JA damage, effect or door change happens here.
// cvar kja_saberunlock (default 1; 0 = off). Log: "SABERUNLOCK01 contact ..." (first 64, then every 16th).
#pragma once
#include "../../../../protocol/kja_saberunlock_SABERUNLOCK01_v001.h"
namespace kja_saberunlock_game {
static kja_saberunlock_wire::Channel channel;
static kja_doorbash_wire::Swing swing;
static uint32_t producer=0,written=0,openLogged=0;
// Once per rendered frame (KJA_PublishView), right after kja_doorbash_game::frame. owns = JA drives the player in Action mode.
static void frame(gentity_t* ent,const kja_k2_block& input,bool owns,float scale){
    if(!ent||!ent->client||scale<=0)return;
    static cvar_t* enabled=gi.cvar("kja_saberunlock","1",0);
    if(!enabled||!enabled->integer){swing=kja_doorbash_wire::Swing{};return;}
    playerState_t& ps=ent->client->ps;
    kja_loadout load{};kja_get_loadout(&input,&load);
    const bool valid=kja::fresh(input)&&kja_valid_loadout(&load);
    const bool attacking=owns&&valid&&ps.weapon==WP_SABER&&ps.SaberActive()
        &&(PM_SaberInAttack(ps.saberMove)||PM_SaberInSpecialAttack(ps.torsoAnim));
    swing.step(attacking,ps.saberMove);
    if(!swing.may_report())return;
    const kja_equipped_weapon& first=load.right.weapon_class==KJA_W_NONE?load.left:load.right;
    for(int s=0;s<(ps.dualSabers?2:1);++s){
        const kja_equipped_weapon& w=s?load.left:first;
        if(!kja_saberunlock_wire::saber_class(w.weapon_class))continue;
        for(int b=0;b<ps.saber[s].numBlades;++b){
            const auto& blade=ps.saber[s].blade[b];
            if(!blade.active||blade.length<=0)continue; // lit blades only
            vec3_t tip,tipOld;VectorMA(blade.muzzlePoint,blade.length,blade.muzzleDir,tip);
            VectorMA(blade.muzzlePointOld,blade.length,blade.muzzleDirOld,tipOld);
            trace_t tr;
            if(!kja_doorbash_game::hit(blade.muzzlePoint,tip,ent->s.number,tr)&&!kja_doorbash_game::hit(tipOld,tip,ent->s.number,tr))continue;
            const auto* o=kja_doorbash_game::object_of(&g_entities[tr.entityNum]);if(!o)continue;
            swing.mark(); // one contact per swing, even when the write fails
            if(!channel.open(true,GetTickCount64())){if(!openLogged++)gi.Printf("SABERUNLOCK01 mapping unavailable: contact dropped\n");return;}
            if(!producer)producer=uint32_t(GetCurrentProcessId())^uint32_t(kja_doorbash_wire::qpc_now())|1u;
            kja_doorbash_contact c{};c.swing=swing.token;c.object_id=o->bound;
            c.kind=o->kind=='d'?KJA_DOORBASH_DOOR:KJA_DOORBASH_PLACEABLE;c.index=o->index;c.epoch=kja_module_game_rt::boundEpoch;
            c.player_id=load.player_id;c.item_id=w.object_id;c.weapon_class=w.weapon_class;c.hand=uint32_t(s);
            c.qpc=kja_doorbash_wire::qpc_now();c.point={tr.endpos[0]/scale,tr.endpos[1]/scale,tr.endpos[2]/scale};
            c.flags=KJA_SABERUNLOCK_LIT;
            const bool pushed=channel.push(producer,c);++written;
            if(written<=64||written%16==0)
                gi.Printf("SABERUNLOCK01 contact swing=%u obj=%08x kind=%c index=%u weapon=%u item=%08x hand=%d blade=%d move=%d seq=%u pushed=%d\n",
                    swing.token,o->bound,o->kind,o->index,w.weapon_class,w.object_id,s,b,ps.saberMove,
                    pushed?channel.data->ja.head:0u,int(pushed));
            return;
        }
    }
}
}

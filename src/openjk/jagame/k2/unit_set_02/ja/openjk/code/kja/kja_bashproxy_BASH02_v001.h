// BASH02 v001 r1 game side (Claude 2026-10-06, review fixes 1/2/6; director: "make the bashing door logic also work for locked containers too.
// Anything you can bash in game"). GPL-2.0-only. Include in kja_game.cpp AFTER kja_doorbash_DOORBASH01_v001.h and call
// kja_bashproxy_game::frame right AFTER kja_doorbash_game::frame with the same arguments.
//
// DOORBASH01 reports a drawn melee swing only when the blade trace meets a DOOR08/MOD01b-bound BRUSH (doors, solid-PWK
// placeables). Small bashable placeables (locked footlockers, containers, crates) usually have no JA collision at all. The K2
// bridge publishes an oriented hit proxy box for every door/placeable within 6 m whose native menu currently offers Bash
// (protocol/kja_bashproxy_BASH02_v001.h). This adds those boxes to the same swing test:
//  - the SAME swing tracker (kja_doorbash_game::swing): DOORBASH01's frame has already stepped it this frame with the same
//    inputs (Swing::step is idempotent for equal inputs), so may_report() already means "JA owns the player in Action mode,
//    a saber-slot weapon is drawn and in an attack move, and nothing was reported for this swing yet"; one contact per swing;
//  - the same weapons: only K2 melee classes (KJA_W_MELEE / _MELEE_STAFF); sabers, guns, fists and BATON01 class 13 never;
//  - the same segments (blade base->tip, then the tip sweep), each tested against every fresh valid proxy (slab test, the
//    2-unit trace box as inflation); the nearest entry that JA can SEE from the hand wins: JA's own trace from the blade's
//    muzzle (the hand) to the entry point, MASK_SOLID|CONTENTS_BODY, must be clear (no wall, door brush, floor or
//    creature in between). Review r1: the hand -> entry trace replaces the v001 per-segment trace, because JKA blades are not
//    clipped by the world, so a tip sweep that lies wholly behind a thin wall saw no geometry along itself (fix 1); bodies
//    in the trace hide a box behind an enemy (fix 2, JA half; the K2 half publishes only the selected target in combat);
//  - only while JA's map is bound to the K2 module (kja_module_game_rt::boundEpoch != 0): JA geometry must be K2's (r1 fix 6);
//  - the hit goes to the UNCHANGED DOORBASH01 contact ring with flags = KJA_DOORBASH_FLAG_PROXY and index = proxy slot; the
//    K2 bridge then runs K2's own Bash for that id exactly as for a door (or refuses it with K2's reason).
// Creatures are never published by K2 and never tested here. JA changes nothing in the world.
// cvar kja_bashproxy (default 1; 0 = off; kja_doorbash 0 also turns it off). Log: "BASH02 contact ..." (first 64, then every 16th).
#pragma once
#include "../../../../protocol/kja_bashproxy_BASH02_v001.h"
namespace kja_bashproxy_game {
static kja_bashproxy_wire::Channel channel;
static uint32_t written=0,staleLogged=0,lastGeneration=0,seen=0;
struct Hit {float t=2.f;unsigned slot=0;};
// Every proxy entry along a->b (JA units), nearest first (slot breaks ties); returns how many.
static unsigned entries(const kja_bashproxy_k2& b,const vec3_t a,const vec3_t e,float scale,Hit (&out)[KJA_BASHPROXY_MAX]){
    unsigned n=0;const float A[3]={a[0]/scale,a[1]/scale,a[2]/scale},B[3]={e[0]/scale,e[1]/scale,e[2]/scale};
    for(unsigned i=0;i<b.count&&i<KJA_BASHPROXY_MAX;++i){const kja_bashproxy& p=b.proxies[i];
        if(!kja_bashproxy_wire::valid(p))continue;
        const float t=kja_bashproxy_wire::segment_entry(p,A,B,2.f/scale);
        if(!(t>=0.f&&t<=1.f))continue;
        unsigned j=n++;while(j&&out[j-1].t>t){out[j]=out[j-1];--j;} // insertion sort (<= 16)
        out[j].t=t;out[j].slot=i;}
    return n;
}
static uint32_t occluded=0;
// JA's own solid geometry and bodies from the hand to the entry point: fraction of the first stop (0 when it starts in solid).
static float clear(const vec3_t hand,const vec3_t at,int self){
    static const vec3_t mins={-2,-2,-2},maxs={2,2,2};trace_t tr;
    gi.trace(&tr,hand,mins,maxs,at,self,MASK_SOLID|CONTENTS_BODY,G2_NOCOLLIDE,0); // solid + terrain + bodies (not playerclip: walkmesh curtains)
    return tr.startsolid||tr.allsolid?0.f:tr.fraction;
}
// Once per rendered frame (KJA_PublishView), right after kja_doorbash_game::frame (same arguments).
static void frame(gentity_t* ent,const kja_k2_block& input,bool owns,float scale){
    if(!ent||!ent->client||scale<=0||!owns)return;
    static cvar_t* enabled=gi.cvar("kja_bashproxy","1",0);
    static cvar_t* doorbash=gi.cvar("kja_doorbash","1",0);
    if(!enabled||!enabled->integer||!doorbash||!doorbash->integer)return;
    auto& swing=kja_doorbash_game::swing;
    if(!swing.may_report())return; // not in a drawn attack, or this swing already reported (DOORBASH01 brush or a proxy)
    if(!kja_module_game_rt::boundEpoch)return; // r1 fix 6: JA's map is not (yet) the bound K2 module: its geometry is not K2's
    if(!channel.open(false,GetTickCount64()))return;
    kja_bashproxy_k2 b;if(!channel.read(b)||!b.count||b.count>KJA_BASHPROXY_MAX)return;
    const uint64_t now=kja_doorbash_wire::qpc_now(),freq=kja_doorbash_wire::qpc_freq();
    if(now<b.qpc||(now-b.qpc)*1000/(freq?freq:1)>KJA_BASHPROXY_STALE_MS){
        if(!staleLogged++)gi.Printf("BASH02 proxies stale (K2 heartbeat older than %u ms): ignored\n",KJA_BASHPROXY_STALE_MS);return;}
    if(b.generation!=lastGeneration){lastGeneration=b.generation;
        if(++seen<=32)gi.Printf("BASH02 proxies gen=%u n=%u area=%08x\n",b.generation,b.count,b.area_id);}
    playerState_t& ps=ent->client->ps;
    kja_loadout load{};kja_get_loadout(&input,&load);
    if(!kja::fresh(input)||!kja_valid_loadout(&load))return; // the player id is checked by the bridge gate (DOORBASH01)
    // Saber 0 carries the right hand (the left when the right is empty, as KJA_EquipmentApply), saber 1 the left in dual.
    const kja_equipped_weapon& first=load.right.weapon_class==KJA_W_NONE?load.left:load.right;
    for(int s=0;s<(ps.dualSabers?2:1);++s){
        const kja_equipped_weapon& w=s?load.left:first;
        if(!kja_doorbash_wire::melee_class(w.weapon_class))continue;
        for(int bl=0;bl<ps.saber[s].numBlades;++bl){
            const auto& blade=ps.saber[s].blade[bl];
            if(!blade.active&&blade.length==0)continue; // the WP_SabersDamageTrace rule
            vec3_t tip,tipOld;VectorMA(blade.muzzlePoint,blade.length,blade.muzzleDir,tip);
            VectorMA(blade.muzzlePointOld,blade.length,blade.muzzleDirOld,tipOld);
            const float* seg[2][2]={{blade.muzzlePoint,tip},{tipOld,tip}};
            for(int k=0;k<2;++k){
                // Every proxy this segment enters, nearest first; the first one the hand can see wins (r1 fixes 1/2).
                Hit hits[KJA_BASHPROXY_MAX];const unsigned n=entries(b,seg[k][0],seg[k][1],scale,hits);
                Hit h;float vis=0.f;vec3_t at{};
                for(unsigned j=0;j<n;++j){
                    for(int i=0;i<3;++i)at[i]=seg[k][0][i]+(seg[k][1][i]-seg[k][0][i])*hits[j].t;
                    vis=clear(blade.muzzlePoint,at,ent->s.number);
                    if(vis>=1.f-1e-4f){h=hits[j];break;} // nothing between the hand and the entry point
                    if(occluded++<32||occluded%64==0)
                        gi.Printf("BASH02 occluded obj=%08x slot=%u t=%.3f clear=%.3f seg=%s (wall, door, floor or body between hand and box)\n",
                            b.proxies[hits[j].slot].object_id,hits[j].slot,double(hits[j].t),double(vis),k?"sweep":"blade");
                }
                if(h.t>1.f)continue;
                const kja_bashproxy& p=b.proxies[h.slot];
                swing.mark(); // one contact per swing, even when the write fails
                auto& db=kja_doorbash_game::channel;
                if(!db.open(true,GetTickCount64())){if(!kja_doorbash_game::openLogged++)gi.Printf("DOORBASH01 mapping unavailable: contact dropped\n");return;}
                if(!kja_doorbash_game::producer)
                    kja_doorbash_game::producer=uint32_t(GetCurrentProcessId())^uint32_t(kja_doorbash_wire::qpc_now())|1u;
                kja_doorbash_contact c{};c.swing=swing.token;c.object_id=p.object_id;c.kind=p.kind;c.index=h.slot;
                c.epoch=kja_module_game_rt::boundEpoch;c.player_id=load.player_id;c.item_id=w.object_id;c.weapon_class=w.weapon_class;
                c.hand=uint32_t(s);c.qpc=kja_doorbash_wire::qpc_now();c.point={at[0]/scale,at[1]/scale,at[2]/scale};
                c.flags=KJA_DOORBASH_FLAG_PROXY;
                const bool pushed=db.push(kja_doorbash_game::producer,c);++written;++kja_doorbash_game::written;
                if(written<=64||written%16==0)
                    gi.Printf("BASH02 contact swing=%u obj=%08x kind=%c slot=%u src=%s t=%.3f clear=%.3f weapon=%u item=%08x hand=%d blade=%d seg=%s move=%d gen=%u seq=%u pushed=%d\n",
                        swing.token,p.object_id,p.kind==KJA_DOORBASH_DOOR?'d':'p',h.slot,p.source==KJA_BASHPROXY_MODEL?"model":"fallback",
                        double(h.t),double(vis),w.weapon_class,w.object_id,s,bl,k?"sweep":"blade",ps.saberMove,b.generation,
                        pushed?db.data->ja.head:0u,int(pushed));
                return;
            }
        }
    }
}
}

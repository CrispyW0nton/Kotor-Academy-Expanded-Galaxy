#include "kja_npcmodes_game_NPCMODES01_v001.h"
// IT01: native WP_THERMAL launch, gravity, collision, bounce and fuse. GPL-2.0-only.
#include "kja_items_IT01_v001.h"
#include "kja_mapping.h"
#include "../game/g_local.h"
#include "../game/b_local.h"
#include "../game/w_local.h"
extern gentity_t* WP_DropThermal(gentity_t* ent);
#include "kja_npc_game_ENEMY01_v002.h" // JA004 declaration-order dependency; gameplay unchanged
#include "kja_grenade_shared_GRENADE01_v001.h" // GRENADE01: shared player/NPC grenade path + G-key aim channel
namespace {
kja_items::Response response=kja_items::reply(0,kja_items::Idle);
kja_vec3 launch{};
kja_items::Request accepted{};
uint32_t actor=0;
int projectile=-1;
int launchedAt=0,lastSample=0;
float metres=36;
bool cancelling=false,initialized=false,launching=false;
kja_vec3 position(const vec3_t p) { return {p[0]/metres,p[1]/metres,p[2]/metres}; }
// G_FreeEntity hook invalidates before entity-number reuse; bounce changes trTime.
bool ours(gentity_t* e) { return e&&e->s.number==projectile; }
void cancel() {
    if(projectile>=0&&projectile<MAX_GENTITIES) {
        gentity_t* e=&g_entities[projectile];
        if(e->inuse&&ours(e)){cancelling=true;G_FreeEntity(e);cancelling=false;}
    }
    projectile=-1;
}
}
void KJA_ItemsClose() { cancel();accepted={};actor=0;response=kja_items::reply(0,kja_items::Idle);initialized=false; }
void KJA_ItemsPulse(const kja_k2_block& input,kja_shared& shared,bool live) {
    const float scale=shared.units_per_metre;
    kja_items::Request r{};if(!kja_items::get(shared,r))return;
    kja_loadout loadout{};kja_get_loadout(&input,&loadout);
    // GRENADE01: aim preview (arc + landing for the bridge HUD) and aim pose while the G key is held.
    kja_grenade_ja::aim_frame(scale,live&&input.player_owner==KJA_OWNER_JA&&input.combat_mode==KJA_COMBAT_ACTION&&kja::fresh(input),loadout.player_id);
    if(!initialized){initialized=true;accepted=r;actor=loadout.player_id;
        if(r.token)response=kja_items::reply(r.token,kja_items::Rejected);return;}
    // Pause retains the request and native frozen simulation; off/Classic/owner
    // change/stale cancels it. New DLL instances baseline old tokens, never replay.
    if(r.tag!=kja_items::Tag||input.combat_mode!=KJA_COMBAT_ACTION
        ||!kja::fresh(input)||!kja_valid_loadout(&loadout)||!r.token) {
        cancel();accepted=r;actor=loadout.player_id;response=kja_items::reply(0,kja_items::Idle);return;
    }
    if(actor&&actor!=loadout.player_id){cancel();accepted=r;actor=loadout.player_id;
        response=kja_items::reply(r.token,kja_items::Rejected);return;}
    actor=loadout.player_id;
    if(r.token==accepted.token){
        if(projectile>=0&&g_entities[projectile].inuse){
            response.position=position(g_entities[projectile].currentOrigin);
            if(gi.cvar("kja_items_debug","0",0)->integer&&level.time-lastSample>=50){
                lastSample=level.time;gi.Printf("IT01 SAMPLE token=%u dt=%d origin=(%.6f %.6f %.6f) bounced=%d\n",
                    r.token,level.time-launchedAt,response.position.x,response.position.y,response.position.z,int(g_entities[projectile].has_bounced));}
        }
        return;
    }
    if(!live||input.player_owner!=KJA_OWNER_JA)return;
    cancel();accepted=r;metres=scale;
    response=kja_items::reply(r.token,kja_items::Rejected);
    if(!kja_items::valid(r)||!std::isfinite(scale)||scale<=0||!g_entities[0].client||g_entities[0].health<=0)return;
    if(kja_items::kind(r)==kja_items::Self){response=kja_items::reply(r.token,kja_items::Used);return;}
    // The grenade is a temporary usable, independent of the equipped hand pair.
    // Do not grant a thermal weapon or infinite grenade ammo through EQUIP01.
    // GRENADE01: one shared launch (kja_grenade_ja): G-key aim power/cook for this token, per-type contact/fuse,
    // JA damage zeroed (K2 owns the grenade's impact and sound), throw pose on the player.
    gentity_t* player=&g_entities[0];float power=1.f;uint32_t cook=0;
    gentity_t* bolt=kja_grenade_ja::launch_player(player,r.token,kja_items::spell(r),launching,power,cook,loadout.player_id,r.item);
    if(!bolt)return;
    projectile=bolt->s.number;launchedAt=lastSample=level.time;
    launch=position(bolt->currentOrigin);response=kja_items::reply(r.token,kja_items::Thrown,launch);
    gi.Printf("IT01 THROWN token=%u item=%u spell=%u origin=(%.6f %.6f %.6f) velocity=(%.6f %.6f %.6f) sim=%d GRENADE01 power=%.2f cook_ms=%u contact=%d\n",
        r.token,r.item,kja_items::spell(r),launch.x,launch.y,launch.z,
        bolt->s.pos.trDelta[0]/scale,bolt->s.pos.trDelta[1]/scale,bolt->s.pos.trDelta[2]/scale,level.time,power,cook,int(bolt->alt_fire));
}
bool KJA_ItemsDetonate(gentity_t* e) {
    if(KJA_NpcGrenadeDetonate(e))return true;
    if(!ours(e))return false;
    // Native first call starts the 800-ms warning. Do not report that as impact.
    if(!e->count&&!(e->s.eFlags&EF_HELD_BY_SAND_CREATURE)) {
        // Preserve the native warning delay without JA's thermal warning sound.
        e->count=1;e->nextthink=level.time+800;e->svFlags|=SVF_BROADCAST;return true;
    }
    response=kja_items::reply(accepted.token,kja_items::Detonated,position(e->currentOrigin));
    gi.Printf("IT01 DETONATED token=%u origin=(%.6f %.6f %.6f) sim=%d\n",accepted.token,
        response.position.x,response.position.y,response.position.z,level.time);
    projectile=-1; // disarm before G_FreeEntity / VFX01 callbacks
    G_FreeEntity(e);return true; // bypass all JA radius damage and impact effects
}
void KJA_ItemsFree(gentity_t* e) {
    KJA_NpcGrenadeFree(e);
    if(!ours(e))return;
    projectile=-1;
    if(cancelling)return;
    // IT01 verify (2026-10-04): CB01 hostile proxies are takedamage + CONTENTS_BODY, so a grenade that hits one goes
    // through G_MissileImpacted (damage 0) and is freed by freeAfterEvent ~EVENT_VALID_MSEC later, before its fuse.
    // That is a detonation at the impact point (JKA and K2 both explode on a direct hit), not a rejection.
    if(e->freeAfterEvent){
        response=kja_items::reply(accepted.token,kja_items::Detonated,position(e->currentOrigin));
        gi.Printf("IT01 DETONATED token=%u origin=(%.6f %.6f %.6f) sim=%d (direct hit)\n",accepted.token,
            response.position.x,response.position.y,response.position.z,level.time);
    } else response=kja_items::reply(accepted.token,kja_items::Rejected);
}
void KJA_ItemsStatus(kja_shared& out) { kja_items::put(out,response); }
bool KJA_ItemsLaunching() { return launching; }
bool KJA_ItemsOwns(gentity_t* ent) { return launching||ours(ent)||KJA_NpcGrenadeOwns(ent); }
// GRENADE13N v001 (LANES13N/GRENADE13N): grenade settings for the enemy grenade layer (unit 180, kja_npcmodes_impl_NPCMODES01_v001.inl).
// Without a bridge word both return the 13m values (the planned flight time; no hold).
int KJA_Grenade13nNpcFuse(int flight_ms) {
    kja_g13n_ja::refresh();const auto& k=kja_g13n_ja::knobs();
    return k.valid&&k.bounce?kja_grenade13n::npc_fuse(k.fuse_ms,flight_ms):flight_ms;
}
int KJA_Grenade13nNpcHoldMs() { kja_g13n_ja::refresh();const auto& k=kja_g13n_ja::knobs();return k.valid?int(k.npc_hold_ms):0; }

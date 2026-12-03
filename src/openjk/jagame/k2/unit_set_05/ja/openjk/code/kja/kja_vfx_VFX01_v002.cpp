#include "protocol/kja_npcmodes_NPCMODES01_v001.h"
// GPL-2.0-only. Native JA simulation events; this module never renders or damages.
#include "kja_mapping.h"
#include "kja_blaster02_runtime_BLASTER02_v002.h"
#include "kja_npc_hands_NPCARMS01_v001.h"
#include "kja_scripted_DLG01_v001.h"
#include "kja_vfx_mapping_VFX01_v002.h"
#include "../game/g_local.h"
#include "../game/wp_saber.h"
#include "kja_tank_projectile_TANKDROID02_v001.h"
#include "kja_vfx_VFX01_v001.h"
#include "wristvis233_publisher_v001.h"
#include "protocol/blastfeel02_policy_v002.h"
#include "kja_items_IT01_v001.h"
#include "kja_npc_game_ENEMY01_v002.h"
#include "kja_enemy02_ENEMY02_v001.h"
#include "kja_blasters_BLASTER01_v001.h"   // MODES02: fire mode + charge on the player's bolt event
extern qboolean PM_SaberInAttack(int move);
static kja_vfx::Mapping vfx;
static kja_vfx_ring ring{};
static kja_vfx_request request{};
static kja_loadout loadout{};
static bool enabled=false;
static float units=36;
static uint32_t serial=0;
static int swing=0;
#include "protocol/mdmove13s1_wire_v002.h"
struct Track{kja_vfx_event seed;bool active;int lastMove;bool manualEnd;};
static Track tracks[MAX_GENTITIES]{};
namespace wrist = kja_wristvis233::peer;
static wrist::Publisher<MAX_GENTITIES> wristPublisher;
static kja_vec3 vec(const float* p){kja_vec3 v{};if(p){v.x=p[0]/units;v.y=p[1]/units;v.z=p[2]/units;}return v;}
static bool activeRequest(){
    if(!vfx.valid())return false;kja_vfx_request next{};
    if(kja_vfx::read(vfx.data->request,next))request=next;
    return kja_vfx::fresh(request.qpc)&&(request.flags&KJA_VFX_ACTIVE);
}
static bool ready(){return enabled&&activeRequest()&&ring.epoch==request.epoch;}
#include "sabervfx_event_SABERVFX03_v001.h"
// Both producers use the existing VFX01 clock, sequence and seqlock writer.
static void emitReady(kja_vfx_event e) {
    if(!kja_sabervfx03::tagged(e.reserved2))e.qpc=kja_vfx::clock();e.sim_ms=level.time;
    kja_vfx_push(&ring,e);ring.qpc=e.qpc;++ring.frame;kja_vfx::write(vfx.data->ring,ring);
}
static void emit(kja_vfx_event e){if(ready()&&kja_vfx_valid(&e))emitReady(e);}

static wrist::Stream wristStream() {
    kja_vfx_request next{};
    if (!enabled || !vfx.active(next)) return {};
    return wrist::stream(next,ring.epoch,ring.session,loadout.player_id);
}
static uint64_t wristLimit() {
    static const auto ticks=kja::frequency()*wrist::freshness_ms/1000;
    return ticks;
}
static wrist::Incarnation wristId(const gentity_t* ent) {
    if (!ent || !ent->inuse || ent->s.weapon!=WP_ROCKET_LAUNCHER || ent->alt_fire) return {};
    return {ent->s.number,uint32_t(ent->count),ent->classname};
}
static void closeWristFlights() {
    const auto stream=wristStream();
    wristPublisher.close(stream,kja_vfx::clock(),wristLimit(),
        [](const wrist::Incarnation& id,kja_vec3& origin) {
            const auto* missile=&g_entities[id.entity];
            if (!(wristId(missile)==id) || missile->s.eType!=ET_MISSILE) return false;
            origin=vec(missile->currentOrigin);
            return true;
        },emitReady);
}
bool KJA_VfxWristFire(gentity_t* ent,const kja_wristvis233::Launch& launch,const float* muzzle) {
    if (!ent || ent->s.eType!=ET_MISSILE || !muzzle) return false;
    const auto stream=wristStream();
    return wristPublisher.fire(wristId(ent),stream,launch,vec(muzzle),vec(ent->s.pos.trDelta),
                               kja_vfx::clock(),wristLimit(),serial,emitReady);
}
bool KJA_VfxWristLive(const gentity_t* ent) {
    const auto id=wristId(ent);
    if (!id.token || !id.marker) return false;
    const auto stream=wristStream();
    return wristPublisher.live(id,stream,kja_vfx::clock(),wristLimit());
}
static bool wristSample(gentity_t* ent,uint32_t kind,const float* point,const float* velocity,
                        const float* normal=nullptr) {
    const auto id=wristId(ent);
    if (!id.token || !id.marker || ent->s.eType!=ET_MISSILE) return false;
    const auto stream=wristStream();
    const kja_vec3 direction=normal?kja_vec3{normal[0],normal[1],normal[2]}:kja_vec3{};
    return wristPublisher.sample(id,stream,kind,vec(point),vec(velocity),direction,level.time,
                                 kja_vfx::clock(),wristLimit(),emitReady);
}
void KJA_VfxWristMove(gentity_t* ent,const float* velocity) {
    const auto id=wristId(ent);
    if (!id.token || !id.marker || ent->s.eType!=ET_MISSILE) return;
    vec3_t evaluated;
    if (!velocity) {
        EvaluateTrajectoryDelta(&ent->s.pos,level.time,evaluated);
        velocity=evaluated;
    }
    wristSample(ent,KJA_VFX_MOVE,ent->currentOrigin,velocity);
}
void KJA_VfxWristDeflect(gentity_t* ent,const float* before,const float* after) {
    if (wrist::changed({before[0],before[1],before[2]},{after[0],after[1],after[2]}))
        wristSample(ent,KJA_VFX_DEFLECT,ent->currentOrigin,after);
}
bool KJA_VfxWristImpact(gentity_t* ent,const float* point,const float* normal,const float* velocity) {
    vec3_t evaluated;
    if (!velocity) {
        EvaluateTrajectoryDelta(&ent->s.pos,level.time,evaluated);
        velocity=evaluated;
    }
    return wristSample(ent,KJA_VFX_IMPACT,point,velocity,normal);
}
bool KJA_VfxWristImpactPublished(const gentity_t* ent) {
    return wristPublisher.impactPublished(wristId(ent));
}
static kja_vfx_event seed(){kja_vfx_event e{};e.projectile=++serial;if(!e.projectile)e.projectile=++serial;
    e.owner=loadout.player_id;e.revision=loadout.revision;
    const bool left=kja_blaster02_ja::fire_context?kja_blaster02_ja::shot_hand!=0:loadout.right.weapon_class==KJA_W_NONE;
    const kja_equipped_weapon& w=left?loadout.left:loadout.right;
    e.item_id=w.object_id;e.base_item=w.base_item;e.weapon_class=w.weapon_class;
    if(&w==&loadout.left)e.flags|=KJA_VFX_LEFT;return e;}
static bool npcSeed(gentity_t* actor,kja_vfx_event& e){
    if(actor&&actor->s.number==0){e=seed();return true;}
    kja_npc_attack a{};if(!KJA_NpcAttackInfo(actor,a)||!KJA_NpcTrooper(actor))return false;
    e=seed();e.owner=a.id;e.revision=a.owner_epoch;e.reserved2=kja_npcmodes::vfx_tag(unsigned(std::max(0,KJA_BlasterFireFamily())),unsigned(KJA_BlasterFireCharge()));
    const unsigned hand=KJA_NpcBlasterHand(actor->s.number,a.id,a.owner_epoch,a.right.weapon_class==KJA_W_NONE?1u:0u);
    const auto& w=hand?a.left:a.right;
    e.item_id=w.object_id;e.base_item=w.base_item;e.weapon_class=w.weapon_class;
    e.flags=&w==&a.left?KJA_VFX_LEFT:0;return true;
}
#include "vibrosfx13r_ja_v004.inl"
namespace saberfx03d_ja {static void contact(gentity_t*,int,const float*,unsigned);}
#include "sabervfx_ja_SABERVFX01_v002.inl" // 13m SABERFX13M: floor trace, sweep, lock ticks, player-first scorch scan
#include "sabervfx_ja_SABERVFX02_v001.inl"
#include "sabervfx_ja_SABERVFX03D_v001.inl"
#include "sabervfx_ja_SABERVFX03_v001.inl"
void KJA_VfxClose(){closeWristFlights();enabled=false;vfx.close();ring={};request={};memset(tracks,0,sizeof(tracks));}
void KJA_VfxPulse(const kja_k2_block& input,float scale){
    if(!kja::live(input)||input.combat_mode!=KJA_COMBAT_ACTION||input.player_owner!=KJA_OWNER_JA||
       kja_script_blocked(&input)||!std::isfinite(scale)||scale<=0) {
        closeWristFlights();
        enabled=false;
        return;
    }
    enabled=false;
    kja_get_loadout(&input,&loadout);
    if(!kja_valid_loadout(&loadout)||!vfx.open(false)||!activeRequest()||request.player_id!=loadout.player_id) {
        wristPublisher.observe({},0,0);
        return;
    }
    units=scale;
    if(!ring.session||ring.epoch!=request.epoch){uint64_t session=ring.session?ring.session:kja_vfx::clock();
        memset(&ring,0,sizeof(ring));ring.session=session;ring.epoch=request.epoch;memset(tracks,0,sizeof(tracks));swing=0;}
    enabled=true;ring.qpc=kja_vfx::clock();++ring.frame;kja_vfx::write(vfx.data->ring,ring);
    const auto wristRequest=wristStream();
    wristPublisher.observe(wristRequest,ring.qpc,wristLimit());
    vibrosfx13r_ja::armed(); // acknowledge readiness/master on the simulation thread
    saberfx01_ja::pulse();
    saberfx02_ja::pulse();
    saberfx03d_ja::pulse();
    if(g_entities[0].client){int move=g_entities[0].client->ps.saberMove;
        if(move!=swing&&PM_SaberInAttack(move)) {auto e=seed();e.kind=KJA_VFX_SWING;
            e.position=vec(g_entities[0].currentOrigin);emit(e);}swing=move;}
}
bool KJA_HunterAimContext();
void KJA_VfxCreated(gentity_t* ent){
    if(KJA_ItemsOwns(ent))return; // IT01 draws the selected grenade, not the equipped blaster (stack port from v001)
    if(!ready()||!ent||!ent->owner||ent->s.number<0||ent->s.number>=MAX_GENTITIES)return;
    Track& t=tracks[ent->s.number];t={};if(!npcSeed(ent->owner,t.seed))return;
    if(t.seed.weapon_class<KJA_W_PISTOL||t.seed.weapon_class>KJA_W_GRENADE)return;
    if(KJA_TankProjectile(ent))return; // fire after stock weapon and trajectory are set
    t.active=true;t.lastMove=-1;t.seed.kind=KJA_VFX_FIRE;t.seed.position=vec(ent->currentOrigin);
    if(ent->owner->s.number==0){const int f=KJA_BlasterFireFamily();t.seed.reserved2=0xf1a00000u|uint32_t(f>0?f:0)|(uint32_t(KJA_BlasterFireCharge())<<4);}   // MODES02
    if(KJA_HunterAimContext())t.seed.reserved2|=0x1000u;
    kja_blaster02_ja::frames.mark(kja_blaster02::fire,unsigned(ent->s.weapon));
    t.seed.velocity=vec(ent->s.pos.trDelta);if(ent->alt_fire)t.seed.flags|=KJA_VFX_ALT;emit(t.seed);
}
bool KJA_VfxTankCreated(gentity_t* missile,const float* landing,unsigned hand){
    if(!ready()||!missile||!missile->owner||missile->s.number<=0||
       missile->s.number>=MAX_GENTITIES||!KJA_TankProjectile(missile))return false;
    kja_npc_attack grant{};
    if(!KJA_NpcAttackInfo(missile->owner,grant)||!KJA_NpcTrooper(missile->owner))return false;
    if(hand&&!kja_blaster::ranged(grant.left.weapon_class))hand=0;
    const auto& weapon=hand?grant.left:grant.right;
    if(!kja_blaster::ranged(weapon.weapon_class)||weapon.object_id==KJA_ITEM_NONE)return false;
    auto e=seed();
    e.owner=grant.id;e.revision=grant.owner_epoch;
    e.item_id=weapon.object_id;e.base_item=weapon.base_item;e.weapon_class=weapon.weapon_class;
    e.flags=(hand?KJA_VFX_LEFT:0)|(landing?KJA_VFX_ALT:0);
    e.kind=KJA_VFX_FIRE;e.reserved2=kja_tank02::VfxTag;
    e.position=vec(missile->currentOrigin);e.velocity=vec(missile->s.pos.trDelta);e.endpoint=vec(landing);
    if(!kja_vfx_valid(&e))return false;
    tracks[missile->s.number]={e,true,-1,false};
    emit(e);
    return true;
}
bool KJA_VfxTankLive(const gentity_t* missile){
    if(!missile||missile->s.number<=0||missile->s.number>=MAX_GENTITIES||!ready())return false;
    const auto& t=tracks[missile->s.number];
    return t.active&&t.seed.reserved2==kja_tank02::VfxTag;
}
void KJA_VfxMove(gentity_t* ent){if(!ready()||!ent||!ent->inuse||ent->s.eType!=ET_MISSILE)return;Track& t=tracks[ent->s.number];
    if(!t.active)return; // Never relabel an old projectile after resume or equipment change.
    if(t.lastMove==level.time)return;t.lastMove=level.time;
    auto e=t.seed;e.kind=KJA_VFX_MOVE;e.position=vec(ent->currentOrigin);
    vec3_t velocity;EvaluateTrajectoryDelta(&ent->s.pos,level.time,velocity);e.velocity=vec(velocity);emit(e);
}
bool KJA_VfxPrefire(gentity_t* ent,const float* point){
    if(!ready()||!ent||ent->s.number==0||!point)return false;
    kja_vfx_event e{};
    if(!npcSeed(ent,e))return false;
    const auto w=e.weapon_class;
    if(w!=KJA_W_PISTOL&&w!=KJA_W_RIFLE&&w!=KJA_W_REPEATER)return false;
    e.kind=KJA_VFX_MOVE;
    e.position=vec(point);
    e.reserved2|=kja_blastfeel02::prefire_tag;
    if(!kja_vfx_valid(&e))return false;
    emit(e);
    return true;
}
void KJA_VfxImpact(gentity_t* ent,const float* p,const float* n,unsigned material){if(!ready()||!ent||ent->s.number<0||ent->s.number>=MAX_GENTITIES)return;
    Track& t=tracks[ent->s.number];if(!t.active)return;
    kja_blaster02_ja::frames.mark(kja_blaster02::impact,unsigned(ent->s.weapon));
    auto e=t.seed;e.kind=KJA_VFX_IMPACT;e.position=vec(p);if(n)e.normal={n[0],n[1],n[2]};
    const auto w=e.weapon_class;
    if((w==KJA_W_PISTOL||w==KJA_W_RIFLE||w==KJA_W_REPEATER) &&
       (!e.reserved2 || (e.reserved2&0xfff00000u)==0xf1a00000u || kja_npcmodes::vfx_valid(e.reserved2&~0x1000u)))
        e.reserved2|=kja_blastfeel02::material_bits(material);
    emit(e);t.active=false;
}
void KJA_VfxDeflect(gentity_t* ent){saberfx03d_ja::reflected(ent);if(!ready()||!ent||ent->s.number<0||ent->s.number>=MAX_GENTITIES)return;Track& t=tracks[ent->s.number];if(!t.active)return;
    kja_blaster02_ja::frames.mark(kja_blaster02::impact,unsigned(ent->s.weapon));
    auto e=t.seed;e.kind=KJA_VFX_DEFLECT;e.position=vec(ent->currentOrigin);e.velocity=vec(ent->s.pos.trDelta);emit(e);
}
bool KJA_MdcVfxId(gentity_t* e,mdcombat01::Contact& c){
    if(!ready()||!e||e->s.number<=0||e->s.number>=MAX_GENTITIES)return false;
    const auto& t=tracks[e->s.number];if(!t.active||t.seed.owner!=c.shooter)return false;
    c.projectile=t.seed.projectile;c.visualEpoch=ring.epoch;c.visualSession=ring.session;return true;
}
void KJA_MdcMarkEnd(gentity_t* e){tracks[e->s.number].manualEnd=true;}
void KJA_VfxEnd(gentity_t* ent){if(!ent||ent->s.number<0||ent->s.number>=MAX_GENTITIES)return;
    const auto id=wristId(ent);
    if (id.token && id.marker) {
        const auto stream=wristStream();
        if (wristPublisher.retire(id,stream,vec(ent->currentOrigin),kja_vfx::clock(),wristLimit(),emitReady))
            return;
    }
    Track& t=tracks[ent->s.number];if(t.active){auto e=t.seed;e.kind=KJA_VFX_END;if(t.manualEnd)e.flags|=mdcombat01::ExactEnd;e.position=vec(ent->currentOrigin);emit(e);}t={};}
void KJA_VfxTankBeam(gentity_t* owner,const float* start,const float* end,unsigned hand){
    if(!ready()||hand>1||!owner||!start||!end)return;
    kja_npc_attack grant{};
    kja_vfx_event e{};
    if(!npcSeed(owner,e)||!KJA_NpcAttackInfo(owner,grant))return;
    if(hand&&!kja_blaster::ranged(grant.left.weapon_class))hand=0;
    const auto& item=hand?grant.left:grant.right;
    if(!kja_blaster::ranged(item.weapon_class)||item.object_id==KJA_ITEM_NONE)return;
    e.item_id=item.object_id;e.base_item=item.base_item;e.weapon_class=item.weapon_class;
    e.flags=KJA_VFX_HITSCAN|(hand?KJA_VFX_LEFT:0);
    e.kind=KJA_VFX_FIRE;e.reserved2=kja_npcmodes::vfx_tag(0,0);
    e.position=vec(start);e.endpoint=vec(end);
    emit(e);
}
void KJA_VfxBeam(gentity_t* owner,const float* start,const float* end,const float* normal,bool alt,bool impact){
    if(!ready()||!owner)return;kja_vfx_event e{};if(!npcSeed(owner,e))return;e.kind=KJA_VFX_FIRE;e.flags|=KJA_VFX_HITSCAN|(alt?KJA_VFX_ALT:0);
    kja_blaster02_ja::frames.mark(kja_blaster02::fire,unsigned(owner->s.weapon));
    e.position=vec(start);e.endpoint=vec(end);emit(e);
    if(impact){e.kind=KJA_VFX_IMPACT;e.position=e.endpoint;if(normal)e.normal={normal[0],normal[1],normal[2]};emit(e);}
}

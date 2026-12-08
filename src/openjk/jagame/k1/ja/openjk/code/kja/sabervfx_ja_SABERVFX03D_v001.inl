// Inside JA VFX TU, after SABERVFX01/02; source blade tip, never native pointers.
#include "sabervfx_policy_SABERVFX03D_v001.h"
namespace saberfx03d_ja {
using namespace kja_sabervfx03d;
struct Sample {kja_vec3 tip{};int stamp=-1;double speed=0;};
static Sample samples[2][2]{};
static uint32_t epoch=0,revision=0;static int last_scan=-1,last_stock=-1,last_move=-1;
static uint64_t last_contact=0;static bool was_action=false;static GrainGate gate{};
static bool active(){return ready()&&(request.flags&request_flag)&&request.revision==loadout.revision;}
static void reset(){
    for(auto& hand:samples)for(auto& s:hand)s={};gate={};last_scan=last_move=-1;
    last_stock=level.time;last_contact=0;was_action=false;epoch=request.epoch;revision=loadout.revision;
}
static void sync(){if(epoch!=request.epoch||revision!=loadout.revision||(last_scan>=0&&level.time<last_scan))reset();}
static bool source(gentity_t* actor,unsigned hand,kja_vfx_event& e){
    if(!actor||!actor->inuse||!actor->client||hand>1)return false;
    e=seed();e.kind=KJA_VFX_SWING;e.flags=hand?KJA_VFX_LEFT:0;
    if(actor->s.number==0){const auto& w=hand?loadout.left:loadout.right;
        e.item_id=w.object_id;e.base_item=w.base_item;e.weapon_class=w.weapon_class;
    }else {kja_npc_attack a{};if(!KJA_NpcAttackInfo(actor,a))return false;
        const auto& w=hand?a.left:a.right;e.owner=a.id;e.revision=a.owner_epoch;
        e.item_id=w.object_id;e.base_item=w.base_item;e.weapon_class=w.weapon_class;}
    return kja_vfx_saber(e.weapon_class)!=0;
}
static void contact(gentity_t* actor,int hand,const float* point,unsigned kind){
    if(!active()||!point||hand<0||hand>1)return;sync();
    const auto now=uint64_t(level.time)+1;if(!spaced(last_contact,now,light_spacing_ms))return;
    kja_vfx_event e{};if(!source(actor,unsigned(hand),e))return;last_contact=now;
    e.reserved2=tag|kind;e.position=vec(point);emit(e);
}
static void reflected(gentity_t* missile){
    if(!active()||!missile||!missile->owner||!missile->owner->client)return;
    auto* actor=missile->owner;const auto& ps=actor->client->ps;
    if(ps.weapon!=WP_SABER||ps.saberInFlight)return;
    int hand=-1;double best=double(units)*units*.75*.75;
    for(int s=0;s<2;++s)for(int b=0;b<std::min(2,ps.saber[s].numBlades);++b){
        const auto& blade=ps.saber[s].blade[b];if(!blade.active||blade.length<=0||!std::isfinite(blade.length)||blade.length>128)continue;
        double along=0,norm=0;for(int j=0;j<3;++j){along+=(missile->currentOrigin[j]-blade.muzzlePoint[j])*blade.muzzleDir[j];norm+=blade.muzzleDir[j]*blade.muzzleDir[j];}
        if(!std::isfinite(norm)||norm<.5||norm>1.5)continue;
        along=std::clamp(along/norm,0.,double(blade.length));double distance=0;
        for(int j=0;j<3;++j){const double delta=missile->currentOrigin[j]-blade.muzzlePoint[j]-along*blade.muzzleDir[j];distance+=delta*delta;}
        if(std::isfinite(distance)&&distance<best){best=distance;hand=s;}
    }
    if(hand>=0)contact(actor,hand,missile->currentOrigin,deflect);
}
static void stock_cue(gentity_t* actor,int hand){
    if(!(request.flags&grain_flag)||!active()||!actor||actor->s.number!=0||hand<0||hand>1)return;sync();
    last_stock=level.time;kja_vfx_event e{};if(!source(actor,unsigned(hand),e))return;
    e.reserved2=tag|stock;e.position=vec(actor->currentOrigin);emit(e);
}
static void pulse(){
    if(!active()){epoch=revision=0;last_scan=-1;return;}sync();
    if(!(request.flags&grain_flag)){for(auto& h:samples)for(auto& s:h)s={};gate={};last_scan=-1;was_action=false;return;}
    if(last_scan==level.time)return;last_scan=level.time;
    auto* player=&g_entities[0];if(!player->inuse||!player->client)return;
    const auto& ps=player->client->ps;
    const bool action=player->health>0&&ps.weapon==WP_SABER&&!ps.saberInFlight&&
        PM_SaberInAttack(ps.saberMove)&&!PM_KickMove(ps.saberMove)&&ps.saberMove!=LS_HILT_BASH;
    if(action&&(!was_action||last_move!=ps.saberMove))gate.attack();
    was_action=action;last_move=ps.saberMove;
    unsigned selected=0,hand=0;double selected_speed=0;
    for(unsigned s=0;s<2;++s){const auto& saber=ps.saber[s];
        for(unsigned b=0;b<2;++b){auto& old=samples[s][b];
            if(!action||b>=unsigned(std::max(0,saber.numBlades))||!saber.blade[b].active){old={};continue;}
            const auto& blade=saber.blade[b];vec3_t tip;
            if(!std::isfinite(blade.length)||blade.length<=0||blade.length>128){old={};continue;}
            VectorMA(blade.muzzlePoint,blade.length,blade.muzzleDir,tip);const auto p=vec(tip);
            if(!kja_vfx_finite(p)){old={};continue;}
            const int elapsed=old.stamp>=0?level.time-old.stamp:0;
            double speed=0;
            if(elapsed>0&&elapsed<=100){const double x=p.x-old.tip.x,y=p.y-old.tip.y,z=p.z-old.tip.z;
                speed=std::sqrt(x*x+y*y+z*z)*1000/elapsed;
                if(!std::isfinite(speed)||speed>80){old={};continue;}
                const unsigned kind=crossing(old.speed,speed);
                if(kind>selected){selected=kind;hand=s;selected_speed=speed;}
            }
            old={p,level.time,speed};
        }
    }
    // No queue: a stock-covered crossing is dropped, never replayed later.
    const int age=last_stock>=0&&level.time>=last_stock?level.time-last_stock:0;
    if(!selected||!gate.admit(selected,uint64_t(level.time)+1,age))return;
    kja_vfx_event e{};if(!source(player,hand,e))return;
    e.reserved2=tag|selected;e.position=vec(player->currentOrigin);e.velocity.x=float(selected_speed);
    e.endpoint.x=float(std::min(age,100000));e.endpoint.y=float(ps.saberMove);emit(e);
}
}
void KJA_SaberFx03DStock(gentity_t* actor,int hand){saberfx03d_ja::stock_cue(actor,hand);}

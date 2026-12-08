//  GPL-2.0-only. Inside the existing VFX TU, after emit/seed and before saber FX.
#include "protocol/vibrosfx13r_policy_v001.h"
#include "protocol/vibrosfx13r_ready_v002.h"
#include "kja_stunblock_decl_STUNBLOCK13O_v001.h"
#include "vibrosfx13r_decl_v001.h"
#include <algorithm>
namespace vibrosfx13r_ja {
using namespace kja_vibro13r;
static kja_vibro13r_wire::Mapping map;
static cvar_t* cv=nullptr;static unsigned old_state=~0u;
struct Witness {int a=-1,b=-1,hand=0,time=-1000;vec3_t point{};};
static Witness witness;
struct Sent {int at=-1000;uint32_t epoch=0,source=0,target=0;};
static Sent grind_sent[MAX_GENTITIES];
static bool armed(){
    if(!cv)cv=gi.cvar("kja_vibrosfx13r","1",CVAR_ARCHIVE);
    const bool on=cv&&cv->integer&&ready()&&map.open(false);
    kja_vibro13r_wire::State b{},j{};const auto q=kja::now(),f=kja::frequency();
    const bool ok=on&&kja_vibro13r_wire::read(map.data->bridge,b)&&b.on&&b.qpc&&b.qpc<=q&&f&&(q-b.qpc)*1000/f<=100;
    if(map.data){j.on=ok;j.qpc=q;j.epoch=b.epoch;j.area=b.area;kja_vibro13r_wire::write(map.data->ja,j);}
    if(unsigned(ok)!=old_state){old_state=unsigned(ok);gi.Printf("VIBROSFX13R ja state=%u fallback=%s\n",old_state,ok?"none":"13q");}
    return ok;
}
static bool equipment(gentity_t* e,kja_loadout& out){
    if(!e||!e->inuse||!e->client||e->health<=0)return false;
    if(e->s.number==0){out=loadout;return kja_valid_loadout(&out)!=0;}
    kja_npc_attack a{};if(!KJA_NpcAttackInfo(e,a))return false;out={};out.tag=KJA_EQUIP_TAG;out.flags=KJA_EQUIP_VALID;out.player_id=a.id;out.revision=a.owner_epoch;out.right=a.right;out.left=a.left;return true;
}
static int closest_hand(gentity_t* e,const float* p){
    float best=1e30f;int hand=-1;
    for(int s=0;s<2;++s){const auto& saber=e->client->ps.saber[s];
        for(int b=0;b<saber.numBlades&&b<MAX_BLADES;++b){const auto& bl=saber.blade[b];if(!bl.active||bl.length<=0)continue;
            vec3_t delta,at,d;VectorSubtract(p,bl.muzzlePoint,delta);const float along=std::clamp(DotProduct(delta,bl.muzzleDir),0.f,bl.length);
            VectorMA(bl.muzzlePoint,along,bl.muzzleDir,at);VectorSubtract(at,p,d);const float dist=DotProduct(d,d);if(dist<best){best=dist;hand=s;}}
    }return hand;
}
}
void KJA_Vibro13RWitness(gentity_t* a,gentity_t* b,int hand,const float* p){
    if(!a||!b||!p)return;auto& w=vibrosfx13r_ja::witness;w.a=a->s.number;w.b=b->s.number;w.hand=hand;w.time=level.time;VectorCopy(p,w.point);
}
bool KJA_Vibro13RContact(gentity_t* a,gentity_t* b,int hand,unsigned type,const float* p,uint32_t token){
    using namespace kja_vibro13r;using namespace vibrosfx13r_ja;
    if(!armed()||!a||!b||!a->client||!b->client||!p||a==b||hand>1||type>=Types||KJA_StunBlock13O(a)||KJA_StunBlock13O(b))return false;
    if(hand<0)hand=closest_hand(a,p);if(hand<0)return false;
    kja_loadout A{},B{};if(!equipment(a,A)||!equipment(b,B))return false;
    auto mixed=[](const kja_loadout& q){return kja_blade_class(q.right.weapon_class)&&kja_blade_class(q.left.weapon_class)&&(q.right.base_item!=q.left.base_item||q.right.weapon_class!=q.left.weapon_class);};
    if(mixed(A)||mixed(B))return false; // No duplicate new layer over an FX01 retail fallback.
    const int target_hand=closest_hand(b,p);if(target_hand<0)return false;const auto& wa=hand?A.left:A.right;const auto& wb=target_hand?B.left:B.right;
    if(pair(weapon(wa.base_item,wa.weapon_class).material,weapon(wb.base_item,wb.weapon_class).material)==Unsupported)return false;
    Sent* debounce=nullptr;
    if(type==Grind){const int index=(std::min)(a->s.number,b->s.number);if(index<0||index>=MAX_GENTITIES)return false;debounce=&grind_sent[index];
        const uint32_t first=(std::min)(A.player_id,B.player_id),second=(std::max)(A.player_id,B.player_id);
        if(debounce->epoch==request.epoch&&debounce->source==first&&debounce->target==second&&level.time>=debounce->at&&level.time-debounce->at<160)return true;
        *debounce={level.time,request.epoch,first,second};}
    kja_vfx_event e{};e.kind=KJA_VFX_SWING;e.projectile=B.player_id;e.owner=A.player_id;e.revision=A.revision;e.item_id=wa.object_id;e.base_item=wa.base_item;e.weapon_class=wa.weapon_class;
    e.flags=hand?KJA_VFX_LEFT:0;e.reserved2=tag|type;e.position=vec(p);e.endpoint={float(target_hand),float(token&65535u),float(token>>16)};
    e.velocity={float(wb.object_id&65535u),float(wb.object_id>>16),0};if(!kja_vfx_valid(&e)){if(debounce)debounce->epoch=0;return false;}emit(e);return true;
}
bool KJA_Vibro13RSound(gentity_t* a,gentity_t* b,int hand,unsigned type){
    const auto& w=vibrosfx13r_ja::witness;
    if(!a||!b||w.a!=a->s.number||w.b!=b->s.number||w.hand!=hand||level.time<w.time||level.time-w.time>50)return false;
    return KJA_Vibro13RContact(a,b,hand,type,w.point,0);
}

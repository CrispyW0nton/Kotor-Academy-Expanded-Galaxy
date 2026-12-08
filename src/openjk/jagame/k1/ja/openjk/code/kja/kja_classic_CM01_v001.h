//  GPL-2.0-only. Collision-only K2 creatures; no JA NPC AI, damage or XP.
#pragma once
#include "../game/g_functions.h"
#include <cmath>
namespace kja_classic {
struct Proxy {gentity_t* ent=nullptr;uint32_t id=0;int born=0;};
static Proxy proxies[KJA_MAX_ENTITIES];
static char module[32]{};
static int lastTime=-1;
inline bool ours(const Proxy& p) {
    return p.ent&&p.ent->inuse&&p.ent->classname&&!strcmp(p.ent->classname,"kja_cm01_proxy")&&p.ent->freetime==p.born;
}
inline void remove(Proxy& p) {if(ours(p))G_FreeEntity(p.ent);p={};}
inline void close() {for(auto& p:proxies)remove(p);lastTime=-1;memset(module,0,sizeof(module));}
inline bool valid(const kja_entity& e) {
    return e.k2_object_id&&e.kind==KJA_ENT_CREATURE&&kja::finite(e.feet_k2)&&std::isfinite(e.yaw_k2)
        &&std::isfinite(e.radius_m)&&e.radius_m>0&&e.radius_m<=10
        &&std::isfinite(e.height_m)&&e.height_m>0&&e.height_m<=30;
}
inline void update(const kja_k2_block& input,float scale) {
    const bool enabled=kja::fresh(input)&&(input.flags&KJA_K2_PASSTHROUGH)
        &&input.combat_mode==KJA_COMBAT_CLASSIC&&input.entity_count<KJA_MAX_ENTITIES
        &&!(input.flags&KJA_K2_GUI_OPEN)&&!kja_script_blocked(&input);
    if(!enabled){close();return;}
    // On map reset old g_entities addresses may be recycled: forget, do not free.
    if(lastTime>level.time){for(auto& p:proxies)p={};}
    if(memcmp(module,input.module_name,sizeof(module))){close();memcpy(module,input.module_name,sizeof(module));}
    lastTime=level.time;
    for(auto& p:proxies){bool keep=false;for(uint32_t i=0;i<input.entity_count;++i)
        if(valid(input.entities[i])&&p.id==input.entities[i].k2_object_id)keep=true;
        if(!keep)remove(p);}
    for(uint32_t i=0;i<input.entity_count;++i) {
        const auto& e=input.entities[i];if(!valid(e))continue;
        Proxy* p=nullptr;for(auto& v:proxies)if(ours(v)&&v.id==e.k2_object_id){p=&v;break;}
        if(!p)for(auto& v:proxies)if(!ours(v)){p=&v;break;}
        if(!p)break;
        if(!ours(*p)) {
            *p={};p->ent=G_Spawn();if(!p->ent)continue;
            p->id=e.k2_object_id;p->born=p->ent->freetime;
            p->ent->classname="kja_cm01_proxy";p->ent->takedamage=qfalse;
            p->ent->contents=CONTENTS_BODY;p->ent->clipmask=MASK_PLAYERSOLID;
            p->ent->e_ThinkFunc=thinkF_NULL;p->ent->e_PainFunc=painF_NULL;p->ent->e_DieFunc=dieF_NULL;
            p->ent->s.eFlags|=EF_NODRAW;
        }
        auto* ent=p->ent;gi.unlinkentity(ent);
        vec3_t pos={e.feet_k2.x*scale,e.feet_k2.y*scale,e.feet_k2.z*scale};
        G_SetOrigin(ent,pos);VectorClear(ent->s.pos.trDelta);
        VectorSet(ent->mins,-e.radius_m*scale,-e.radius_m*scale,0);
        VectorSet(ent->maxs,e.radius_m*scale,e.radius_m*scale,e.height_m*scale);
        gi.linkentity(ent);
    }
}
// The cursor has K2's mouse; retain JA's orbit heading while K2 turns to attack.
inline bool cursor(const kja_k2_block& k) {
    return kja::fresh(k)&&k.combat_mode==KJA_COMBAT_CLASSIC&&(k.flags&KJA_K2_IN_COMBAT)
        &&(k.flags&KJA_K2_PASSTHROUGH)&&!kja_script_blocked(&k);
}
inline void camera(const kja_k2_block& k) {
    static bool owned=false;static int saved=1;
    const bool want=cursor(k);
    if(want&&!owned){saved=gi.cvar("cg_thirdPerson","1",0)->integer;gi.cvar_set("cg_thirdPerson","1");owned=true;}
    else if(!want&&owned){gi.cvar_set("cg_thirdPerson",saved?"1":"0");owned=false;}
}
}

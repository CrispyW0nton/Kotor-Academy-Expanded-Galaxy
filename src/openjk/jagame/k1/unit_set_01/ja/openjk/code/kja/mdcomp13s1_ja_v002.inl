// Included after Slot/slotIndex/k2/usable/live are defined, before configureOwned.
#include "mdcomp13s1_policy_v001.h"
namespace mdcomp13s1_ja {
namespace P=kja_mdcomp13s1_policy;
P::Mode mode(gentity_t* e){
    const int i=slotIndex(e);
    if(!usable||i<0||!live(slots[i])||slots[i].state!=KJA_NPC_JA_ACTIVE||!kja_companion::ally(slots[i].grant)
        ||slots[i].held||slots[i].frozen||ride02AllyBeast(slots[i].grant))return P::Auto;
    const auto& current=k2.grants[i];const auto& grant=slots[i].grant;
    if(current.object_id!=grant.object_id||current.generation!=grant.generation||current.owner_epoch!=grant.owner_epoch)return P::Auto;
    return P::mode(k2.player.reserved,unsigned(i));
}
bool pick(gentity_t* a,gentity_t*& out){
    const auto m=mode(a);if(m==P::Follow){out=nullptr;return true;}
    if(m!=P::Attack)return false;
    for(int n=1;n<ENTITYNUM_WORLD;++n){gentity_t* b=&g_entities[n];uint32_t id=0,gen=0;
        if(b==a||!b->inuse||!b->client||b->health<=0||!KJA_CompIdentity(b,id,gen))continue;
        if(P::target(k2.player.reserved[1],k2.player.reserved[2],id,gen,KJA_CompOpponents(a,b)&&KJA_StealthAllows(a,b),true)){out=b;return true;}
    }
    // Dead/stale targets relinquish to existing AI. Never reinterpret an entity index as a K2 object.
    return false;
}
void target(gentity_t* e){gentity_t* want=nullptr;if(pick(e,want)&&e->enemy!=want){G_ClearEnemy(e);if(want)G_SetEnemy(e,want);}}
void difficulty(){
    const auto* w=k2.player.reserved;if(!P::requested(w))return;
    const int skill=P::skill(w,1);if(g_spskill->integer!=skill)gi.cvar_set("g_spskill",va("%d",skill));
    static int last=-2;const int raw=P::raw(w);if(raw!=last){last=raw;
        gi.Printf("MDCOMP13S1 JA difficulty source=K2_GetGameDifficulty raw=%d g_spskill=%d allies_and_enemies=stock_AI damage=K2\n",raw,skill);}
}
bool hold(gentity_t* e){return mode(e)==P::Hold;}
void cmd(gentity_t* e,usercmd_t* c){
    if(!e||!e->client||!c)return;target(e);
    if(mode(e)==P::Hold){c->forwardmove=c->rightmove=c->upmove=0;
        e->client->ps.velocity[0]=e->client->ps.velocity[1]=0;VectorClear(e->client->ps.moveDir);}
    // Follow is movement only: existing FOLLOW02 is responsible for path and floor safety.
    if(mode(e)==P::Follow){c->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);}
}
}

//  BATON01, GPL-2.0-only. No JA baton damage, stun, sounds or asset fallback.
#include "../game/g_local.h"
#include "kja_baton_BATON01_runtime_v001.h"
static kja_baton::AttackLatch latch;
static bool wasDenied=false;
bool KJA_BatonWasDenied(){return wasDenied;}
void KJA_BatonReset(){wasDenied=false;latch={};}
void KJA_BatonInput(gentity_t* ent,usercmd_t* cmd,bool denied,bool physical_attack) {
    wasDenied=denied;
    const int attacks=BUTTON_ATTACK|BUTTON_ALT_ATTACK;
    const bool inhibit=latch.filter(denied,cmd!=nullptr,physical_attack);
    if(inhibit&&cmd)cmd->buttons&=~attacks;
    if(!denied||!ent||!ent->client)return;
    // No 40-unit ghost blade or fist strike with the native baton as damage item.
    auto& ps=ent->client->ps;
    for(int s=0;s<2;++s)for(int b=0;b<ps.saber[s].numBlades;++b){
        ps.saber[s].blade[b].active=qfalse;ps.saber[s].blade[b].length=0;ps.saber[s].blade[b].lengthMax=0;
    }
    ps.weapon=WP_NONE;ps.stats[STAT_WEAPONS]=1<<WP_NONE;
    ent->s.weapon=WP_NONE;
    if(cmd)cmd->weapon=WP_NONE;
}

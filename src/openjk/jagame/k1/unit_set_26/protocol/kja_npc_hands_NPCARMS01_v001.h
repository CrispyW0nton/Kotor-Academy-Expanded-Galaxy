#pragma once
#include <stdint.h>
// NPCARMS01 / BLASTER03 contract: one choice per accepted FireWeapon, right first.
// Entity-indexed by the JA adapter; object id/owner epoch, never a pointer, reset identity.
namespace kja_npc_hands {
struct Toggle {
    uint32_t id=0,epoch=0;unsigned next=0,hand=0;bool initialized=false;
    unsigned take(uint32_t object_id,uint32_t owner_epoch,bool dual,bool left_only){
        if(!initialized||id!=object_id||epoch!=owner_epoch){id=object_id;epoch=owner_epoch;next=0;initialized=true;}
        hand=dual?next:left_only?1u:0u;if(dual)next^=1u;return hand;
    }
};
}

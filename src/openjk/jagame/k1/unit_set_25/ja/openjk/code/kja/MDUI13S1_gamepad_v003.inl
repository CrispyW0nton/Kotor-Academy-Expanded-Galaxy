#include "MDUI13S1_pad_wire_v003.h"
// Original analog-movement consumer. Existing equipment, Force, stun, hold and Pmove guards execute afterwards.
// Attacks and Force requests use the bridge's resolved bindings; no direct damage or Force grant here.
namespace md13s1_ja {
static kja_mdui13s1::PadChannel channel;
static void apply(gentity_t* ent,usercmd_t* cmd,const kja_k2_block& input,bool eligible){
    if(!ent||ent->s.number!=0||!ent->client||!cmd)return;
    kja_loadout load{};kja_get_loadout(&input,&load);
    if(!eligible||!kja::fresh(input)||input.player_owner!=KJA_OWNER_JA||input.combat_mode!=KJA_COMBAT_ACTION||
        kja_script_blocked(&input)||!kja_valid_loadout(&load)||ent->health<=0){channel.close();return;}
    if(!channel.open(false,GetTickCount64()))return;
    kja_mdui13s1::PadPacket packet{};
    if(!channel.read(packet)||!kja_mdui13s1::valid_pad(packet,kja::now(),kja::frequency(),input.frame,
        load.player_id,load.revision,kja_get_script(&input).epoch))return;
    // Keyboard owns a nonzero axis; no addition/normalization can increase its movement.
    if(cmd->forwardmove==0)cmd->forwardmove=static_cast<signed char>(packet.forward);
    if(cmd->rightmove==0)cmd->rightmove=static_cast<signed char>(packet.right);
}
}

#pragma once
#include "jkaswitch13s1_policy_v002.h"
// Called by the existing Com_Frame limiter. Does not mutate user cvars or sleep.
// No map cache: retain exactly the current world. Module/epoch changes still use
// the normal hash, fresh-load-token, reconciliation and spawn gates.
int KJA_Switch13S1WarmMsec(){
    if(!Cvar_Get("kja_jkaswitch13s1","1",0)->integer||!KJA_Hidden()||cls.state!=CA_ACTIVE)return 0;
    kja_k2_block k{};
    if(!mapping.read(k)||!kja::fresh(k)||k.player_owner!=KJA_OWNER_K2)return 0;
    static kja_mod::Mapping modules;kja_mod_status g{};
    if(!modules.open(false)||!kja_mod::read(modules.data->game,g)||!kja_mod::fresh(g.qpc)
        ||g.state!=KJA_MOD_READY||!memchr(g.map,0,sizeof(g.map)))return 0;
    const auto epoch=uint32_t(strtoul(Cvar_Get("kja_modrt_epoch","0",0)->string,nullptr,10));
    char current[64]{};Cvar_VariableStringBuffer("mapname",current,sizeof(current));
    const bool paired=epoch&&g.epoch==epoch&&!Q_stricmp(current,g.map);
    return kja_switch13s1::cadence(true,true,true,true,paired);
}

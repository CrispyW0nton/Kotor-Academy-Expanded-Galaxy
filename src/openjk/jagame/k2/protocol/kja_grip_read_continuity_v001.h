#pragma once
#include "kja_grip_GRIP01_v001.h"

namespace kja_grip {
// Continue only an already proven hold during one failed copy of an open mapping.
// Keep the regular bounds on both native clocks and require a recent same-world packet.
inline bool recent_hold_read_miss(const Host& last, bool read_miss, bool previously_coherent,
    bool usable, bool live_input, bool same_world, uint32_t previous_stop, uint64_t now, uint64_t frequency) {
    return read_miss && previously_coherent && usable && live_input && same_world &&
        !previous_stop && !last.stop_reason && last.f_held &&
        kja_npc::fresh(last.qpc,now,frequency) && kja_npc::fresh(last.f_qpc,now,frequency) &&
        now-last.qpc<=frequency*50/1000 && now-last.f_qpc<=frequency*50/1000;
}

inline bool same_dominion_hold(const Grant& last, uint32_t player, bool same_slot, bool holding,
    uint32_t revision, uint64_t effect) {
    return same_slot && holding && last.authorized && last.values.reserved[1]==0x314a4647u &&
        (((last.spell==9||last.spell==50)&&last.status==7)||
         (last.spell==32&&(last.status==7||last.status==10))||(last.spell==177&&last.status==15)) &&
        last.caster==player &&
        last.revision==revision && last.effect_id!=0 && last.effect_id==effect;
}
}

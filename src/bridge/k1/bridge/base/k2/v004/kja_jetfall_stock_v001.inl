// Included after the existing exact-EXE throw trace. The trace owns attribution.
#include "jetstate241_host_v001.h"
#include "jetstate241_equip_v001.h"

namespace kja_calo_host {
unsigned jetStatus(unsigned i, const kja_npc_grant& grant);
bool jetPowered(unsigned i, const kja_npc_grant& grant);
}

kja_jetfall::HitChannel jetstateNativeHits;

void jetstateSaberWound(uint32_t actor, uint32_t victim, uint32_t area, uint64_t contact) {
    const auto& state = combat_stream.state;
    if (!contact || actor != state.player_id || area != state.area_id || !(state.flags & KJA_CB_ENABLED) ||
        state.combat_mode != KJA_COMBAT_ACTION || GetCurrentThreadId() != game_thread)
        return;
    for (unsigned i = 0; i < state.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& target = state.entities[i];
        if (target.object_id != victim || !(target.flags & KJA_CB_ALIVE) || !target.generation) continue;
        if (jetstateNativeHits.accept(state.host_epoch, victim, target.generation, area, contact))
            log("JETSTATE241 saber host=%u area=%08x target=%08x gen=%u contact=%llu", state.host_epoch, area, victim,
                target.generation, static_cast<unsigned long long>(contact));
        return;
    }
}

void kjaJetfallStockWounded(const kja_throw_trace::Record& record, const kja_throw_trace::Hit& hit) {
    const auto& state = combat_stream.state;
    if (!(state.flags & KJA_CB_ENABLED) || state.combat_mode != KJA_COMBAT_ACTION || record.mode != KJA_COMBAT_ACTION ||
        record.caster != state.player_id || record.area != state.area_id || hit.creator != record.caster)
        return;
    jetstateSaberWound(record.caster, hit.target, record.area, hit.return_qpc);
}

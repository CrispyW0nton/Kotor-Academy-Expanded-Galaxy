#pragma once
#include "dominion_sample_v001.h"
#include "dominion_return_wire_v001.h"
#include "dominion_fresh_wire_v001.h"

namespace kja_grip::dominion_return {
struct Episode {
    uint32_t press=0, epoch=0, player=0, area=0, id=0, generation=0, owner=0;
    uint32_t revision=0, status=0, effectsRevision=0, spell=0;
    uint64_t effect=0, gripQpc=0;
    int entity=-1;
    bool waiting=false;
    kja_dominion_return_fresh262::Wait fresh{};

    void bind(const Host& h,const Grant& a,const kja_npc_grant& g,int ent) {
        const uint32_t proof=a.values.reserved[2];
        if (!kja_dominion_return::token(proof)) return;
        *this={proof,h.host_epoch,h.player_id,h.area_id,g.object_id,g.generation,g.owner_epoch,
            a.revision,a.status,a.effects_revision,a.spell,a.effect_id,h.qpc,ent,false};
    }

    bool sameGrant(const Host& h,const Grant& a,const kja_npc_grant& g,int ent) const {
        return press && epoch==h.host_epoch && player==h.player_id &&
            area==h.area_id && entity==ent && id==g.object_id && generation==g.generation &&
            owner==g.owner_epoch && a.caster==player && revision==a.revision && effect==a.effect_id &&
            spell==a.spell && status==a.status && effectsRevision==a.effects_revision && dominion_sample::native_grant(a);
    }

    bool matches(const Host& h,const Grant& a,const kja_npc_grant& g,int ent) const {
        return sameGrant(h,a,g,ent) && press==a.values.reserved[2];
    }

    bool newlyPublished(const Host& h,uint64_t current) const {
        return current && h.qpc>gripQpc;
    }
};

inline bool cap_reached(const Hold& hold,const Values& values,uint64_t nowMs) {
    return nowMs<hold.started || nowMs-hold.started>=values.hold_cap_ms;
}

inline bool opaque_timeout(const dominion_sample::Window& window,uint64_t current,
                           uint64_t now,uint64_t frequency,int sim) {
    return window.stamp && frequency && now>=window.stamp && sim>=window.sim &&
        (!current || current>window.stamp) &&
        (now-window.stamp>=frequency*dominion_sample::WallLimitMs/1000 ||
         int64_t(sim)-window.sim>=dominion_sample::SimLimitMs);
}
}

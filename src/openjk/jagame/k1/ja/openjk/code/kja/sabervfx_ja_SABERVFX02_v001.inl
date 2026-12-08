// Read-only player move snapshot, inside existing VFX TU. No new mapping.
#include "sabervfx_state_SABERVFX02_v001.h"
extern qboolean PM_KickMove(int move);
namespace saberfx02_ja {
static int last_scan=-1;static uint32_t epoch=0;
static void pulse(){
    if(!ready()||!(request.flags&kja_sabervfx02::request_flag)||request.revision!=loadout.revision){last_scan=-1;epoch=0;return;}
    if(epoch!=request.epoch){last_scan=-1;epoch=request.epoch;}
    if(last_scan>=0&&level.time>=last_scan&&level.time-last_scan<33)return;
    last_scan=level.time;
    auto* pl=&g_entities[0];if(!pl->inuse||!pl->client)return;
    const auto& ps=pl->client->ps;
    static_assert(LS_MOVE_MAX<1024,"SABERVFX02 move bit capacity");
    if(ps.saberMove<0||ps.saberMove>=LS_MOVE_MAX)return;
    unsigned mask=0;
    if(pl->health>0&&ps.weapon==WP_SABER)for(int s=0;s<2;++s){const auto& saber=ps.saber[s];
        for(int b=0;b<std::min(2,saber.numBlades);++b)if(saber.blade[b].active&&saber.blade[b].length>0)mask|=1u<<(2*s+b);}
    const bool flight=ps.saberInFlight!=0;
    const bool action=mask&&(flight||(PM_SaberInAttack(ps.saberMove)&&!PM_KickMove(ps.saberMove)&&ps.saberMove!=LS_HILT_BASH));
    const unsigned hand=kja_vfx_saber(loadout.right.weapon_class)?0:1;const auto& w=hand?loadout.left:loadout.right;
    if(!kja_vfx_saber(w.weapon_class))return;
    auto e=seed();e.kind=KJA_VFX_SWING;e.flags=hand?KJA_VFX_LEFT:0;
    e.item_id=w.object_id;e.base_item=w.base_item;e.weapon_class=w.weapon_class;
    e.reserved2=kja_sabervfx02::tag|unsigned(ps.saberMove)|(mask<<10)|
        (action?kja_sabervfx02::action_bit:0)|(flight?kja_sabervfx02::flight_bit:0);
    emit(e);
}
}

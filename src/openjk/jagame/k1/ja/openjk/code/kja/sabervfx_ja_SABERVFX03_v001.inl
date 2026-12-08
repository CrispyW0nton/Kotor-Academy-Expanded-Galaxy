// Included by the existing VFX TU, after its ready/seed/emit definitions.
#include "sabervfx_event_SABERVFX03_v001.h"
void KJA_SaberFx03(const kja_sabervfx03::Event& value){
    using namespace kja_sabervfx03;
    if(!ready()||!(request.flags&capability)||request.revision!=loadout.revision||
       !value.qpc||value.cause<heavy||value.cause>lock_break||
       (value.attacker!=loadout.player_id&&value.victim!=loadout.player_id))return;
    
    if(!kja_vfx::fresh(value.qpc))return;
    auto e=seed();e.kind=KJA_VFX_SWING;e.owner=value.attacker;e.item_id=value.victim;
    e.base_item=value.session;e.projectile=value.sequence?value.sequence:e.projectile;
    e.weapon_class=KJA_W_SABER;e.flags=value.point_known?KJA_VFX_ALT:0;
    e.reserved2=tag|value.cause|(value.color<<8);e.qpc=value.qpc;
    e.position={value.point[0],value.point[1],value.point[2]};
    emit(e);
}

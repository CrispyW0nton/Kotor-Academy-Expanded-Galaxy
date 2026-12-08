//  GPL-2.0-only. Included once after current BLASTER01 heat namespace.
//  This adapter never changes native damage, cadence, weapon geometry or FP pose.
#include "kja_charge_heat_GUNPLAY01_v002.h"
#include "kja_charge_feedback_GUNPLAY01_v002.h"
bool KJA_GunplayReadConfig(kja_charge_feedback::Config&);
void KJA_GunplayPublishStatus(const kja_charge_feedback::Status&);
bool KJA_GunplayAimEndpoint(gentity_t*,float(&)[3]);
namespace {
kja_fire_charge::Core gunplay01_charge;
bool gunplay01_was_enabled=false,gunplay01_charge_alt=false;
kja_charge_feedback::Config gunplay01_feedback_config{};unsigned gunplay01_hand=0;
bool gunplay01_authorized=false;int gunplay01_authorized_ms=-1;kja_fire_charge::Identity gunplay01_authorized_id{};
kja_fire_charge::Identity gunplay01_identity(){
    return {host.host_epoch,host.area_id,gear.player_id,gear.revision,
        gear.right.object_id,gear.left.object_id,gear.right.weapon_class,
        gear.left.weapon_class,modes02_selected()};
}
bool gunplay01_config_live(){
    kja_charge_feedback::Config next{};
    if(!KJA_GunplayReadConfig(next)||!kja_charge_feedback::valid(next,kja_cb::now(),kja_cb::frequency())||next.id!=gunplay01_identity())return false;
    if(next.session!=gunplay01_feedback_config.session){gunplay01_charge={};gunplay01_charge_alt=false;}
    gunplay01_feedback_config=next;return true;
}
unsigned gunplay01_predicted_hand(){
    if(gear.right.weapon_class==KJA_W_NONE)return 1;
    const auto& h=kja_blaster02_ja::hands;
    return kja_blaster02::dual(gear)&&h.initialized&&h.actor==gear.player_id&&h.revision==gear.revision&&h.epoch==host.host_epoch?(h.next&1u):0u;
}
void gunplay01_publish_inactive(){
    kja_charge_feedback::Status s{};s.session=gunplay01_feedback_config.session;s.qpc=kja_cb::now();s.id=gunplay01_identity();KJA_GunplayPublishStatus(s);
}
bool gunplay01_player(gentity_t* p){
    if(!p||!p->client||p->s.number!=0)return false;
    const auto& w=gear.right.weapon_class==KJA_W_NONE?gear.left:gear.right;
    return kja_blaster::ranged(w.weapon_class);
}
}
bool KJA_BlasterChargeEnabled(){return gi.cvar("kja_gunplay_charge01","0",0)->integer!=0;}
float KJA_BlasterRapidHeatMultiplier(){
    // The exact prior base is 2/3 heat (repeater/heavy); existing tier discounts
    // are bypassed only for this opt-in player Rapid mode. No damage change.
    const float f=gi.cvar("kja_gunplay_rapid_heat","1.5",0)->value;
    return std::isfinite(f)&&f>=1.f&&f<=4.f?f:1.5f;
}
void KJA_BlasterChargeCancel(){
    if(!gunplay01_charge.bound)return;
    gunplay01_charge.cancel();gunplay01_charge_alt=false;gunplay01_authorized=false;gunplay01_publish_inactive();modes02_holdStart=modes02_pendingCharge=0;modes02_held=false;
}
void KJA_BlasterChargeInput(gentity_t* actor,usercmd_t* cmd,int physical_buttons,bool allowed){
    const bool enabled=KJA_BlasterChargeEnabled();
    if(!enabled){if(gunplay01_was_enabled)KJA_BlasterChargeCancel();gunplay01_was_enabled=false;return;}
    gunplay01_was_enabled=true;
    if(!cmd||!actor||!actor->client||actor->s.number!=0){KJA_BlasterChargeCancel();return;}
    if(!gunplay01_player(actor)){KJA_BlasterChargeCancel();return;} // saber/melee input is untouched
    const bool physicalHeld=(physical_buttons&(BUTTON_ATTACK|BUTTON_ALT_ATTACK))!=0;
    inputAlt=(physical_buttons&BUTTON_ALT_ATTACK)!=0;inputTime=level.time;modes02_held=physicalHeld;
    kja_fire_charge::Input in{};in.id=gunplay01_identity();in.ms=level.time;in.down=physicalHeld;
    in.allowed=gunplay01_config_live()&&allowed&&blasterReady()&&gunplay01_player(actor)&&actor->health>0;
    in.can_fire=kja_heat_ja::can_fire();
    in.weapon_ready=actor->client->ps.weapon!=WP_NONE&&actor->client->ps.weaponTime<=0&&actor->client->fireDelay<=0;
    const auto out=gunplay01_charge.step(in);
    if(gi.cvar("kja_blaster13j_trace","1",0)->integer){
        static int lm=-1,lt=-100000;const int mask=(physicalHeld?1:0)|(in.allowed?2:0)|(in.can_fire?4:0)|(in.weapon_ready?8:0)|(out.attack?16:0)|(out.holding?32:0);
        if(mask!=lm&&(physicalHeld||out.attack||out.stopped)&&level.time-lt>=250){lm=mask;lt=level.time;
            gi.Printf("BLASTER13J JA trigger actor=%08x rev=%u mode=%u down=%d allowed=%d heat=%d weapon_ready=%d attack=%d holding=%d\n",
                in.id.actor,in.id.revision,in.id.mode,int(physicalHeld),int(in.allowed),int(in.can_fire),int(in.weapon_ready),int(out.attack),int(out.holding));}}
    gunplay01_authorized=out.attack;gunplay01_authorized_ms=level.time;gunplay01_authorized_id=in.id;
    if(out.started){gunplay01_charge_alt=inputAlt;gunplay01_hand=gunplay01_predicted_hand();}
    if(out.holding||(out.attack&&kja_fire_charge::charged(in.id.mode)))inputAlt=gunplay01_charge_alt;
    // Consume native stock alt-charge/zoom only after INPUT02 has decided drawn.
    cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
    if(out.attack)cmd->buttons|=BUTTON_ATTACK;
    if(cg.zoomMode==2){cg.zoomMode=0;cg.zoomLocked=qfalse;}
    if(out.started||out.stopped){
        gi.Printf("GUNPLAY01 %s actor=%08x rev=%u mode=%u episode=%u level=%u elapsed_ms=%u release=%d\n",
            out.started?"start":"stop",in.id.actor,in.id.revision,in.id.mode,out.episode,out.level,out.elapsed_ms,int(out.attack));
    }
    kja_charge_feedback::Status feedback{};feedback.session=gunplay01_feedback_config.session;feedback.qpc=kja_cb::now();feedback.id=in.id;
    feedback.active=out.holding?1u:0u;feedback.episode=out.episode;feedback.level=out.level;feedback.elapsed_ms=out.elapsed_ms;
    feedback.hand=gunplay01_hand;feedback.item=gunplay01_hand?in.id.left:in.id.right;
    if(out.holding&&in.id.mode==kja_fire_charge::Sniper)feedback.endpoint_valid=KJA_GunplayAimEndpoint(actor,feedback.endpoint_m)?1u:0u;
    KJA_GunplayPublishStatus(feedback); // presentation can never generate a shot

}
bool KJA_BlasterChargeAllow(gentity_t* actor){
    if(!actor||actor->s.number!=0)return true;
    if(!actor->client)return false;
    switch(actor->client->ps.weapon){
        case WP_BLASTER_PISTOL:case WP_BRYAR_PISTOL:case WP_BLASTER:case WP_REPEATER:case WP_DISRUPTOR:break;
        default:return true; // saber/melee/temporary grenade route stays native
    }
    // Final native ranged gate also rejects queued fire with charge01=0.
    if(!kja_heat_ja::can_fire()){kja_heat_ja::dry(actor);return false;}
    if(!KJA_BlasterChargeEnabled())return true;
    if(!gunplay01_player(actor))return false; // stale queued native blaster after loss/swap is not authorized
    if(!gunplay01_config_live()||!blasterReady()||!kja_heat_ja::can_fire()||actor->health<=0||KJA_NpcHeld(actor)||KJA_NpcFrozen(actor))return false;
    const auto id=gunplay01_identity();
    if(!gunplay01_authorized||gunplay01_authorized_ms!=level.time||gunplay01_authorized_id!=id)return false;
    return !kja_fire_charge::charged(id.mode)||(gunplay01_hand==gunplay01_predicted_hand()&&gunplay01_charge.peek(id,level.time));
}
bool KJA_BlasterChargeTake(gentity_t* actor){
    if(!gunplay01_player(actor))return true;
    const auto id=gunplay01_identity();
    if(!kja_fire_charge::charged(id.mode))return true;
    uint32_t chargeLevel=0;if(!gunplay01_charge.take(id,level.time,chargeLevel))return false;
    modes02_pendingCharge=int(chargeLevel);return true;
}

namespace {
kja_charge_heat::Tune gunplay01_heat_tune(){
    kja_charge_heat::Tune t;
    t.power_shot_multiplier=gi.cvar("kja_gunplay_power_heat","7",0)->value;
    if(!t.valid())t.power_shot_multiplier=7.f;
    t.suspend_power_cooling_while_charging=gi.cvar("kja_gunplay_power_hold_hot","1",0)->integer!=0;
    return t;
}
}
float KJA_BlasterPowerHeatMultiplier(){return kja_charge_heat::accepted_power_multiplier(gunplay01_heat_tune());}
float KJA_BlasterChargeCoolingDelta(float dt){
    if(!KJA_BlasterChargeEnabled())return dt;
    return kja_charge_heat::cooling_delta(dt,gunplay01_heat_tune(),modes02_selected()==kja_fire_charge::Power,
        blasterReady()&&gunplay01_charge.id==gunplay01_identity(),gunplay01_charge.holding,
        !kja_heat_ja::can_fire());
}

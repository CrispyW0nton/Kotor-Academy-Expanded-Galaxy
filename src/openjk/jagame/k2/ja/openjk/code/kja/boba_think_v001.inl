//  SPDX-License-Identifier: GPL-2.0-only
//  Entered only inside NPC_RunBehavior's SetNPCGlobals scope, on the SP game thread.
bool KJA_BobaThink(gentity_t* e,usercmd_t* cmd,bool cinematic) {
    const int i=slotIndex(e);
    if (i<0 || !e->NPC || NPC!=e || NPCInfo!=e->NPC || client!=e->client || cmd!=&ucmd) return false;
    auto& s=slots[i];
    auto& b=s.calo;
    if (!cinematic && KJA_JetstateAttackLocked(e)) {
        cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
        cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
        return true;
    }
    kja_calo::Host host{};
    const bool hasPermit=caloRead(i,s,host);
    if (b.compbh50Flight || (hasPermit && (host.ready&kja_calo::compbh50Permit))) return false;
    const bool partyHunter=hasPermit && (host.ready&0x0800u)!=0;
    if (cinematic || !live(s) || s.state!=KJA_NPC_JA_ACTIVE || (kja_companion::ally(s.grant) && (!partyHunter || k2.reserved[1])) ||
        kja_e07::machine(s.grant) || !jetEligible(s) || caloDisabled(s,e) ||
        !hasPermit || !bobaflight139::permitted(host.ready,caloCarrier(s)) ||
        ((KJA_RangedAI01GrenadePreparing(e) || KJA_RangedAI02KitBusy(e)) &&
         !(b.bobaMotor && jetThermalCommit(s,e)))) {
        if (b.combat162.thoughtAt>=0) {
            b.combat162={};
            b.fireArmed=false;
            if (b.action==kja_calo::Hover || b.kitAttack!=kja_calo::None) caloFinish(s,620);
        }
        return false;
    }
    unsigned id=0,gen=0;
    vec3_t aim;
    if (!hunterTarget(e,id,gen,aim)) {
        auto* foe=KJA_CompEnemyFor(e);
        if (foe && KJA_CompOpponents(e,foe) && KJA_StealthAllows(e,foe)) G_SetEnemy(e,foe);
        if (!hunterTarget(e,id,gen,aim)) { b.combat162={}; b.fireArmed=false; return false; }
    }
    auto& c=b.combat162;
    vec3_t eyes;
    trace_t sight{};
    CalcEntitySpot(e,SPOT_HEAD_LEAN,eyes);
    gi.trace(&sight,eyes,nullptr,nullptr,e->enemy->currentOrigin,e->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
    const bool visible=!sight.startsolid && !sight.allsolid && sight.entityNum==e->enemy->s.number;
    const bool changed=boba162::update(c,id,gen,level.time,visible);
    const float distance=Distance(e->currentOrigin,e->enemy->currentOrigin);
    using namespace kja_bhkitbeta;
    const unsigned gear=bobaflight139::packed(host.ready)?capabilities(host.ready):namedGear(host.ready);
    const float range=metres>0.f ? distance/metres : 0.f;
    const bool canFlame=(gear&flame) && level.time>=b.betaRearm[0] && inRange(rules[0],range);
    // Use the fitted wrist projectile and the live carrier hull for splash clearance.
    const float hull=std::max({std::fabs(e->mins[0]),std::fabs(e->mins[1]),std::fabs(e->maxs[0]),std::fabs(e->maxs[1])});
    const bool missileClear=hunter_space::clearOfSplash(distance,metres,hull,kja_calo::RocketRadius);
    const bool bendak=bendakType(s.grant.npc_type);
    const bool canRocket=(gear&rocket) && level.time>=b.betaRearm[1] && missileClear &&
        inRange(actionRule(rules[1],bendak),range);
    const unsigned tacticOptions=gear | (canFlame?1u<<30:0u) | (canRocket?1u<<31:0u);
    // Stock checks this timer each think. Target, band and equipment changes
    // invalidate it immediately, so a distant missile tell cannot move to a companion.
    const bool close=distance<128.f;
    if (changed || c.selectedUntil==0 || TIMER_Done(e,"kja162Tactics") ||
        close!=b.close162 || tacticOptions!=b.gear162 ||
        (c.tactic==boba162::Tactic::flame && !canFlame) ||
        (c.tactic==boba162::Tactic::missile && !canRocket)) {
        const int roll=Q_irand(0,std::clamp(int(k2.player.spskill)+1,1,3));
        c.tactic=boba162::select(distance,boba162::recent(c,level.time),canFlame,canRocket,bendak && canRocket ? 1 : roll);
        c.selectedUntil=Q_irand(8000,15000);
        TIMER_Set(e,"kja162Tactics",c.selectedUntil);
        b.close162=close;
        b.gear162=tacticOptions;
    }
    const bool blade=s.grant.right.weapon_class==KJA_W_MELEE ||
                     s.grant.right.weapon_class==KJA_W_MELEE_STAFF;
    // Give the native blade owner a grounded exchange before the existing pack escape.
    const bool plantedBlade=bendak && blade && visible && range<=2.5f && !b.bobaMotor &&
        bobaPlanted(e,e->currentOrigin);
    if (!plantedBlade) c.bladeContactAt=-1;
    else if (c.bladeContactAt<0) c.bladeContactAt=level.time;
    const bool bladeWindow=plantedBlade && level.time-c.bladeContactAt<1800;
    const bool previousEscape=c.bladeEscape;
    c.bladeEscape=(!bladeWindow || previousEscape) && jettravel243::bladeDisengage(bobaflight139::packed(host.ready) &&
        bobaflight139::permitted(host.ready,false),blade,visible,range,c.bladeEscape);
    if (c.bladeEscape && !previousEscape) {
        c.station={}; c.planAt=c.escapePlanAt=0; c.escapeLanded=false;
        gi.Printf("JETTRAVEL243 blade_escape actor=%08x gen=%u target=%08x range=%.2f\n",s.id,s.generation,id,range);
    }
    c.disengage=c.bladeEscape || s.jetFlight.stun.active(id,gen,level.time);
    c.retreat=c.disengage || (close && c.tactic!=boba162::Tactic::flame);
    c.fire=visible && !c.disengage && level.time>=s.jetFlight.stunOfferUntil &&
        boba162::fireDecide(c.tactic,e->s.weapon!=WP_NONE || (gear&abilities),
        level.time>=b.fireAt,boba162::recent(c,level.time),missileClear);
    const bool grounded=std::isfinite(metres) && metres>0.f && bobaPlanted(e,e->currentOrigin);
    const bool busy=b.action!=kja_calo::None || b.kitAttack!=kja_calo::None ||
        b.pulseLeft || b.pull.stamp || b.kitRocketUntil || b.kitCatchToken ||
        b.kitHit.stamp!=b.kitImpactAck || level.time<s.jetFlight.stunOfferUntil ||
        level.time<b.recoverAt || e->client->ps.weaponTime>0;
    c.draw=jetstate241::draw(range,(e->enemy->currentOrigin[2]-e->currentOrigin[2])/
        (grounded?metres:1.f),grounded,busy,blade,(c.disengage && !c.bladeEscape) || !visible ||
        (c.bladeEscape && (c.escapeLanded || range>=5.5f)));
    if (!blade && (c.tactic==boba162::Tactic::flame || !kja_blaster::ranged(s.grant.right.weapon_class)))
        c.draw=jetstate241::Draw::none;
    const int choice=c.disengage?4:c.draw==jetstate241::Draw::blade?5:
        c.retreat?3:static_cast<int>(c.tactic);
    if (changed || c.lastChoice!=choice) {
        gi.Printf("JETSTATE241 tactic host=%u actor=%08x gen=%u epoch=%u target=%08x tgen=%u choice=%d range_m=%.2f visible=%d\n",
                  k2.host_epoch,s.id,s.generation,s.epoch,id,gen,choice,range,int(visible));
        c.lastChoice=choice;
    }
    if (grounded && !busy && !c.bladeEscape && c.retreat &&
        (c.disengage || (visible && !blade && c.draw!=jetstate241::Draw::blade)) &&
        bobaGroundRetreat(e,cmd)) return true;
    if (!b.bobaMotor && e->s.weapon==WP_SABER) return false;
    const bool controlsWeapon=s.grant.right.weapon_class==KJA_W_PISTOL || b.action==kja_calo::Hover;
    if (controlsWeapon) {
        hunterFace(e,cmd);
        cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
    }

    // With the target occluded, return grounded pursuit to the carrier.
    return controlsWeapon && (visible || b.action==kja_calo::Hover);
}

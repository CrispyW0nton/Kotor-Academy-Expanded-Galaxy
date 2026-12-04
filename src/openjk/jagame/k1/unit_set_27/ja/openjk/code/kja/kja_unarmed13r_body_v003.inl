// Included by kja_npc_ENEMY01_v002_STEALTH01_v005.cpp at the ENEMY03 command seam.
int KJA_Unarmed13RTier(const gentity_t* e){
    if(!unarmed13r||!unarmed13r->integer||!usable||!e||!e->client||!e->NPC)return -1;
    const int i=slotIndex(e);if(i<0)return -1;const auto& g=slots[i].grant;
    if(kja_companion::ally(g)||!kja_enemy03::valid(g)||!kja_enemy03::empty(g.right)||!kja_enemy03::empty(g.left)
        ||(g.flags&KJA_NPC_G_TRANSFORM_ONLY))return -1;
    return kja_unarmed13r::tier(g);
}
extern qboolean PM_HasAnimation(gentity_t*,int);
extern qboolean PM_LockedAnim(int);
extern qboolean PM_InOnGroundAnim(playerState_t*);
extern qboolean G_StandardHumanoid(gentity_t*);

bool KJA_Martial294Profile(const gentity_t* e) {
    const int i=slotIndex(e);
    return i>=0 && kja_unarmed13r::trained294(slots[i].grant);
}
static bool martial294Ready(gentity_t* e,gentity_t* target,const Slot& s) {
    if (!jetJka || !KJA_CombatActive() || KJA_Unarmed13RTier(e)<0 || !target ||
        target!=&g_entities[0] || e->enemy!=target || !target->inuse || !target->client ||
        target->health<=1 || s.grant.hp<=1 || s.grant.state==KJA_NPC_HOLD ||
        !G_StandardHumanoid(e) || s.held || s.frozen || KJA_NpcHeld(e) || KJA_NpcFrozen(e) ||
        KJA_SaberNonBlocking(target) || KJA_NpcFrozen(target) || kja_echani::stand_down(s.grant) ||
        e->NPC->behaviorState==BS_CINEMATIC || e->NPC->tempBehavior==BS_CINEMATIC ||
        e->client->ps.weapon!=WP_MELEE || e->client->ps.pm_type!=PM_NORMAL ||
        PM_InKnockDown(&e->client->ps) || PM_PainAnim(e->client->ps.torsoAnim) ||
        PM_InRoll(&target->client->ps) || PM_InOnGroundAnim(&target->client->ps) ||
        target->client->ps.pm_type!=PM_NORMAL || !KJA_CompOpponents(e,target) || !KJA_StealthAllows(e,target))
        return false;
    const float reach=e->maxs[0]+target->maxs[0]+24.f;
    return DistanceSquared(e->currentOrigin,target->currentOrigin)<reach*reach;
}
bool KJA_Martial294PairLive(gentity_t* e,gentity_t* target) {
    const int i=slotIndex(e);
    return i>=0 && martial294Ready(e,target,slots[i]) &&
        slots[i].plan294.drop==slots[i].grant.hp_drop_sequence &&
        slots[i].grant.hp>=slots[i].plan294.hp;
}
// Recheck the issued command at the actual hit, including the original target and native HP sample.
bool KJA_Martial294Contact(gentity_t* e,gentity_t* target,int move) {
    using namespace kja_unarmed13r;
    const int i=slotIndex(e);
    if (i<0 || !KJA_Martial294Profile(e)) return false;
    const Slot& s=slots[i]; const auto& p=s.plan294;
    return int(p.strike)==move && live294(p,level.time) && martial294Ready(e,target,s) &&
        same294(p,k2.player_id,s.epoch,s.grant.loadout_revision,s.grant.hp_drop_sequence,s.grant.hp) &&
        (e->painDebounceTime<=level.time || (move==Grab294 && e->client->ps.torsoAnim==BOTH_KYLE_GRAB &&
            e->painDebounceTime==TIMER_Get(e,"martial294ReachPain")));
}
int KJA_Martial294GripDirection(gentity_t* e) {
    const int i=slotIndex(e);
    return i<0?0:slots[i].plan294.gripDirection;
}
bool KJA_Martial294Unspent(gentity_t* e) {
    const int i=slotIndex(e);
    return i>=0 && !slots[i].plan294.spent;
}
void KJA_Martial294Spend(gentity_t* e) {
    const int i=slotIndex(e);
    if (i>=0) slots[i].plan294.spent=true;
}
static void martial294Cmd(gentity_t* e,usercmd_t* cmd,Slot& s,int tier,bool blocked,bool ready) {
    using namespace kja_unarmed13r;
    auto& p=s.plan294; auto& ps=e->client->ps; auto* target=e->enemy;
    const int now=level.time;
    const bool same=same294(p,k2.player_id,s.epoch,s.grant.loadout_revision,s.grant.hp_drop_sequence,s.grant.hp);
    if (blocked || !martial294Ready(e,target,s) || ((p.sentAt>=0 || p.tellAt>=0) && !same)) {
        // An accepted PM_TryGrab owns its pain debounce until the end of the reach.
        if (p.sentAt>=0 && p.strike==Grab294 && KJA_Martial294Contact(e,target,Grab294)) return;
        p.tellAt=p.sentAt=-1; p.beat=0; return;
    }
    if (p.sentAt>=0 && now<p.sentAt) { p={}; return; }
    if (p.tellAt<0) {
        if (!ready || now<p.next || !TIMER_Done(target,"martial294Spacing") ||
            PM_LockedAnim(ps.torsoAnim) || PM_LockedAnim(ps.legsAnim) ||
            !PM_HasAnimation(e,BOTH_GESTURE1)) return;
        p.strike=beat294(tier,p.beat);
        p.sentAt=-1; p.tellAt=now; p.player=k2.player_id; p.epoch=s.epoch;
        p.revision=s.grant.loadout_revision; p.hp=s.grant.hp; p.drop=s.grant.hp_drop_sequence;
        NPC_SetAnim(e,SETANIM_TORSO,BOTH_GESTURE1,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD|SETANIM_FLAG_RESTART);
        if (ps.torsoAnim!=BOTH_GESTURE1) {p.tellAt=-1;return;}
        ps.torsoAnimTimer=tell294(p.strike)+181;
        TIMER_Set(target,"martial294Spacing",tell294(p.strike)+181);
        gi.Printf("UNARMED294 tell id=%08x player=%08x move=%d ms=%d\n",s.id,p.player,int(p.strike),tell294(p.strike));
    }
    cmd->forwardmove=cmd->rightmove=0;
    if (!ready || ps.torsoAnim!=BOTH_GESTURE1 || now<p.tellAt || now-p.tellAt>tell294(p.strike)+180) {
        p.tellAt=-1; p.beat=0; return;
    }
    if (!release294(p,now)) return;
    ps.torsoAnimTimer=0;
    p.sentAt=now; p.spent=false; p.tellAt=-1; ++p.beat;
    TIMER_Set(e,"martial294Strike",contact294(p.strike));
    // Two attacks form a phrase. Other trained attackers share this victim's recovery.
    const int spacing=p.strike==Grab294 ? contact294(Grab294)+verdict294+pair294+immune294 :
        ((p.beat%2)==0 ? 1350 : 620);
    p.next=now+spacing;
    TIMER_Set(target,"martial294Spacing",spacing);
    ps.pm_flags&=~(PMF_ATTACK_HELD|PMF_ALT_ATTACK_HELD);
    if (p.strike==Jab294) cmd->buttons|=BUTTON_ATTACK;
    else if (p.strike==Kick294) cmd->buttons|=BUTTON_ALT_ATTACK;
    else {
        p.gripDirection=grip294(p.grips++);
        cmd->buttons|=BUTTON_ATTACK|BUTTON_ALT_ATTACK;
    }
}
extern bool KJA_UnarmPairLive(const gentity_t*); // UNARMPAIR356, unit 180
bool KJA_Unarmed13RCmd(gentity_t* e,usercmd_t* cmd){
    if(cmd&&KJA_UnarmPairLive(e)){ // held in the player's special: no attack, no step
        const int held=slotIndex(e);if(held>=0){slots[held].plan294.tellAt=slots[held].plan294.sentAt=-1;slots[held].plan294.beat=0;}
        cmd->buttons=0;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;return true;
    }
    const int tier=KJA_Unarmed13RTier(e);if(tier<0||!cmd)return false;
    Slot& s=slots[slotIndex(e)];auto& ps=e->client->ps;
    cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_USE_FORCE|BUTTON_FORCEGRIP|BUTTON_FORCE_LIGHTNING|BUTTON_FORCE_DRAIN);
    cmd->upmove=0;ps.forceJumpCharge=0;
    const bool script=e->NPC->behaviorState==BS_CINEMATIC||e->NPC->tempBehavior==BS_CINEMATIC;
    const bool yielding=kja_echani::stand_down(s.grant);
    const bool blocked=script||yielding||s.frozen||s.held||PM_InKnockDown(&ps)||PM_PainAnim(ps.torsoAnim)
        ||ps.pm_type==PM_FREEZE||KJA_NpcHeld(e)||KJA_NpcFrozen(e)||e->painDebounceTime>level.time;
    if (KJA_Martial294Profile(e) && (e->enemy==&g_entities[0] || s.plan294.tellAt>=0 || s.plan294.sentAt>=0)) {
        martial294Cmd(e,cmd,s,tier,blocked,ps.weaponTime<=0 && e->client->fireDelay<=0 && !PM_KickingAnim(ps.torsoAnim));
        if (blocked) {cmd->buttons=0;cmd->forwardmove=cmd->rightmove=0;}
        return true;
    }
    if(blocked){
        s.martial.strike=0;cmd->buttons=0;cmd->forwardmove=cmd->rightmove=0;
        if(yielding&&!s.echaniDown){s.echaniDown=true;gi.Printf("UNARMED13R yield id=%08x reason=echani_story_floor\n",s.id);}
        return true;
    }
    if(s.echaniDown){s.echaniDown=false;gi.Printf("UNARMED13R resume id=%08x reason=story_resumed\n",s.id);}
    gentity_t* target=e->enemy;
    const bool opponent=target&&target->inuse&&target->health>0&&target->client&&KJA_CompOpponents(e,target)&&KJA_StealthAllows(e,target);
    const float reach=opponent?e->maxs[0]+target->maxs[0]+24.f:0.f;
    const bool inRange=opponent&&DistanceSquared(e->currentOrigin,target->currentOrigin)<reach*reach;
    const bool incoming=opponent&&(PM_SaberInAttack(target->client->ps.saberMove)||target->client->ps.weaponTime>0);
    const bool ready=ps.weaponTime<=0&&e->client->fireDelay<=0&&!PM_KickingAnim(ps.torsoAnim);
    const auto move=kja_unarmed13r::choose(s.martial,tier,level.time,ready,false,inRange,
        target?target->s.number:-1,incoming,ps.groundEntityNum==ENTITYNUM_NONE);
    if(move==kja_unarmed13r::Wait)return true;
    if(move==kja_unarmed13r::Counter){
        // A counter evade uses ordinary collision-checked jumping. No Force rank, invulnerability or auto-hit.
        cmd->rightmove=static_cast<signed char>((s.martial.strike&1)?80:-80);
        cmd->forwardmove=0;
        vec3_t angles={0,ps.viewangles[YAW],0},right,side,down;AngleVectors(angles,nullptr,right,nullptr);
        VectorMA(e->currentOrigin,cmd->rightmove>0?24.f:-24.f,right,side);VectorCopy(side,down);down[2]-=48.f;
        trace_t path,floor;gi.trace(&path,e->currentOrigin,e->mins,e->maxs,side,e->s.number,MASK_NPCSOLID,G2_NOCOLLIDE,0);
        gi.trace(&floor,side,e->mins,e->maxs,down,e->s.number,MASK_NPCSOLID,G2_NOCOLLIDE,0);
        const bool supported=!path.startsolid&&!path.allsolid&&path.fraction>=1.f&&!floor.startsolid&&!floor.allsolid
            &&floor.fraction<1.f&&floor.plane.normal[2]>.7f&&floor.entityNum==ENTITYNUM_WORLD;
        if(ps.groundEntityNum!=ENTITYNUM_NONE&&supported)cmd->upmove=127;
        else {cmd->buttons|=BUTTON_ALT_ATTACK;cmd->rightmove=0;cmd->forwardmove=127;}
    }else if(move==kja_unarmed13r::Kick||move==kja_unarmed13r::AirKick){
        cmd->buttons|=BUTTON_ALT_ATTACK;cmd->rightmove=0;cmd->forwardmove=127;
    }else if(move==kja_unarmed13r::MultiKick){
        // Native PM_CheckKick chooses the supported multi-kick from actual nearby opponents.
        cmd->buttons|=BUTTON_ALT_ATTACK;cmd->rightmove=cmd->forwardmove=0;
    }else cmd->buttons|=BUTTON_ATTACK;
    // Button pulses are edge-triggered; clearing held bits only on this granted NPC leaves player input alone.
    ps.pm_flags&=~(PMF_ATTACK_HELD|PMF_ALT_ATTACK_HELD);
    if(s.martialMove!=int(move)){s.martialMove=int(move);
        gi.Printf("UNARMED13R move id=%08x tier=%d move=%d K2_rolls=1\n",s.id,tier,int(move));}
    return true;
}

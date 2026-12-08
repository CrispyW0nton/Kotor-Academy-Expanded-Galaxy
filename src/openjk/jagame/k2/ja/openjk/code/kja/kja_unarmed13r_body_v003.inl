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
extern bool KJA_UnarmPairLive(const gentity_t*); // Unit 180
// Hostile pose-mapped ENEMY03 only. Native Pmove executes these commands.
namespace melee53 {
enum Bit : uint32_t { Third=1u<<23, Combo=1u<<24, Guard=1u<<25, Evade=1u<<26, Punish=1u<<27,
    Retreat=1u<<28, Circle=1u<<29, Sprint=1u<<30, Tagged=1u<<31 };
enum Event { Stock, Paused, Busy, Chase, Orbit, OrbitWall, Dodge, DodgeWall, Brace, Parried,
    Withdraw, WithdrawWall, ResetBeat, Pulse, Accepted, Rejected, Recovery, Turn, Step, Count };
struct State {
    uint32_t id=0,gen=0,epoch=0,rev=0,player=0,blocks=0,swingSerial=0;
    int tick=-1,logAt[Count]{},side=1,orbitUntil=0,retreatUntil=0,evadeUntil=0,guardUntil=0,oldBlock=-1;
    int swingAt=0,swingHp=0,whiffUntil=0,issuedAt=-1,next=0,beat=0,limit=0,phrase=0;
    bool engaged=false,low=false,playerSwing=false,miss=false,reacted=false,reply=false,ending=false;
};
static State states[KJA_NPC_SLOTS];
static bool note(const Slot& s,State& m,Event event,const char* why,bool owns,float dist=0.f){
    if(level.time>=m.logAt[event]){
        m.logAt[event]=level.time+350;
        gi.Printf("MELEE53 ja id=%08x ep=%u reason=%s own=%d class=%u beat=%d/%d dist=%.2f hp=%d/%d native_blocks=%u\n",
            s.id,s.epoch,why,int(owns),s.grant.right.weapon_class,m.beat,m.limit,double(dist),s.grant.hp,s.grant.max_hp,s.naturalBlocks);
    }
    return owns;
}
static void unguard(playerState_t& ps,State& m){
    if(m.oldBlock>=0&&ps.saberMove==LS_READY&&ps.saberBlocking==BLK_WIDE)ps.saberBlocking=m.oldBlock;
    m.oldBlock=-1;m.guardUntil=0;
}
static void clearPhrase(State& m){m.beat=0;m.issuedAt=-1;m.reply=false;m.ending=false;}
static bool attack(const playerState_t& ps){
    return (ps.weapon==WP_SABER&&(PM_SaberInAttack(ps.saberMove)||
               (ps.saberMove>=LS_S_TL2BR&&ps.saberMove<=LS_S_T2B)||
               (ps.torsoAnimTimer>0&&PM_SaberInSpecialAttack(ps.torsoAnim))))||
           (ps.weapon==WP_MELEE&&ps.torsoAnimTimer>0&&
               (ps.torsoAnim==BOTH_MELEE1||ps.torsoAnim==BOTH_MELEE2||PM_KickingAnim(ps.torsoAnim)));
}
static bool lineTo(gentity_t* e,gentity_t* target){
    vec3_t a,b;
    VectorCopy(e->currentOrigin,a);a[2]+=e->client->ps.viewheight;
    VectorCopy(target->currentOrigin,b);b[2]+=target->client->ps.viewheight;
    trace_t trace;gi.trace(&trace,a,nullptr,nullptr,b,e->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
    return !trace.startsolid&&!trace.allsolid&&(trace.fraction==1.f||trace.entityNum==target->s.number);
}
static bool move(gentity_t* e,usercmd_t* cmd,const vec3_t f,const vec3_t r,int forward,int side,bool walk){
    // Probe the exact command direction with the existing NPC hull + ground policy before replacing nav.
    vec3_t delta,next,landed;VectorScale(f,float(forward),delta);VectorMA(delta,float(side),r,delta);
    if(VectorNormalize(delta)<=0)return false;
    VectorMA(e->currentOrigin,walk?24.f:40.f,delta,next);
    if(!trooperStep(e,next,landed))return false;
    cmd->forwardmove=static_cast<signed char>(forward);cmd->rightmove=static_cast<signed char>(side);
    if(walk)cmd->buttons|=BUTTON_WALKING;else cmd->buttons&=~BUTTON_WALKING;
    return true;
}
static bool command(gentity_t* e,usercmd_t* cmd,int i){
    if(i<0||!cmd)return false;
    const Slot& s=slots[i];const auto& g=s.grant;auto& ps=e->client->ps;
    State& m=states[i];const int now=level.time;
    if(m.id!=s.id||m.gen!=s.generation||m.epoch!=s.epoch||m.rev!=g.loadout_revision||
       m.player!=k2.player_id||now<m.tick||now-m.tick>1000){
        // A different slot incarnation must never restore an old block onto this actor.
        if(m.id==s.id&&m.gen==s.generation&&m.epoch==s.epoch&&m.rev==g.loadout_revision)unguard(ps,m);
        m={};m.id=s.id;m.gen=s.generation;m.epoch=s.epoch;m.rev=g.loadout_revision;m.player=k2.player_id;
        m.side=(s.id&1u)?1:-1;
    }
    m.tick=now;
    const uint32_t w=g.reserved[3];
    const bool enrolled=(g.flags&0x10000000u)&&(w&Tagged)&&kja_enemy03::valid(g);
    if(!enrolled||g.state!=KJA_NPC_OWNED||!jetJka||!KJA_CombatActive()||
       kja_echani::duel(g)||kja_companion::ally(g)||!(g.flags&KJA_NPC_G_POSE_MAP)||(g.flags&KJA_NPC_G_TRANSFORM_ONLY)||
       (ps.weapon!=WP_SABER&&ps.weapon!=WP_MELEE)||!G_StandardHumanoid(e)||
       (ps.weapon==WP_MELEE&&KJA_Unarmed13RTier(e)>0)){
        unguard(ps,m);clearPhrase(m);m.engaged=m.playerSwing=false;m.whiffUntil=0;
        if(enrolled)return note(s,m,Stock,"protected_or_inactive",false);
        return false;
    }
    gentity_t* target=e->enemy;
    if(target!=&g_entities[0]||!target->inuse||!target->client||target->health<=0||
       !KJA_CompOpponents(e,target)||!KJA_StealthAllows(e,target)){
        unguard(ps,m);clearPhrase(m);m.engaged=m.playerSwing=false;m.whiffUntil=0;
        return note(s,m,Stock,"stock_target",false);
    }
    if(m.oldBlock>=0&&s.naturalBlocks!=m.blocks){
        m.blocks=s.naturalBlocks;note(s,m,Parried,"parry_native",true);
    }
    if(now>=m.guardUntil||ps.saberMove!=LS_READY)unguard(ps,m);
    if(s.frozen||s.held||g.hp<=0||ps.pm_type!=PM_NORMAL||PM_InKnockDown(&ps)||PM_InRoll(&ps)||
       PM_InOnGroundAnim(&ps)||KJA_NpcHeld(e)||KJA_NpcFrozen(e)||
       (g.effects&(KJA_NPC_E_KNOCKDOWN|KJA_NPC_E_HELPLESS|KJA_NPC_E_FEARED))||
       e->NPC->behaviorState==BS_CINEMATIC||e->NPC->tempBehavior==BS_CINEMATIC){
        unguard(ps,m);clearPhrase(m);m.engaged=m.playerSwing=false;m.whiffUntil=m.evadeUntil=m.retreatUntil=0;
        // Native roll/knockdown timer and scripted motion remain stock; never originate a strike here.
        cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
        return note(s,m,Paused,"interrupt",false);
    }
    cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_USE_FORCE|BUTTON_FORCEGRIP|BUTTON_FORCE_LIGHTNING|BUTTON_FORCE_DRAIN);
    cmd->upmove=0;ps.forceJumpCharge=0;e->NPC->scriptFlags&=~SCF_NAV_CAN_JUMP;
    const int orbitMs=int((w>>8)&31u)*50,recovery=int((w>>13)&31u)*50;
    const float reach=.75f+float((w>>3)&31u)*.05f;
    const auto& tp=target->client->ps;
    const bool armed=ps.weapon==WP_SABER;
    if(reach<.75f||reach>2.31f||orbitMs<150||recovery<250)return note(s,m,Stock,"invalid_extension",false);
    vec3_t dir,flat,angles,f,r;
    VectorSubtract(target->currentOrigin,e->currentOrigin,dir);VectorCopy(dir,flat);flat[2]=0.f;
    const float dist=VectorNormalize(flat)/metres;
    const bool closeIn=dist<=reach+.85f&&dir[2]<STEPSIZE*2&&dir[2]>-STEPSIZE*2;
    const bool visible=closeIn&&lineTo(e,target);
    const bool inRange=visible&&dist<=reach;
    const bool enemySwing=attack(tp);
    // Conservative apparent whiff: the sampled attack never entered a generous threat envelope.
    // A flinch/HP drop or any observed close sample cancels it. Not a CB01 contact verdict.
    if(enemySwing){
        const float threat=(reach+.25f>2.05f?reach+.25f:2.05f);
        const bool outside=dist>threat&&dist<=reach+2.f&&(!closeIn||visible);
        if(!m.playerSwing){++m.swingSerial;m.swingAt=now;m.swingHp=g.hp;m.miss=outside;m.reacted=false;m.whiffUntil=0;}
        else if(!outside||g.hp<m.swingHp)m.miss=false;
    }else if(m.playerSwing&&m.miss&&g.hp>=m.swingHp&&now-m.swingAt>=100){
        m.whiffUntil=now+orbitMs+250;
    }
    m.playerSwing=enemySwing;
    const bool nativeAttack=attack(ps);
    const bool busy=ps.weaponTime>0||e->client->fireDelay>0||nativeAttack||
        (ps.torsoAnimTimer>0&&(PM_PainAnim(ps.torsoAnim)||PM_LockedAnim(ps.torsoAnim)))||
        (ps.legsAnimTimer>0&&PM_LockedAnim(ps.legsAnim));
    if(m.issuedAt>=0){
        if(nativeAttack){
            ++m.beat;m.issuedAt=-1;
            note(s,m,Accepted,m.reply?"punish_native":"strike_native",true,dist);m.reply=false;
            if(m.beat>=m.limit){m.ending=true;++m.phrase;m.side=-m.side;}
            else m.next=now+(armed?0:int(kja_enemy03::delay(g)));
        }else if(now-m.issuedAt>=150){
            clearPhrase(m);m.next=now+250;note(s,m,Rejected,"native_not_started",true,dist);
        }
        if(m.issuedAt>=0){cmd->forwardmove=cmd->rightmove=0;VectorClear(ps.moveDir);return note(s,m,Pulse,"await_native",true,dist);}
    }
    if(busy){cmd->forwardmove=cmd->rightmove=0;VectorClear(ps.moveDir);return note(s,m,Busy,"native_busy",true,dist);}
    if(m.ending){clearPhrase(m);m.next=now+recovery;m.orbitUntil=m.next+orbitMs;}
    if(!visible||ps.groundEntityNum==ENTITYNUM_NONE){
        unguard(ps,m);
        if(m.beat){clearPhrase(m);m.next=now+recovery;note(s,m,ResetBeat,"chain_lost_target",true,dist);}
        m.engaged=false;
        const bool sprint=(w&Sprint)&&!enemySwing&&cmd->forwardmove>0&&ps.groundEntityNum!=ENTITYNUM_NONE;
        if(sprint)cmd->buttons&=~BUTTON_WALKING;
        return note(s,m,Chase,sprint?"sprint_nav":"stock_nav",true,dist);
    }
    if(!m.engaged){m.engaged=true;m.orbitUntil=now+orbitMs;}
    vectoangles(flat,angles);
    float yaw=ps.viewangles[YAW],delta=angles[YAW]-yaw;
    if(delta>180.f)delta-=360.f;else if(delta< -180.f)delta+=360.f;
    const float turn=delta>45.f?45.f:delta< -45.f?-45.f:delta;
    yaw+=turn;
    vec3_t aim={0.f,yaw,0.f};AngleVectors(aim,f,r,nullptr);
    cmd->angles[YAW]=ANGLE2SHORT(yaw)-ps.delta_angles[YAW];
    const bool facing=delta>=-45.f&&delta<=45.f;
    VectorClear(ps.moveDir);cmd->forwardmove=cmd->rightmove=0;
    const bool low=g.max_hp>0&&int64_t(g.hp)*100<=int64_t(g.max_hp)*int((w>>18)&31u)*2;
    if(!low)m.low=false;
    if((w&Retreat)&&low&&!m.low&&inRange){
        m.low=true;clearPhrase(m);m.retreatUntil=now+orbitMs+recovery;m.next=m.retreatUntil+orbitMs;
        unguard(ps,m);
    }
    if(now<m.retreatUntil){
        const bool ok=facing&&(move(e,cmd,f,r,-100,0,true)||move(e,cmd,f,r,0,90*m.side,true));
        return note(s,m,ok?Withdraw:WithdrawWall,ok?"hurt_retreat":"hurt_hold",true,dist);
    }
    const bool heavy=enemySwing&&tp.weapon==WP_SABER&&
        (tp.saberAnimLevel==SS_STRONG||tp.saberAnimLevel==SS_DESANN||PM_SaberInSpecialAttack(tp.torsoAnim));
    if(enemySwing&&!m.reacted&&inRange&&facing){
        m.reacted=true;
        const int stat=e->NPC->stats.reactions;
        const unsigned reactions=stat<1?1u:stat>4?4u:unsigned(stat);
        const bool choose=((m.swingSerial+s.id)%5u)<reactions;
        if((w&Evade)&&heavy&&(choose||!armed)){
            if(move(e,cmd,f,r,0,127*m.side,false)||move(e,cmd,f,r,0,-127*m.side,false)){
                m.side=cmd->rightmove>0?1:-1;
                clearPhrase(m);m.evadeUntil=now+orbitMs;m.next=m.evadeUntil;
                return note(s,m,Dodge,"heavy_sidestep",true,dist);
            }
            note(s,m,DodgeWall,"heavy_no_lane",true,dist);
        }
        if((w&Guard)&&armed&&choose&&ps.saberMove==LS_READY&&ps.SaberActive()&&
           ps.forcePowerLevel[FP_SABER_DEFENSE]>0){
            m.oldBlock=ps.saberBlocking;m.blocks=s.naturalBlocks;ps.saberBlocking=BLK_WIDE;
            m.guardUntil=now+orbitMs;clearPhrase(m);m.next=m.guardUntil;
            return note(s,m,Brace,"guard_window",true,dist);
        }
    }
    if(now<m.evadeUntil){
        const bool ok=facing&&move(e,cmd,f,r,0,127*m.side,false);
        return note(s,m,ok?Dodge:DodgeWall,ok?"heavy_sidestep":"heavy_no_lane",true,dist);
    }
    if(now<m.guardUntil)return note(s,m,Brace,"guard_window",true,dist);
    if(!facing)return note(s,m,Turn,"face_target",true,dist);
    if(!inRange){
        if(m.beat){clearPhrase(m);m.next=now+recovery;note(s,m,ResetBeat,"chain_out_of_reach",true,dist);}
        const bool ok=move(e,cmd,f,r,110,0,true);
        return note(s,m,Step,ok?"step_in":"step_blocked",true,dist);
    }
    const bool counter=(w&Punish)&&!enemySwing&&now<m.whiffUntil;
    if(!m.beat&&!counter&&(w&Circle)&&now<m.orbitUntil){
        const bool ok=move(e,cmd,f,r,0,100*m.side,true)||move(e,cmd,f,r,0,-100*m.side,true);
        if(ok)m.side=cmd->rightmove>0?1:-1;
        return note(s,m,ok?Orbit:OrbitWall,ok?"walk_circle":"circle_hold",true,dist);
    }
    if(now<m.next||enemySwing)return note(s,m,Recovery,enemySwing?"respect_live_swing":"recovery",true,dist);
    if(!m.beat)m.limit=!(w&Combo)?1:((w&Third)&&((unsigned(m.phrase)+s.id)&1u)?3:2);
    m.reply=counter;m.whiffUntil=0;m.issuedAt=now;
    if(armed){
        // Native saber input chooses cut direction. No forced animation, damage or animation cancel.
        const int side=(m.beat&1)?-m.side:m.side;
        if(g.right.weapon_class==KJA_W_MELEE_STAFF)move(e,cmd,f,r,0,80*side,true);
        else if((m.beat+m.phrase)&1)move(e,cmd,f,r,0,64*side,true);
    }
    ps.pm_flags&=~PMF_ATTACK_HELD;cmd->buttons|=BUTTON_ATTACK;
    return note(s,m,Pulse,counter?"punish_cmd":"strike_cmd",true,dist);
}
} // namespace melee53
bool KJA_Unarmed13RCmd(gentity_t* e,usercmd_t* cmd){
    if(cmd&&KJA_UnarmPairLive(e)){ // held in the player's special: no attack, no step
        const int held=slotIndex(e);if(held>=0){slots[held].plan294.tellAt=slots[held].plan294.sentAt=-1;slots[held].plan294.beat=0;}
        cmd->buttons=0;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;return true;
    }
    if(melee53::command(e,cmd,slotIndex(e)))return true; // Pair hold above takes precedence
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

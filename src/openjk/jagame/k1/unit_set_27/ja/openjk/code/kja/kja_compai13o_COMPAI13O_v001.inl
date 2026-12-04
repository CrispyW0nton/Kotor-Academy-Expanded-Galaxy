// GPL-2.0-only. COMPAI13O v001 (Claude, Nov 14 2026): companions that fight well in JKA mode. Included ONCE at the end of
// kja_npc_ENEMY01_v002_STEALTH01_v005.cpp (JA unit 185), after the CREATURE02 / ENEMYAI05 glue it reads.
// Director, Nov 14 ~21:25: "Make sure our companions get good AI combat behavior as well".
// Before: an owned ally fought the NEAREST opponent (KJA_CompEnemyFor, CB01) and kept it until it died or went invalid; no assist of the
// player, no spreading, no switch to a closer threat, no range keeping, no shot-line check beyond stock JKA's thin trace, no grenade or
// red-tell evasion, no retreat, and the designed COMPPOWER01 Force policy was never called.
// This layer keeps the stock JKA brains (Jedi AI for Kreia, Stormtrooper + ENEMY02 for Atton) and K2's authority; it only:
//   target  - scores opponents (assist the player, defend the player, spread, stick) in KJA_CompEnemyFor and re-picks every retarget_ms;
//   ranged  - 6-15 m band (back off / advance), strafe pulses, never fires through the player or another ally (capsule test);
//   melee   - anti-idle advance (Jedi AI keeps every attack, block, contact and duel path; the duel layer refuses ally/player pairs);
//   force   - asks K2 for the ally's OWN granted powers (heal self/player when low, group powers) through KJA_NpcForceAllowed -> request();
//   safety  - evades red / heavy tells, flees live grenades, steps out of the moving player's path, presses get-up after K2 ends a
//             knockdown, retreats behind the player when low; K2 solo/stay = no movement at all (shot-line hold only).
// Switches (kja.cfg, default 1): kja_compai13o, kja_compai13o_target, _ranged, _melee, _force, _safety, _log. One log line per ally
// state change ("COMPAI13O ally ..."), one per cast request ("COMPAI13O cast ..."), one per get-up ("COMPAI13O getup ...").
#include "kja_compai13o_core_COMPAI13O_v001.h"
bool KJA_DuelFxHoldForce(gentity_t*,int);              // DUEL13N2 (duelfx02_ja_v002.inl): no NPC cast request during an exchange
bool KJA_CompAi13oPlayerHp(int& hp,int& max_hp);       // COMPAI13O accessor in kja_combat_impl_CB01_v001.cpp (unit 180): K2 player HP
static_assert(int(FP_HEAL)==kja_cai13o::F_HEAL&&int(FP_SPEED)==kja_cai13o::F_SPEED&&int(FP_PUSH)==kja_cai13o::F_PUSH&&
    int(FP_GRIP)==kja_cai13o::F_GRIP&&int(FP_LIGHTNING)==kja_cai13o::F_LIGHTNING&&int(FP_SABERTHROW)==kja_cai13o::F_SABERTHROW&&
    int(FP_SABER_OFFENSE)==kja_cai13o::F_SABER_OFFENSE&&int(FP_RAGE)==kja_cai13o::F_RAGE&&int(FP_PROTECT)==kja_cai13o::F_PROTECT&&
    int(FP_ABSORB)==kja_cai13o::F_ABSORB&&int(FP_DRAIN)==kja_cai13o::F_DRAIN&&int(FP_SEE)==kja_cai13o::F_SEE,"COMPAI13O: JA FP_* order");
namespace kja_cai13o_game {
using namespace kja_cai13o;
cvar_t *cvOn=nullptr,*cvTarget=nullptr,*cvRanged=nullptr,*cvMelee=nullptr,*cvForce=nullptr,*cvSafety=nullptr,*cvLog=nullptr,
    *cvRetargetMs=nullptr,*cvSwitchMs=nullptr,*cvForceMs=nullptr,*cvLogMs=nullptr,*cvRangeMin=nullptr,*cvRangeMax=nullptr,
    *cvRetreatPct=nullptr,*cvRecoverPct=nullptr,*cvBlastM=nullptr,*cvHealSelf=nullptr,*cvHealPlayer=nullptr;
Cfg cfg;
struct Ally {
    uint32_t id=0,epoch=0;
    int pickAt=0,switchAt=0,forceAt=0,logAt=0,strafeAt=0,strafeUntil=0,stillSince=-1,evadeUntil=0,evadeNext=0,downClearAt=0;
    int strafeSign=1,strafes=0,casts=0;bool pending=false,getupSent=false;V3 evadeDir;const char* evadeSrc="";
    State st,logged;Retreat rt;
};
Ally ally[KJA_NPC_SLOTS];
int slotOfAlly(const gentity_t* x){for(int j=0;j<int(KJA_NPC_SLOTS);++j)if(slots[j].ent==x)return j;return -1;}
int visTime[KJA_NPC_SLOTS][MAX_GENTITIES];bool visVal[KJA_NPC_SLOTS][MAX_GENTITIES];
int ptTime=-1;gentity_t* ptEnt=nullptr;                 // player's current target, cached per level.time
int grTime=-1,grCount=0;vec3_t grAt[16];               // live grenades, cached per level.time
float clampf(float v,float lo,float hi){return v<lo?lo:v>hi?hi:v;}
void configure(){
    if(cvOn)return;
    cvOn=gi.cvar("kja_compai13o","1",CVAR_ARCHIVE);
    cvTarget=gi.cvar("kja_compai13o_target","1",CVAR_ARCHIVE);cvRanged=gi.cvar("kja_compai13o_ranged","1",CVAR_ARCHIVE);
    cvMelee=gi.cvar("kja_compai13o_melee","1",CVAR_ARCHIVE);cvForce=gi.cvar("kja_compai13o_force","1",CVAR_ARCHIVE);
    cvSafety=gi.cvar("kja_compai13o_safety","1",CVAR_ARCHIVE);cvLog=gi.cvar("kja_compai13o_log","1",CVAR_ARCHIVE);
    cvRetargetMs=gi.cvar("kja_compai13o_retarget_ms","400",CVAR_ARCHIVE);cvSwitchMs=gi.cvar("kja_compai13o_switch_ms","1500",CVAR_ARCHIVE);
    cvForceMs=gi.cvar("kja_compai13o_force_ms","1500",CVAR_ARCHIVE);cvLogMs=gi.cvar("kja_compai13o_log_ms","300",CVAR_ARCHIVE);
    cvRangeMin=gi.cvar("kja_compai13o_range_min_m","6",CVAR_ARCHIVE);cvRangeMax=gi.cvar("kja_compai13o_range_max_m","15",CVAR_ARCHIVE);
    cvRetreatPct=gi.cvar("kja_compai13o_retreat_pct","30",CVAR_ARCHIVE);cvRecoverPct=gi.cvar("kja_compai13o_recover_pct","50",CVAR_ARCHIVE);
    cvBlastM=gi.cvar("kja_compai13o_blast_m","4.5",CVAR_ARCHIVE);
    cvHealSelf=gi.cvar("kja_compai13o_heal_self_pct","45",CVAR_ARCHIVE);cvHealPlayer=gi.cvar("kja_compai13o_heal_player_pct","40",CVAR_ARCHIVE);
    gi.Printf("COMPAI13O config v001 on=%d target=%d ranged=%d melee=%d force=%d safety=%d log=%d range_m=%.0f-%.0f retreat_pct=%d "
        "heal_self_pct=%d heal_player_pct=%d blast_m=%.1f retarget_ms=%d\n",cvOn->integer,cvTarget->integer,cvRanged->integer,
        cvMelee->integer,cvForce->integer,cvSafety->integer,cvLog->integer,cvRangeMin->value,cvRangeMax->value,cvRetreatPct->integer,
        cvHealSelf->integer,cvHealPlayer->integer,cvBlastM->value,cvRetargetMs->integer);
}
bool on(const cvar_t* c){return cvOn&&cvOn->integer&&c&&c->integer;}
void loadCfg(){
    cfg.range_min_m=clampf(cvRangeMin->value,2.f,20.f);cfg.range_max_m=clampf(cvRangeMax->value,cfg.range_min_m+1.f,40.f);
    cfg.retreat_pct=clampi(cvRetreatPct->integer,0,90);cfg.recover_pct=clampi(cvRecoverPct->integer,cfg.retreat_pct+5,100);
    cfg.blast_m=clampf(cvBlastM->value,1.f,12.f);
    cfg.heal_self_pct=clampi(cvHealSelf->integer,0,95);cfg.heal_player_pct=clampi(cvHealPlayer->integer,0,95);
}
V3 at(const gentity_t* e){return {e->currentOrigin[0]/metres,e->currentOrigin[1]/metres,e->currentOrigin[2]/metres};}
V3 chest(const gentity_t* e){return {e->currentOrigin[0]/metres,e->currentOrigin[1]/metres,(e->currentOrigin[2]+e->maxs[2]*.4f)/metres};}
// A humanoid party ally (tamed beasts keep CREATURE02 / RIDE02, brains keep ENEMYAI05).
bool humanAlly(int i){
    if(i<0||i>=int(KJA_NPC_SLOTS))return false;const Slot& s=slots[i];
    return s.state==KJA_NPC_JA_ACTIVE&&live(s)&&kja_companion::ally(s.grant)&&!kja_eai05::tagged(s.grant)&&!ride02AllyBeast(s.grant)&&!KJA_Cr02Body(i);
}
bool opponent(gentity_t* a,gentity_t* b){return b&&b!=a&&b->inuse&&b->client&&b->health>0&&KJA_CompOpponents(a,b)&&KJA_StealthAllows(a,b);}
bool trace_clear(const gentity_t* from,const vec3_t a,const vec3_t b){
    trace_t t;gi.trace(&t,a,nullptr,nullptr,b,from?from->s.number:ENTITYNUM_NONE,MASK_SOLID,G2_NOCOLLIDE,0);
    return !t.startsolid&&!t.allsolid&&t.fraction>=1.f;
}
bool visible(int i,gentity_t* a,gentity_t* b){
    if(!b||b->s.number<0||b->s.number>=MAX_GENTITIES)return false;
    const int seen=visTime[i][b->s.number]-1; // stored as time+1 (0 = never)
    if(seen>=0&&seen>level.time-250&&seen<=level.time)return visVal[i][b->s.number];
    vec3_t eye,c;VectorCopy(a->currentOrigin,eye);eye[2]+=a->client?a->client->ps.viewheight:0;
    VectorCopy(b->currentOrigin,c);c[2]+=b->maxs[2]*.4f;
    const bool v=trace_clear(a,eye,c);visTime[i][b->s.number]=level.time+1;visVal[i][b->s.number]=v;return v;
}
bool rangedWeapon(const gentity_t* b){const int w=b->s.weapon;return w!=WP_SABER&&w!=WP_MELEE&&w!=WP_NONE&&w!=WP_STUN_BATON;}
// "attacking the player": hostile, its enemy is the player, and in reach (melee 4.5 m) or a gun within 20 m with a clear line.
bool attackingPlayer(gentity_t* b){
    gentity_t* pl=&g_entities[0];if(!b->client||b->enemy!=pl||pl->health<=0)return false;
    const float d=Distance(b->currentOrigin,pl->currentOrigin)/metres;
    if(!rangedWeapon(b))return d<=4.5f;
    if(d>20.f)return false;vec3_t a,c;VectorCopy(b->currentOrigin,a);a[2]+=b->client->ps.viewheight;VectorCopy(pl->currentOrigin,c);
    return trace_clear(b,a,c);
}
// The player's current target: whoever the player is engaging in melee (front +-60 deg, 3.5 m), else the opponent nearest the
// player's aim ray (<= 12 deg, <= 25 m, visible). JKA mode has no K2 attack target; the look direction is the player's targeting.
gentity_t* playerTarget(){
    if(ptTime==level.time)return ptEnt;ptTime=level.time;ptEnt=nullptr;
    gentity_t* pl=&g_entities[0];if(!pl->client||pl->health<=0)return nullptr;
    vec3_t fwd,ang={0,pl->client->ps.viewangles[YAW],0},eye;AngleVectors(ang,fwd,nullptr,nullptr);
    vec3_t aimF,aimA={pl->client->ps.viewangles[PITCH],pl->client->ps.viewangles[YAW],0};AngleVectors(aimA,aimF,nullptr,nullptr);
    VectorCopy(pl->currentOrigin,eye);eye[2]+=pl->client->ps.viewheight;
    float bestMelee=3.5f*metres,bestAim=std::cos(12.f*float(M_PI)/180.f);gentity_t* melee=nullptr;gentity_t* aim=nullptr;
    for(auto& s:slots){if(s.state!=KJA_NPC_JA_ACTIVE||!live(s)||!opponent(pl,s.ent))continue;
        vec3_t d;VectorSubtract(s.ent->currentOrigin,pl->currentOrigin,d);const float dist=VectorLength(d);
        vec3_t flat={d[0],d[1],0};const float fl=VectorNormalize(flat);
        if(dist<bestMelee&&fl>0.f&&DotProduct(flat,fwd)>=.5f){bestMelee=dist;melee=s.ent;}
        if(dist<=25.f*metres&&dist>1.f){vec3_t c;VectorCopy(s.ent->currentOrigin,c);c[2]+=s.ent->maxs[2]*.4f;vec3_t r;VectorSubtract(c,eye,r);
            VectorNormalize(r);const float dp=DotProduct(r,aimF);if(dp>bestAim&&trace_clear(pl,eye,c)){bestAim=dp;aim=s.ent;}}
    }
    ptEnt=melee?melee:aim;return ptEnt;
}
int crowd(gentity_t* a,gentity_t* b){int n=0;for(int j=0;j<int(KJA_NPC_SLOTS);++j)if(humanAlly(j)&&slots[j].ent!=a&&slots[j].ent->enemy==b)++n;return n;}
int othersNear(gentity_t* a,gentity_t* b,float radius_m){
    int n=0;const float r2=radius_m*metres*radius_m*metres;
    for(auto& s:slots)if(s.state==KJA_NPC_JA_ACTIVE&&live(s)&&s.ent!=b&&opponent(a,s.ent)&&DistanceSquared(a->currentOrigin,s.ent->currentOrigin)<=r2)++n;
    return n;
}
struct Ally;bool weakAlly(const gentity_t* x);
Cand candFor(int i,gentity_t* a,gentity_t* b,float d2){
    Cand c;c.d_ally_m=std::sqrt(d2)/metres;c.d_player_m=Distance(b->currentOrigin,g_entities[0].currentOrigin)/metres;
    c.visible=visible(i,a,b);c.attacking_player=attackingPlayer(b);c.player_target=playerTarget()==b;c.current=a->enemy==b;
    c.ranged=kja_enemy02::valid(slots[i].grant);c.attacking_weak_ally=b->enemy&&b->enemy!=a&&weakAlly(b->enemy);c.crowd=crowd(a,b);c.others_near=othersNear(a,b,cfg.spread_radius_m);return c;
}
// another party ally that is retreating (COMPAI13O) or at/below protect_pct of its K2 HP
bool weakAlly(const gentity_t* x){const int j=slotOfAlly(x);if(j<0||!humanAlly(j))return false;
    return ally[j].rt.on||pct(slots[j].grant.hp,slots[j].grant.max_hp)<=cfg.protect_pct;}
void refreshGrenades(){
    if(grTime==level.time)return;grTime=level.time;grCount=0;
    for(int n=MAX_CLIENTS;n<globals.num_entities&&grCount<16;++n){const gentity_t* g=&g_entities[n];
        if(!g->inuse||g->s.eType!=ET_MISSILE)continue;
        if(g->s.weapon!=WP_THERMAL&&g->s.weapon!=WP_DET_PACK&&g->s.weapon!=WP_TRIP_MINE)continue;
        VectorCopy(g->currentOrigin,grAt[grCount++]);}
}
// A red (unblockable) creature tell or a heavy ENEMYAI05 brain tell with this ally in its arc. Creatures target the player only
// (kja_creature_CREATURE02_v001.inl player()), so an ally in that arc is never the victim: it still gets out of the way, as the player would.
bool redArc(int i,gentity_t* e,V3& away,const char*& src){
    const V3 me=at(e);
    for(int j=0;j<int(KJA_NPC_SLOTS);++j){if(j==i||slots[j].state!=KJA_NPC_JA_ACTIVE||!live(slots[j])||!KJA_CompOpponents(e,slots[j].ent))continue;
        V3 a;float yaw=0;bool red=false;
        if(kja_cr02_game::glue.loaded&&kja_cr02_game::bodyIndex(j)&&(kja_cr02_game::glue.E.ja.intents[j].flags&KJA_CR_IF_RED)){
            const auto& b=kja_cr02_game::glue.E.brain[j];a={b.feet.x,b.feet.y,b.feet.z};yaw=b.yaw;red=true;src="creature_red";}
        else if(const int32_t w=KJA_BrainStatusWord(j)){const auto d=kja_eai05::decode(w);
            if(d.ok&&(d.atk==kja_eai05::A_TELL||d.atk==kja_eai05::A_LOCK)&&(d.kind==kja_eai05::K_HEAVY||d.kind==kja_eai05::K_CHARGE
                ||d.kind==kja_eai05::K_BASH||d.kind==kja_eai05::K_SPECIAL||d.kind==kja_eai05::K_RING)){
                a=at(slots[j].ent);if(!KJA_BrainBodyYaw(j,yaw))yaw=slots[j].ent->client->ps.viewangles[YAW]*float(M_PI)/180.f;red=true;src="brain_heavy";}}
        if(!red||!in_red_arc(a,yaw,me,cfg))continue;
        const V3 f={std::cos(yaw),std::sin(yaw),0},d=sub(me,a);const float side=f.x*d.y-f.y*d.x;   // >0: ally left of the attack line
        const V3 r=right_of(f);away={r.x*(side>0.f?-1.f:1.f)+.3f*f.x,r.y*(side>0.f?-1.f:1.f)+.3f*f.y,0};return true;
    }
    return false;
}
// Turn a world direction into this NPC's usercmd (JA NPC moves follow ucmd once moveDir is cleared, as KJA_NpcTrooperCmd does).
bool steer(gentity_t* e,usercmd_t* cmd,V3 dir,bool lateralFlip){
    dir=norm2(dir);if(len2d(dir)<.5f)return false;
    for(int pass=0;pass<2;++pass){
        vec3_t next,landed;VectorCopy(e->currentOrigin,next);next[0]+=dir.x*40.f;next[1]+=dir.y*40.f;
        if(trooperStep(e,next,landed)){                     // capsule + floor (+ no ledge) check, ENEMY02's own helper
            vec3_t fwd,right,ang={0,e->client->ps.viewangles[YAW],0};AngleVectors(ang,fwd,right,nullptr);
            const float f=dir.x*fwd[0]+dir.y*fwd[1],r=dir.x*right[0]+dir.y*right[1];
            VectorClear(e->client->ps.moveDir);
            cmd->forwardmove=(signed char)clampi(int(f*127.f),-127,127);cmd->rightmove=(signed char)clampi(int(r*127.f),-127,127);
            return true;
        }
        if(!lateralFlip)break;dir={-dir.x,-dir.y,0};
    }
    return false;
}
void logState(int i,Ally& A,const Slot& s,bool ranged,float dist,int hpPct,bool solo,bool force){
    if(!on(cvLog))return;
    if(A.st!=A.logged)A.pending=true;
    if(!A.pending||level.time<A.logAt)return;
    A.pending=false;A.logged=A.st;A.logAt=level.time+clampi(cvLogMs->integer,0,5000);
    gi.Printf("COMPAI13O ally slot=%d id=%08x kind=%s%s target=%08x role=%s band=%s dist_m=%.1f move=%s%s%s lof=%d retreat=%d hp_pct=%d "
        "solo=%d strafes=%d casts=%d\n",i,s.id,ranged?"ranged":"melee",force?"+force":"",A.st.target,role_name(A.st.role),band_name(A.st.band),
        dist,move_name(A.st.move),A.st.move==M_EVADE?" src=":"",A.st.move==M_EVADE?A.evadeSrc:"",A.st.lof?1:0,A.st.retreat?1:0,hpPct,solo?1:0,A.strafes,A.casts);
}
// ---- CB01 hook: score of opponent b for ally a (lower wins). Non-allies keep CB01's squared distance unchanged. -------------
float rankImpl(gentity_t* a,gentity_t* b,float d2){
    configure();
    if(!on(cvTarget)||!a||!b||!usable)return d2;
    const int i=slotIndex(a);if(i<0||!humanAlly(i))return d2;
    loadCfg();return rank(candFor(i,a,b,d2),cfg);
}
// ---- per-think layer, from KJA_CompCmd (ClientThink, after the NPC behaviour wrote ucmd, before NPCMODES01 / Pmove) -----------
void cmdImpl(gentity_t* e,usercmd_t* cmd,bool solo){
    configure();
    if(!cvOn->integer||!cmd||!e||!e->client)return;
    const int i=slotIndex(e);if(!humanAlly(i))return;
    Slot& s=slots[i];Ally& A=ally[i];
    if(A.id!=s.id||A.epoch!=s.epoch){A=Ally{};A.id=s.id;A.epoch=s.epoch;}
    loadCfg();
    playerState_t& ps=e->client->ps;gentity_t* pl=&g_entities[0];
    const bool ranged=kja_enemy02::valid(s.grant),forceAlly=(s.grant.flags&KJA_NPC_G_FORCE)&&(s.grant.force_mask&0xffffu);
    const int hpPct=pct(s.grant.hp,s.grant.max_hp);const bool down=PM_InKnockDown(&ps)!=qfalse,busy=s.held||s.frozen;
    // 1. target: re-pick with the CB01 score (assist / defend / spread / stick), switch at most every switch_ms
    if(on(cvTarget)&&!busy&&level.time>=A.pickAt){
        A.pickAt=level.time+clampi(cvRetargetMs->integer,100,5000);
        gentity_t* best=KJA_CompEnemyFor(e);
        const bool curOk=opponent(e,e->enemy);
        if(best&&best!=e->enemy&&(!curOk||level.time>=A.switchAt)){G_ClearEnemy(e);G_SetEnemy(e,best);A.switchAt=level.time+clampi(cvSwitchMs->integer,0,10000);}
    }
    gentity_t* en=opponent(e,e->enemy)?e->enemy:nullptr;
    State st;st.retreat=A.rt.on;
    float dist=-1.f;
    if(en){uint32_t id=0,gen=0;if(KJA_CompIdentity(en,id,gen))st.target=id;dist=Distance(e->currentOrigin,en->currentOrigin)/metres;
        int why=R_NEAREST;rank(candFor(i,e,en,DistanceSquared(e->currentOrigin,en->currentOrigin)),cfg,&why);st.role=why;}
    st.band=band(dist,ranged,cfg);
    // 2. retreat when low (K2 HP); heal request below
    if(on(cvSafety))(void)retreat_update(A.rt,level.time,hpPct,cfg);else A.rt=Retreat{};
    st.retreat=A.rt.on;if(A.rt.on&&en)st.role=R_RETREAT;
    // 3. Force: ask K2 for the ally's own granted power; K2 picks the spell, pays FP, rolls the save, or refuses
    if(on(cvForce)&&forceAlly&&!busy&&!down&&level.time>=A.forceAt){
        A.forceAt=level.time+clampi(cvForceMs->integer,300,20000);
        ForceIn fi;fi.ready=usable&&(k2.flags&KJA_NPC_K_FORCE)&&(s.grant.flags&KJA_NPC_G_FORCE);
        fi.hp=s.grant.hp;fi.max_hp=s.grant.max_hp;fi.fp=s.grant.fp;fi.max_fp=s.grant.max_fp;
        KJA_CompAi13oPlayerHp(fi.player_hp,fi.player_max_hp);
        uint32_t lv=0;for(int p=0;p<NUM_FORCE_POWERS;++p)if(s.grant.force_level[p]>0)lv|=1u<<p;
        fi.available=(s.grant.force_mask&0xffffu)&lv&~((1u<<FP_LEVITATION)|(1u<<FP_SABERTHROW)|(1u<<FP_SABER_DEFENSE)|(1u<<FP_SABER_OFFENSE));
        fi.active=s.grant.force_mask>>16;fi.retreating=A.rt.on;
        if(en){fi.opponent=true;fi.los=visible(i,e,en);fi.dist_m=dist;fi.group=othersNear(e,nullptr,cfg.group_m);
            fi.enemy_force=en->client&&(en->client->ps.forcePowersKnown&~((1<<FP_SABER_DEFENSE)|(1<<FP_SABER_OFFENSE)|(1<<FP_LEVITATION)))!=0;}
        int why=W_NONE;const int p=force_choose(fi,cfg,&why);
        if(p>=0&&!KJA_DuelFxHoldForce(e,p)){
            const uint32_t before=s.forceRequests;KJA_NpcForceAllowed(e,p);   // the existing route: request() -> K2 (ENEMY01 cast lines)
            if(s.forceRequests!=before){++A.casts;if(on(cvLog))gi.Printf("COMPAI13O cast slot=%d id=%08x power=%d why=%s hp_pct=%d player_hp_pct=%d "
                "group=%d dist_m=%.1f seq=%u\n",i,s.id,p,why_name(why),hpPct,fi.player_max_hp>0?pct(fi.player_hp,fi.player_max_hp):-1,fi.group,dist,s.force.sequence);}
        }
    }
    // 4. get up once K2 has ended the knockdown (JKA's own early get-up: upmove > 0, bg_pmove.cpp knockdown branch)
    st.move=M_NONE;
    if(on(cvSafety)&&down&&!busy&&!(s.grant.effects&KJA_NPC_E_KNOCKDOWN)&&!KJA_CreatureKnockHold(e)){
        if(!A.downClearAt)A.downClearAt=level.time;
        if(level.time-A.downClearAt>=300){cmd->upmove=127;st.move=M_GETUP;
            if(!A.getupSent){A.getupSent=true;if(on(cvLog))gi.Printf("COMPAI13O getup slot=%d id=%08x after_ms=%d legs_timer=%d\n",i,s.id,level.time-A.downClearAt,ps.legsAnimTimer);}}
    }else if(!down){A.downClearAt=0;A.getupSent=false;}
    // 5. movement owner for this think
    MoveIn mi;mi.solo=solo;mi.ranged=ranged;mi.in_combat=en!=nullptr;mi.me=at(e);mi.band=st.band;
    if(!down&&!busy){
        if((on(cvSafety)||on(cvMelee))&&level.time>=A.evadeNext&&level.time>=A.evadeUntil){V3 away;const char* src="";
            if(redArc(i,e,away,src)){A.evadeDir=away;A.evadeSrc=src;A.evadeUntil=level.time+cfg.evade_ms;A.evadeNext=A.evadeUntil+cfg.evade_cooldown_ms;}}
        mi.evade=level.time<A.evadeUntil;mi.evade_dir=A.evadeDir;
        if(on(cvSafety)){refreshGrenades();float best=(cfg.blast_m+cfg.grenade_margin_m)*metres;
            for(int g=0;g<grCount;++g){const float d=Distance(e->currentOrigin,grAt[g]);if(d<best){best=d;mi.grenade=true;mi.grenade_at={grAt[g][0]/metres,grAt[g][1]/metres,grAt[g][2]/metres};}}}
        if(en){mi.enemy=at(en);mi.enemy_visible=visible(i,e,en);}
        if(pl->client){
            vec3_t f,ang={0,pl->client->ps.viewangles[YAW],0};AngleVectors(ang,f,nullptr,nullptr);
            mi.safe_point={(pl->currentOrigin[0]-f[0]*3.f*metres)/metres,(pl->currentOrigin[1]-f[1]*3.f*metres)/metres,0};
            mi.retreat=on(cvSafety)&&A.rt.on;
            mi.player_vel={pl->client->ps.velocity[0]/metres,pl->client->ps.velocity[1]/metres,0};
            const V3 myVel={ps.velocity[0]/metres,ps.velocity[1]/metres,0};
            if(on(cvSafety)&&blocks_player(at(pl),mi.player_vel,mi.me,cfg,myVel)){mi.blocks_player=true;mi.unblock_side=unblock_side(at(pl),mi.player_vel,mi.me);}
        }
        if(ranged&&en&&on(cvRanged)){
            vec3_t mz;CalcEntitySpot(e,SPOT_WEAPON,mz);const V3 m={mz[0]/metres,mz[1]/metres,mz[2]/metres},t=chest(en);
            if(pl->client&&pl->health>0&&lof_blocked(m,t,chest(pl),cfg.lof_radius_m)){mi.lof=true;mi.lof_side=lof_side(m,t,chest(pl));}
            for(int j=0;j<int(KJA_NPC_SLOTS)&&!mi.lof;++j)if(j!=i&&humanAlly(j)&&lof_blocked(m,t,chest(slots[j].ent),cfg.lof_radius_m)){
                mi.lof=true;mi.lof_side=lof_side(m,t,chest(slots[j].ent));}
            for(auto& o:slots){if(o.state!=KJA_NPC_JA_ACTIVE||!live(o)||!opponent(e,o.ent)||rangedWeapon(o.ent))continue;
                if(Distance(e->currentOrigin,o.ent->currentOrigin)<=cfg.melee_threat_m*metres){mi.melee_threat=true;mi.threat_at=at(o.ent);break;}}
            if(st.band==B_HOLD&&level.time>=A.strafeAt){A.strafeSign=-A.strafeSign;A.strafeUntil=level.time+cfg.strafe_ms;
                A.strafeAt=A.strafeUntil+Q_irand(600,1400);++A.strafes;}
            mi.strafe=level.time<A.strafeUntil;mi.strafe_sign=A.strafeSign;
        }
        const float v=std::sqrt(ps.velocity[0]*ps.velocity[0]+ps.velocity[1]*ps.velocity[1])/metres;
        if(v>.5f||!en)A.stillSince=-1;else if(A.stillSince<0)A.stillSince=level.time;
        mi.idle=A.stillSince>=0&&level.time-A.stillSince>=cfg.still_ms;
        if(!ranged&&!on(cvMelee))mi.idle=false;
        if(ranged&&!on(cvRanged)){mi.lof=false;mi.melee_threat=false;mi.strafe=false;if(mi.band==B_CLOSE)mi.band=B_HOLD;}
    }
    const MoveOut mo=decide_move(mi);
    if(mo.move!=M_NONE){
        const bool aiIdle=!cmd->forwardmove&&!cmd->rightmove&&VectorCompare(ps.moveDir,vec3_origin);
        if(mo.override_ai||aiIdle){
            const bool lateral=mo.move==M_LOF||mo.move==M_UNBLOCK||mo.move==M_STRAFE||mo.move==M_EVADE;
            if(steer(e,cmd,mo.dir,lateral)){st.move=mo.move;
                if(mo.roll&&ps.weapon==WP_SABER&&ps.groundEntityNum!=ENTITYNUM_NONE)cmd->upmove=-127;} // JKA roll (PM_TryRoll gates rank/acrobatics)
        }
    }
    if(mo.hold_fire)cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
    st.lof=mi.lof;
    A.st=st;logState(i,A,s,ranged,dist,hpPct,solo,forceAlly);
}
} // namespace kja_cai13o_game
float KJA_CompAi13oRank(gentity_t* a,gentity_t* b,float d2){return kja_cai13o_game::rankImpl(a,b,d2);}
void KJA_CompAi13oCmd(gentity_t* e,usercmd_t* cmd,bool solo){kja_cai13o_game::cmdImpl(e,cmd,solo);}

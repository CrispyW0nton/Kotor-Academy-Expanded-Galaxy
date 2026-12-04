// UNARMSPEC355 v002 (director Nov 29 2026: "make it as easy as triggering the special saber move by holding right click and pressing left
// click, just make the move random and dependent on your position relative to the opponent"). Player only, bare hands only.
//   left click            punch
//   right click (tap)     kick, stock JKA direction rules
//   hold right + left     special: a random stock JKA unarmed move that fits where the opponent stands
// The newest press waits (300 / 400 / 600 ms) for the frame the last move ends; stock JKA drops it. A duel exchange keeps its lock.
// Contacts, reach, damage and rolls stay those of the stock moves and KUNGFU01.
extern gentity_t* KJA_CompEnemyFor(gentity_t*);
extern bool KJA_UnarmSpecPair(gentity_t*,gentity_t*,int); // UNARMPAIR355, unit 180
extern bool KJA_UnarmPairLive(const gentity_t*);          // UNARMPAIR356, unit 180
namespace unarmspec355 {
cvar_t* on=nullptr;
enum Move {None,Punch,Kick,Special};
enum {Headlock=1000,Pummel,Throw,Flying};
int prev=0,atkAt=-100000,altAt=-100000,pend=None,pendAt=0,fwd=0,right=0,last=0,forced=0,forcedAt=-1;
bool altUsed=false;
bool grabbable(gentity_t* e,gentity_t* t){
    if(!t||!t->client||!G_StandardHumanoid(t))return false;
    const auto& p=t->client->ps;
    return (p.weapon==WP_MELEE||p.weapon==WP_NONE)&&p.groundEntityNum!=ENTITYNUM_NONE&&e->client->ps.groundEntityNum!=ENTITYNUM_NONE&&
        std::abs(e->currentOrigin[2]-t->currentOrigin[2])<=16.f;
}
gentity_t* picked=nullptr;
int pick(gentity_t* e,float& dist,float& yaw){
    gentity_t* t=KJA_CompEnemyFor(e);if(!KJA_KungFuTarget(e,t))t=nullptr;
    picked=t;
    int pool[6],n=0;const auto add=[&](int m){pool[n++]=m;};
    dist=-1;yaw=0;
    if(!t)add(LS_KICK_F);
    else{
        const float dx=t->currentOrigin[0]-e->currentOrigin[0],dy=t->currentOrigin[1]-e->currentOrigin[1];
        dist=std::sqrt(dx*dx+dy*dy);yaw=AngleNormalize180(std::atan2(dy,dx)*float(180.0/3.141592653589793)-e->client->ps.viewangles[YAW]);
        const bool air=e->client->ps.groundEntityNum==ENTITYNUM_NONE;
        if(air)add(std::fabs(yaw)>120?LS_KICK_B_AIR:yaw>60?LS_KICK_L_AIR:yaw<-60?LS_KICK_R_AIR:LS_KICK_F_AIR);
        else if(std::fabs(yaw)<=70){                       // in front
            if(dist<=70){
                if(grabbable(e,t)){add(Headlock);add(Pummel);add(Throw);}   // UNARMPAIR355: a two-body move whenever it fits
                else{add(LS_KICK_F);add(LS_KICK_S);}
            }else if(dist<=95){add(LS_KICK_F);add(Flying);}
            else if(dist<=220)add(Flying);
            else add(LS_KICK_F);
        }else if(std::fabs(yaw)>=135){add(LS_KICK_B);add(LS_KICK_S);add(LS_KICK_BF);}   // behind
        else if(yaw>0){add(LS_KICK_L);add(LS_KICK_S);add(LS_KICK_RL);}                  // left
        else{add(LS_KICK_R);add(LS_KICK_S);add(LS_KICK_RL);}                            // right
    }
    if(n>1)for(int i=0;i<n;++i)if(pool[i]==last){pool[i]=pool[--n];break;} // not the same twice in a row
    return last=pool[Q_irand(0,n-1)];
}
void frame(gentity_t* e,usercmd_t* cmd){
    if(!on)on=gi.cvar("kja_unarmspec355","1",CVAR_ARCHIVE);
    const int b=cmd?cmd->buttons:0,edge=b&~prev,up=prev&~b;prev=b;
    if(!cmd||!on->integer||!e||!e->client||!KJA_KungFuKick(e)){pend=None;altUsed=true;return;}
    auto& ps=e->client->ps;const int now=level.time,both=BUTTON_ATTACK|BUTTON_ALT_ATTACK;
    if(KJA_UnarmPairLive(e)){pend=None;altUsed=true;cmd->buttons=0;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;return;} // a special is playing
    if(atkAt>now||altAt>now||pendAt>now){atkAt=altAt=-100000;pend=None;} // new map clock
    if(edge&BUTTON_ALT_ATTACK){altAt=now;altUsed=false;}
    if(edge&BUTTON_ATTACK)atkAt=now;
    int ask=None;
    if(((edge&BUTTON_ATTACK)&&(b&BUTTON_ALT_ATTACK))||((edge&BUTTON_ALT_ATTACK)&&(b&BUTTON_ATTACK)&&now-atkAt<=160)){ask=Special;altUsed=true;}
    else if((up&BUTTON_ALT_ATTACK)&&!altUsed&&now-altAt<=300)ask=Kick;
    else if((edge&BUTTON_ATTACK)&&pend!=Kick&&pend!=Special)ask=Punch;
    if(ask!=None&&!(ask==Kick&&pend==Special)){pend=ask;pendAt=now;fwd=cmd->forwardmove;right=cmd->rightmove;}
    if(pend!=None&&now-pendAt>(pend==Punch?300:pend==Kick?400:600))pend=None;
    cmd->buttons&=~both;                                  // the moves start below, never on the raw press
    if(pend==None||KJA_MdcDuelOwns(e))return;
    const bool punching=ps.torsoAnim==BOTH_MELEE1||ps.torsoAnim==BOTH_MELEE2;
    if(punching&&ps.weaponTime>0&&((pend==Special&&(now-atkAt<=240||ps.weaponTime<=300))||(pend==Kick&&ps.weaponTime<=260))){
        if(pend==Special&&now-atkAt<=240)e->client->fireDelay=0; // the click that asked for the special had started a punch
        ps.weaponTime=0;}
    const int msec=std::max(1,std::min(200,cmd->serverTime-ps.commandTime));
    if(ps.weaponTime>msec)return;
    ps.pm_flags&=~(PMF_ATTACK_HELD|PMF_ALT_ATTACK_HELD);
    if(PM_KickMove(ps.saberMove))ps.saberMove=ps.saberMoveNext=LS_NONE; // the last kick is over
    if(pend==Punch)cmd->buttons|=BUTTON_ATTACK;
    else if(pend==Kick){
        cmd->buttons|=BUTTON_ALT_ATTACK;
        if(!cmd->forwardmove&&!cmd->rightmove){cmd->forwardmove=static_cast<signed char>(fwd);cmd->rightmove=static_cast<signed char>(right);}
    }else{
        float dist,yaw;const int m=pick(e,dist,yaw);
        bool paired=false;
        if(m==Headlock||m==Pummel||m==Throw){
            const int first=m==Pummel?1:m==Throw?-1:0;paired=KJA_UnarmSpecPair(e,picked,first);
            if(!paired){cmd->buttons|=BUTTON_ALT_ATTACK;forced=LS_KICK_F;forcedAt=now;cmd->forwardmove=cmd->rightmove=0;cmd->upmove=0;} // no room: a kick, never nothing
        }else{
            cmd->buttons|=BUTTON_ALT_ATTACK;forced=m==Flying?int(LS_KICK_F_AIR):m;forcedAt=now;
            cmd->forwardmove=cmd->rightmove=0;cmd->upmove=0;
            if(m==Flying){                                 // a short leap at the opponent
                vec3_t f,ang={0,ps.viewangles[YAW]+yaw,0};AngleVectors(ang,f,nullptr,nullptr);
                const float speed=std::max(160.f,std::min(340.f,(dist-30.f)*2.4f));
                VectorScale(f,speed,ps.velocity);ps.velocity[2]=150.f;
            }
        }
        static int lines=0;if(lines++<80)
            gi.Printf("UNARMSPEC355 special move=%d dist=%.0f yaw=%.0f waited_ms=%d\n",m,dist,yaw,now-pendAt);
    }
    pend=None;
}
}
// PM_CheckKick asks for the special's exact kick; 0 = the stock rules.
int KJA_UnarmSpecKick(gentity_t* e){
    using namespace unarmspec355;
    if(!e||e->s.number!=0||!forced||forcedAt!=level.time){return 0;}
    const int m=forced;forced=0;return m;
}

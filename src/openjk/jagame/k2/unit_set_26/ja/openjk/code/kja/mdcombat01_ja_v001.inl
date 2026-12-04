// Included in kja_game.cpp after the standard dash and movement adapters.
#include "mdcombat01_pool_v001.h"
#include "guard_runtime_GUARDRUNTIME149_v001.h"
extern qboolean PM_SaberInAttack(int);
extern bool KJA_MdcDuelOwns(gentity_t*);
namespace mdc_ja {
using namespace mdcombat01;
Stats stats{};Pool pool{};PartyReserve reserve{};
bool enabled=false,liveFrame=false,guard=false,aim=false,fallKey=false,release=true,dashWas=false;
int tick=-1,frameDt=0,moveWas=0,timerWas=0,guardKeyWas=0,guardStart=-1;
bool freshEntry=true,rewound=false,guard_exhausted=false;
uint64_t session=0;uint32_t actor=0,epoch=0,area=0;
// Scope receipts to each actor epoch. Bank the retiring leader's balance within the same encounter.
Extended* ext(){
    auto* w=mdmove13s1_ja::wire;
    return w && w->reserved==Extension ? reinterpret_cast<Extended*>(w) : nullptr;
}
void publish(){
    if(!ext())return;
    Meter m{};if(liveFrame){m.actor=actor;m.epoch=epoch;m.area=area;m.session=session;m.qpc=kja::now();
        m.current=pool.value;m.capacity=pool.maximum;m.guard=guard_exhausted?3:guard?(aim?2:1):0;}
    mdmove13s1::write(ext()->meter,m);
}
void frame(gentity_t* e,usercmd_t* cmd){
    bool peer=mdmove13s1_ja::read_peer();
    enabled=ext()!=nullptr;liveFrame=guard=aim=fallKey=false;
    const int now=level.time,dt=tick<0?0:now-tick;tick=now;frameDt=0;
    rewound=rewound||dt<0;
    if(!enabled){release=true;dashWas=true;freshEntry=true;guardStart=-1;return;}
    auto& k=mdmove13s1_ja::k;
    const auto cast=kja_get_throw(&input);
    if(!peer||!cmd||!mdmove13s1_ja::context(e)||!mdmove13s1::read(ext()->stats,stats)||
       stats.session!=k.session||stats.actor!=k.actor||stats.epoch!=k.epoch||stats.area!=k.area||
       !mdmove13s1::fresh(stats.qpc,kja::now(),kja::frequency())||!score(stats.con)||!score(stats.dex)||
       e->client->ps.saberLockTime>now||KJA_MdcDuelOwns(e)||!CastGuardEligible(e)||CastGuardInterrupted(e)||
       kja_droid_ja::active||KJA_GripGesture()||kja_throw_busy(&cast)||
       (cast.tag==KJA_THROW_TAG&&(cast.flags&KJA_THROW_FORCE_CAST))||e->client->ps.pm_type!=PM_NORMAL||
       e->s.m_iVehicleNum||e->waterlevel>=2){
        release=true;dashWas=true;freshEntry=true;guardStart=-1;
        if(!stats.qpc)enabled=false;
        return;
    }
    auto& ps=e->client->ps;
    const bool sameEncounter=session==k.session&&area==k.area&&!rewound&&
        (actor!=k.actor||epoch==k.epoch); // re-entering the same leader on a new world epoch starts fresh
    const bool changed=!sameEncounter||actor!=k.actor||epoch!=k.epoch;
    if(changed){
        reserve.select(pool,actor,k.actor,sameEncounter);
        session=k.session;actor=k.actor;epoch=k.epoch;area=k.area;
        release=true;dashWas=true;moveWas=ps.saberMove;
    }
    rewound=false;
    pool.scale(stats.con,stats.dex);liveFrame=true;
    const int guardKey=int(guard_runtime149::physical_key(unsigned(stats.guardKey)));
    if(guardKey!=guardKeyWas){release=true;guardStart=-1;guardKeyWas=guardKey;}
    const bool held=guardKey>0&&kja_md_game::key(input,guardKey);
    const bool falling=kja_md_game::key(input,stats.fallKey);
    bool dash=kja_md_game::dashDik&&kja_md_game::key(input,kja_md_game::dashDik->integer);
    bool edge=dash&&!dashWas;dashWas=dash;
    if(!held)guard_exhausted=false;
    if(changed)guard_exhausted=false;
    if(!held&&!falling&&!dash)release=false;
    frameDt=(!freshEntry && !changed && dt>=0 && dt<=250)?dt:0;
    if(freshEntry||changed){moveWas=ps.saberMove;timerWas=ps.torsoAnimTimer;}
    freshEntry=false;
    bool saber=ps.weapon==WP_SABER&&ps.SaberActive()&&!ps.saberInFlight&&kja_input_ja02::state.drawn;
    guard=!release&&held&&saber&&ps.groundEntityNum!=ENTITYNUM_NONE&&
        !(cmd->buttons&BUTTON_ALT_ATTACK)&&cmd->upmove<=0&&ps.weaponTime<=0&&pool.value>=1000;
    if(guard){
        cmd->buttons|=BUTTON_WALKING;
        cmd->forwardmove=mdcombat01::bound(cmd->forwardmove,-63,63);
        cmd->rightmove=mdcombat01::bound(cmd->rightmove,-63,63);
    }
    pool.tick(frameDt,guard);
    if(guard&&pool.value<1000){guard=false;release=true;guard_exhausted=true;}
    if(!guard)guardStart=-1;
    else if(guardStart<0)guardStart=now;
    aim=guard&&(cmd->buttons&BUTTON_ATTACK);
    if(guard)cmd->buttons&=~BUTTON_ATTACK;
    if(saber&&PM_SaberInAttack(ps.saberMove)&&(ps.saberMove!=moveWas||ps.torsoAnimTimer>timerWas))pool.spend(std::min(pool.value,1000*Swing));
    moveWas=ps.saberMove;timerWas=ps.torsoAnimTimer;
    // Pmove can finish the weapon cooldown and read the same input in one step.
    if(saber&&pool.value<1000*Swing)cmd->buttons&=~BUTTON_ATTACK;
    fallKey=!release&&falling;
    if(!KJA_PlayerJetPowered(e)&&!release&&edge&&!held&&(cmd->forwardmove||cmd->rightmove)&&
       (ps.groundEntityNum==ENTITYNUM_NONE||falling)&&!mdmove13s1_ja::pending){
        const bool air=ps.groundEntityNum==ENTITYNUM_NONE;
        if((air?k.jump_rank==3:true)&&mdmove13s1::allowed(k,air?mdmove13s1::DashAir:mdmove13s1::DashJump,!air,mdmove13s1_ja::air_used)){
            mdmove13s1_ja::receive(air?"mdmove13s1 airdash":"mdmove13s1 dash");
        }
    }
}
}
extern bool KJA_MeleeCannotDeflect(const gentity_t*);
bool KJA_MdcCueLive(){return mdc_ja::liveFrame && mdmove13s1_ja::guided;}
bool KJA_MdcDashChord(){return mdc_ja::liveFrame && (mdc_ja::fallKey || mdc_ja::guard || mdmove13s1_ja::pending==mdmove13s1::DashJump);}
bool KJA_MdcOwns(){return mdc_ja::enabled;}
bool KJA_MdcDashCost(bool air){
    using namespace mdc_ja;
    // Guard can take ownership while the landing probe is in flight.
    return pool.startDash(air,liveFrame&&!release,kja_md_game::key(input,int(guard_runtime149::physical_key(unsigned(stats.guardKey)))));
}
bool KJA_MdcFallCost(){using namespace mdc_ja;return liveFrame&&fallKey&&frameDt>0&&pool.spend(8*frameDt);}
void KJA_MdcFallSound(gentity_t* e){
    const bool sound=kja_md_game::fxSound&&kja_md_game::fxSound->integer;
    if(sound)G_Sound(e,G_SoundIndex(kja_md_game::sprintCloth));
    gi.Printf("MDCOMBAT01 fall_engage t=%d stamina_milli=%d sound=%d\n",level.time,mdc_ja::pool.value,int(sound));
}
bool KJA_MdcFallHeld(){return mdc_ja::liveFrame&&mdc_ja::fallKey&&!mdmove13s1_ja::guided;}
bool KJA_MdcGuard(gentity_t* d){using namespace mdc_ja;return d && d->s.number==0 && d->client && guard && liveFrame &&
    tick==level.time && !KJA_MdcDuelOwns(d) && !KJA_SaberNonBlocking(d) && !KJA_MeleeCannotDeflect(d) && pool.value>=1000*(aim?AimedBolt:GuardBolt);}
bool KJA_MdcContact(mdcombat01::Contact& c){
    using namespace mdc_ja;
    if(!ext()||!KJA_MdcGuard(&g_entities[0])||!c.projectile||!c.visualSession||!c.event||
       c.defender!=actor||!pool.spend(1000*(aim?AimedBolt:GuardBolt)))return false;
    c.aimed=guard_runtime149::stamp(guard_runtime149::grade(c.aimed),guardStart>=0&&tick-guardStart<=150,aim);c.session=session;c.moveEpoch=epoch;c.moveArea=area;c.qpc=kja::now();mdmove13s1::write(ext()->contacts[c.event%128],c);
    // A simultaneous later bolt reads the debited balance. Require release after exhaustion.
    if(pool.value<1000){guard=false;aim=false;release=true;guard_exhausted=true;}
    publish();return true;
}
bool KJA_GuardRuntime149Melee(mdcombat01::Contact& c,unsigned grade,bool paid,bool centered){
    using namespace mdc_ja;
    if(!ext()||!KJA_MdcGuard(&g_entities[0])||!c.event||c.defender!=actor||grade>2||
       (!paid&&!pool.spend(guard_runtime149::melee_cost(grade))))return false;
    c.aimed=guard_runtime149::stamp(grade,guardStart>=0&&tick-guardStart<=150,aim&&centered);
    c.session=session;c.moveEpoch=epoch;c.moveArea=area;c.qpc=kja::now();
    mdmove13s1::write(ext()->contacts[c.event%128],c);
    if(pool.value<1000){guard=false;aim=false;release=true;guard_exhausted=true;}
    publish();return true;
}
bool KJA_MdcReturnLive(uint32_t who,uint32_t atArea,uint32_t atEpoch,uint64_t atSession){using namespace mdc_ja;
    return liveFrame&&actor==who&&atArea==area&&atEpoch==epoch&&atSession==session&&tick<=level.time&&tick>=level.time-100&&g_entities[0].client&&g_entities[0].health>0&&
        !KJA_MdcDuelOwns(&g_entities[0])&&g_entities[0].client->ps.saberLockTime<=level.time&&
        mdmove13s1_ja::read_peer()&&mdmove13s1_ja::context(&g_entities[0])&&
        mdmove13s1_ja::k.actor==who&&mdmove13s1_ja::k.session==session&&mdmove13s1_ja::k.epoch==epoch&&mdmove13s1_ja::k.area==area;}

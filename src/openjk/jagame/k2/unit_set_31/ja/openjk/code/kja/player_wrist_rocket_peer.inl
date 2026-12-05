// Included after the admitted SP player gear provider in kja_game.cpp.
#include "player_wrist_rocket_wire.h"
#include "forcefix05_contract_v001.h"
#include "kja_forcecatch_sp_v001.h"
#include "wristvis233_peer_v001.h"
#include "trackrocket243_peer_v001.h"
#include "player_rocket_target_v001.h"

gentity_t* KJA_CreateTankMissile(vec3_t,vec3_t,float,int,gentity_t*,qboolean);
void WP_TraceSetStart(const gentity_t*,vec3_t,const vec3_t,const vec3_t);

namespace bhgear {
namespace wr=player_wrist_rocket;
struct PlayerRocket {
    wr::Key key{};
    int entity=ENTITYNUM_NONE,expires=0;
    uint32_t serial=0;
    bool caught=false,rolled=false,normal=false;
    Vec blast{};
    wr::Hit redirected{};
    trackrocket243::Guidance guide{};
    bool feature=false;
};
PlayerRocket playerRocket;
wr::Key lastNativeRocket{};
wr::Wire playerRocketWire;
uint32_t playerRocketSerial=0;
char playerRocketClass[]="kja_player_wrist_rocket";

wr::Key playerRocketKey(const Traverse& t,uint32_t cue) {
    return {uint32_t(t.pid),uint32_t(t.actor),uint32_t(t.area),uint32_t(t.epoch),uint32_t(t.profile),cue};
}
bool playerRocketTagged(const gentity_t* shell) {
    return shell && shell->inuse && shell->s.eType==ET_MISSILE && shell->s.weapon==WP_ROCKET_LAUNCHER &&
        shell->classname && !Q_stricmp(shell->classname,playerRocketClass);
}
bool playerRocketMatches(const gentity_t* shell) {
    return playerRocketTagged(shell) && playerRocket.serial && playerRocket.entity==shell->s.number &&
        uint32_t(shell->count)==playerRocket.serial;
}
bool playerRocketCurrent(const Traverse& t) {
    return t.available && playerRocket.key.cue && playerRocketKey(t,playerRocket.key.cue).same(playerRocket.key);
}
bool playerRocketPrep(const Traverse& t,Vec muzzle) {
    // WRIST355: the owner is the hosted player; avActor is already cleared when the shot is taken after the move.
    const bool flying=playerRocket.entity<ENTITYNUM_WORLD && playerRocketMatches(&g_entities[playerRocket.entity]);
    if (!t.available || !t.book || !t.encounter || globals.num_entities>=ENTITYNUM_MAX_NORMAL || flying) {
        gi.Printf("WRIST355 rocket not ready available=%d book=%d encounter=%d flying=%d\n",int(t.available),int(t.book!=nullptr),
            int(t.encounter!=nullptr),int(flying));
        return false;
    }
    vec3_t start={muzzle.x,muzzle.y,muzzle.z};
    const vec3_t requested={muzzle.x,muzzle.y,muzzle.z};
    WP_TraceSetStart(t.avActor?t.avActor:&g_entities[0],start,vec3_origin,vec3_origin);
    const bool clear=DistanceSquared(start,requested)<=48.f*48.f;
    if (!clear) gi.Printf("WRIST355 rocket muzzle blocked by %.1f units\n",Distance(start,requested));
    return clear;
}

bool playerRocketLaunch(Traverse& t,uint32_t token,Vec muzzle,Vec aim) {
    if (!token || !playerRocketPrep(t,muzzle) || !t.encounter ||
        !bhwire::sameEncounter(*t.encounter,*t.book) || t.encounter->seq!=token ||
        t.encounter->kind!=bhwire::Rocket || t.encounter->phase!=bhwire::Fired) return false;
    vec3_t start={muzzle.x,muzzle.y,muzzle.z},dir={aim.x,aim.y,aim.z};
    WP_TraceSetStart(t.avActor?t.avActor:&g_entities[0],start,vec3_origin,vec3_origin);
    auto* m=KJA_CreateTankMissile(start,dir,ROCKET_VELOCITY,2000,t.avActor?t.avActor:&g_entities[0],qfalse);
    if (!m) return false;
    if (++playerRocketSerial==0) ++playerRocketSerial;
    m->classname=playerRocketClass;
    m->count=int(playerRocketSerial);
    m->s.weapon=WP_ROCKET_LAUNCHER;
    m->mass=10;
    VectorSet(m->maxs,ROCKET_SIZE,ROCKET_SIZE,ROCKET_SIZE);
    VectorScale(m->maxs,-1,m->mins);
    m->damage=0;
    m->dflags=DAMAGE_DEATH_KNOCKBACK;
    m->methodOfDeath=m->splashMethodOfDeath=MOD_ROCKET;
    m->clipmask=MASK_SHOT|CONTENTS_LIGHTSABER;
    m->splashDamage=0;
    m->splashRadius=128.f;
    m->bounceCount=0;
    gi.linkentity(m);
    playerRocket={playerRocketKey(t,token),m->s.number,level.time+2000,playerRocketSerial};
    lastNativeRocket=playerRocket.key;
    playerRocket.feature=trackrocket243::enabled();
    const bool tracking=playerRocket.feature && t.encounter->rocketMode==1;
    if (tracking) player_rocket_target::lockAtLaunch(playerRocket.guide,t.avActor?t.avActor:&g_entities[0],start,mapping.data,token,playerRocket.serial);
    if (playerRocket.feature)
        gi.Printf("TRACKROCKET243 launch player=%08x cue=%u serial=%u entity=%d mode=%u track=%08x\n",
            playerRocket.key.actor,token,playerRocket.serial,m->s.number,unsigned(tracking),playerRocket.guide.target.id);
    const auto& wrist=playerWrist::use;
    if (wrist.drawn && wrist.kind==wristair163::Missile && wrist.key.cue==token) {
        // The single hosted player slot uses generation 1, as in Traverse::avSample.
        const auto& key=playerRocket.key;
        KJA_VfxWristFire(m,{key.actor,key.area,key.actor,1,key.epoch,key.cue,true},start);
    }
    gi.Printf("WRISTPLAYER235 launch actor=%08x cue=%u projectile=%d serial=%u\n",
        playerRocket.key.actor,token,m->s.number,playerRocket.serial);
    return true;
}

bool prepareNativePlayerRocket(const Host& host,Vec muzzle) {
    const auto& t=traversal();
    return &host!=static_cast<const Host*>(&t) || playerRocketPrep(t,muzzle);
}
void launchNativePlayerRocket(Host& host,std::uint64_t cue,Vec muzzle,Vec aim) {
    auto& t=traversal();
    if (&host==static_cast<Host*>(&t) && cue && cue<=UINT32_MAX)
        playerRocketLaunch(t,uint32_t(cue),muzzle,aim);
}
bool nativePlayerRocketLaunched(const Host& host,std::uint64_t cue) {
    const auto& t=traversal();
    return &host==static_cast<const Host*>(&t) && cue && cue==lastNativeRocket.cue &&
        playerRocketKey(t,uint32_t(cue)).same(lastNativeRocket);
}

bool playerRocketLaunchPresented(const Traverse& t) {
    return t.encounter && t.encounter->seq==playerRocket.key.cue &&
        playerRocketCurrent(t) && playerRocket.entity>0 && playerRocket.entity<ENTITYNUM_WORLD &&
        playerRocketMatches(&g_entities[playerRocket.entity]) &&
        KJA_VfxWristLive(&g_entities[playerRocket.entity]);
}

void playerRocketFlush(Traverse& t) {
    auto& flight=playerRocket;
    if (!flight.normal && !flight.redirected.outcome) return;
    if (!playerRocketCurrent(t) || !t.encounter || !t.book || !bhwire::sameEncounter(*t.encounter,*t.book) ||
        t.encounter->seq!=flight.key.cue || t.encounter->kind!=bhwire::Rocket || t.encounter->phase!=bhwire::Fired) {
        flight={};
        return;
    }
    if (flight.normal) {
        std::vector<Target> contacted;
        SpWorld world(&g_entities[0],t);
        t.sim.victims(world,t,Gear::rocket,flight.key.cue,flight.blast,{},128,contacted);
    } else {
        if (!wr::fresh(flight.redirected.when,GetTickCount(),600)) { flight={};return; }
        if (!playerRocketWire.open(false)) return;
        playerRocketWire.page->peer.post(flight.redirected);
    }
    flight={};
}

using kja_forcefix03::ProjectileKey;
struct PlayerRocketCatch {
    uint32_t serial=0,thrower=0,throwerGen=0;
};
PlayerRocketCatch catchRocket{};

bool playerRocketCatchCurrent(const ProjectileKey& token,const gentity_t* shell) {
    return playerRocketMatches(shell) && playerRocketCurrent(traversal()) && catchRocket.serial==playerRocket.serial &&
        token.kind==kja_forcefix03::Ordnance::rocket && token.launch==playerRocket.key.cue &&
        token.encounter==playerRocket.key.epoch && token.catcher==playerRocket.key.actor &&
        token.thrower==catchRocket.thrower && token.thrower_generation==catchRocket.throwerGen;
}

bool playerRocketClaim(const ProjectileKey& token,const gentity_t* shell) {
    if (!playerRocketCatchCurrent(token,shell) || playerRocket.caught) return false;
    playerRocket.caught=true;
    playerRocket.guide.redirect();
    return true;
}

void playerRocketCaught(const ProjectileKey& token,kja_forcefix03::ReturnImpact result,kja_forcefix03::Point point) {
    if (token.catcher!=playerRocket.key.actor || token.launch!=playerRocket.key.cue ||
        catchRocket.serial!=playerRocket.serial || !playerRocket.caught) return;
    auto& flight=playerRocket;
    const auto* original=flight.entity>0 && flight.entity<ENTITYNUM_WORLD ? &g_entities[flight.entity] : nullptr;
    const bool wristBlast=playerRocketMatches(original) && KJA_VfxWristImpactPublished(original);
    flight.entity=ENTITYNUM_NONE;
    flight.caught=false;
    if (!result || result.token!=token.launch || result.victim!=token.thrower || result.damage_owner!=token.catcher ||
        !playerRocketCurrent(traversal())) {flight={};return;}
    flight.redirected={flight.key,wr::Caught,result.damage_owner,0,result.victim,token.thrower_generation,GetTickCount()};
    if (!wristBlast && globals.num_entities<ENTITYNUM_MAX_NORMAL) {
        vec3_t origin={point.x,point.y,point.z},normal;
        VectorSubtract(g_entities[0].currentOrigin,origin,normal);
        VectorNormalize(normal);
        auto* impact=G_TempEntity(origin,EV_MISSILE_HIT);
        impact->s.weapon=WP_ROCKET_LAUNCHER;
        impact->s.eventParm=DirToByte(normal);
    }
    gi.Printf("WRISTPLAYER235 caught_return actor=%08x target=%08x cue=%u serial=%u\n",
        result.damage_owner,result.victim,token.launch,flight.serial);
}

inline uint32_t playerCatchGeneration(uint32_t nativeGeneration, uint32_t ownerEpoch) {
    // SP's player object has no NPC generation. Its already-validated
    // encounter epoch is the same nonzero catcher identity used by NPC rockets.
    return nativeGeneration ? nativeGeneration : ownerEpoch;
}

bool playerRocketTryCatch(gentity_t* shell) {
    auto& flight=playerRocket;
    auto* caster=&g_entities[0];
    auto* thrower=shell->owner;
    if (flight.caught || flight.rolled || !thrower || thrower==caster || shell->lastEnemy!=caster ||
        !KJA_CompOpponents(caster,thrower) || flight.expires-level.time<=kja_forcefix02::catch_hold_ms ||
        !playerRocketWire.open(false)) return false;
    wr::Permit permit{};
    if (!playerRocketWire.page->host.read(permit) || !permit.key.same(flight.key) ||
        !wr::fresh(permit.when,GetTickCount(),250) || !kja_forcefix05::catcher_present(permit.catcher)) return false;
    uint32_t throwerId=0,throwerGen=0,casterId=0,casterGen=0;
    if (!KJA_CompIdentity(thrower,throwerId,throwerGen) || !throwerGen ||
        !KJA_CompIdentity(caster,casterId,casterGen) || casterId!=flight.key.actor) return false;
    const auto catcherGeneration=playerCatchGeneration(casterGen,flight.key.epoch);
    if (!catcherGeneration) return false;
    catchRocket={flight.serial,throwerId,throwerGen};
    const ProjectileKey token{flight.key.cue,flight.key.epoch,throwerId,throwerGen,casterId,catcherGeneration,
        kja_forcefix03::Ordnance::rocket};
    kja_forcefix03::CatchReceiver state(token);
    const kja_forcefix03::CatchOffer facts{true,true,true,true,0,kja_forcefix05::wisdom(permit.catcher),
        kja_forcefix05::jedi_levels(permit.catcher),flight.expires-level.time};
    const kja_forcefix03::SpSettlement ops{playerRocketCatchCurrent,playerRocketClaim,playerRocketCaught};
    int roll=0;
    const bool claimed=KJA_ForceCatchOffer(shell,caster,thrower,token,facts,state,KJA_ForceCatchSharedCooldown(),ops,&roll);
    if (state.rolled()) {
        flight.rolled=true;
        gi.Printf("WRISTPLAYER235 catch cue=%u projectile=%d serial=%u d20=%d claimed=%d\n",
            token.launch,shell->s.number,flight.serial,roll,int(claimed));
    }
    return claimed;
}
}

bool KJA_PlayerWristRocketCheck(gentity_t* shell) {
    using namespace bhgear;
    if (!playerRocketTagged(shell)) return false;
    if (playerRocketMatches(shell) && playerRocketCurrent(traversal()) && level.time<playerRocket.expires) {
        if (playerRocketTryCatch(shell)) return true;
        if (playerRocket.feature) trackrocket243::run(playerRocket.guide,shell,&g_entities[0]);
        return false;
    }
    if (playerRocketMatches(shell)) playerRocket={};
    G_FreeEntity(shell);
    return true;
}

bool KJA_PlayerWristRocketImpact(gentity_t* shell,gentity_t* victim,const vec3_t point,const vec3_t normal) {
    using namespace bhgear;
    auto& flight=playerRocket;
    if (!playerRocketTagged(shell)) return false;
    if (!playerRocketMatches(shell) || !playerRocketCurrent(traversal())) return true;
    if (flight.feature) {
        const auto& k=flight.key;
        trackrocket243::Blast blast{k.pid,k.area,k.epoch,k.cue,flight.serial};
        blast.shooter={k.actor,0};
        if (flight.caught) blast.deflection=trackrocket243::Deflection::Catch;
        else if (shell->owner!=&g_entities[0]) blast.deflection=trackrocket243::Deflection::Push;
        const auto radius=trackrocket243::mineRadius(traversal().wristUnits,k.profile==3);
        trackrocket243::publishBlast(0,blast,shell,victim,point,normal,radius);
        flight={};
        return true;
    }
    flight.entity=ENTITYNUM_NONE;
    const auto* player=&g_entities[0];
    auto* owner=shell->owner;
    if (owner==player && !flight.caught) {
        flight.normal=true;
        flight.blast=xyz(point)+xyz(normal);
        return true;
    }
    if (!owner || shell->lastEnemy!=player || !victim || !victim->client || !KJA_CompOpponents(owner,victim)) {
        flight={};
        return true;
    }
    uint32_t source=0,sourceGen=0,target=0,targetGen=0;
    if (KJA_CompIdentity(owner,source,sourceGen) && sourceGen &&
        KJA_CompIdentity(victim,target,targetGen) && (targetGen || victim==player)) {
        if (victim==player) targetGen=0; // player identity is already pinned by the paid key
        flight.redirected={flight.key,wr::Reflected,source,sourceGen,target,targetGen,GetTickCount()};
    }
    return true;
}

#pragma once
// SPEEDFX13J, include only from kja_game.cpp. Version-2 heartbeat prevents partial-install flag confusion.
#include "protocol/forcejka_wire_SPEEDFX13J_v002.h"
#include "protocol/speed_policy_SPEEDFX13J_v002.h"
namespace kja_forcejka_speed {
static kja_forcejka_wire::Mapping wire;
static kja_forcewheel50_wire::Mapping wheelWire;
static bool wheelClock=false;
static bool owned=false,yielded=false,playing=false;static float last=1.f;
static char before[64]{};static uint32_t epoch=0,tier=0;static int priorLoop=0,ourLoop=0;
static cvar_t* timeScale=nullptr;static uint64_t lastQpc=0;
static float world=1.f;
static cvar_t *smooth=nullptr,*cadenceOn=nullptr,*worldHz=nullptr,*serverFps=nullptr;
static bool fpsOwned=false,fpsYielded=false;static int fpsLast=0;static char fpsBefore[64]{};
static cvar_t* soundAllow=nullptr;static char soundBefore[1024]{},soundOwned[1024]{};static bool soundLease=false;
static void SoundAllow(){
    if(!soundAllow)soundAllow=gi.cvar("kja_snd_allow","sound/weapons/saber/",CVAR_ARCHIVE);
    if(strstr(soundAllow->string,"sound/weapons/force/speed")||!strcmp(soundAllow->string,"*"))return;
    if(strlen(soundAllow->string)+64>=sizeof soundBefore)return;
    Q_strncpyz(soundBefore,soundAllow->string,sizeof soundBefore);
    Q_strncpyz(soundOwned,va("%s;sound/weapons/force/speed",soundBefore),sizeof soundOwned);
    gi.cvar_set("kja_snd_allow",soundOwned);soundLease=true;
}
static void RestoreCadence(){
    if(fpsOwned&&serverFps&&serverFps->integer==fpsLast)gi.cvar_set("sv_fps",fpsBefore);
    fpsOwned=false;fpsYielded=false;
}
static void Restore(const char* why){
    RestoreCadence();
    if(owned&&timeScale&&fabsf(timeScale->value-last)<.001f)gi.cvar_set("timescale",before);
    if(owned)gi.Printf("FORCEJKA speed restore reason=%s prior=%s current=%.3f\n",why,before,timeScale?timeScale->value:1.f);
    if(wheelClock)gi.Printf("FORCEWHEEL50 peer_clock release reason=%s scale=%.3f\n",why,timeScale?timeScale->value:1.f);
    wheelClock=false;
    owned=false;world=1.f;
    if(soundLease&&soundAllow&&!strcmp(soundAllow->string,soundOwned))gi.cvar_set("kja_snd_allow",soundBefore);
    soundLease=false;
    auto* e=&g_entities[0];
    if(playing&&e->s.loopSound==ourLoop)e->s.loopSound=priorLoop;
    playing=false;tier=0;lastQpc=0;
}
static bool Heartbeat(const kja_k2_block& in,kja_forcejka_wire::Host& h){
    if(!wire.open(false)||!kja_forcejka_wire::read(wire.data,h))return false;
    LARGE_INTEGER frequency{};QueryPerformanceFrequency(&frequency);
    const uint64_t now=kja::now(),freq=uint64_t(frequency.QuadPart);
    kja_loadout gear{};kja_get_loadout(&in,&gear);const auto movement=kja_get_throw(&in);
    return freq&&h.qpc&&now>=h.qpc&&now-h.qpc<=freq/4&&h.player==gear.player_id
        &&h.epoch&&h.epoch==KJA_CombatHostEpoch()&&h.tier<=3
        &&h.tier==kja_speed_tier(&movement)&&(h.slow&~3u)==0;
}
static bool ClockLease(const kja_k2_block& in){
    // This retains only a clock. It grants no Pmove/input/pose ownership, and never relaxes ReadInput's freeze.
    if(!kja::fresh(in)||(in.flags&KJA_K2_GUI_OPEN)||!(in.flags&KJA_K2_FOREGROUND)
        ||!(in.flags&KJA_K2_RUNNING)||in.combat_mode!=KJA_COMBAT_ACTION||kja_script_blocked(&in)
        ||in.player_owner!=KJA_OWNER_K2||!g_entities[0].client||g_entities[0].health<=0)return false;
    kja_forcejka_wire::Host h;
    return Heartbeat(in,h)&&h.tier&&(h.slow&2u)!=0;
}
static bool Boundary(const kja_k2_block& in,bool allowed){
    if(!allowed||!kja::fresh(in)||(in.flags&KJA_K2_GUI_OPEN)||!(in.flags&KJA_K2_FOREGROUND)
        ||!(in.flags&KJA_K2_PASSTHROUGH)||in.player_owner!=KJA_OWNER_JA||kja_script_blocked(&in)){
        if(ClockLease(in))return true;
        Restore("boundary");return false;
    }
    return true;
}
static void Cadence(float scale){
    if(!cadenceOn)cadenceOn=gi.cvar("kja_speed_cadence","1",CVAR_ARCHIVE);
    if(!worldHz)worldHz=gi.cvar("kja_speed_world_hz","50",CVAR_ARCHIVE);
    if(!serverFps)serverFps=gi.cvar("sv_fps","20",0);
    if(!cadenceOn->integer){RestoreCadence();return;}
    if(fpsOwned&&serverFps->integer!=fpsLast){fpsOwned=false;fpsYielded=true;
        gi.Printf("SPEEDFX13J cadence yielded external_sv_fps=%d\n",serverFps->integer);}
    if(fpsYielded||serverFps->integer<1)return;
    if(!fpsOwned){Q_strncpyz(fpsBefore,serverFps->string,sizeof fpsBefore);fpsLast=serverFps->integer;fpsOwned=true;}
    // Do not lower a pre-existing high server cadence. Only our own lease is restored.
    const int want=std::max(atoi(fpsBefore),kja_speedfx13j::cadence(scale,worldHz->integer));
    if(want!=fpsLast){char value[32]{};sprintf(value,"%d",want);gi.cvar_set("sv_fps",value);fpsLast=want;}
}

static unsigned WheelPercent(const kja_k2_block& in){
    // Only the same live Action player may request wheel time. Ordinary Force Speed keeps its own lease.
    if(in.combat_mode!=KJA_COMBAT_ACTION||in.player_owner!=KJA_OWNER_JA||!(in.flags&KJA_K2_RUNNING))return 100;
    static uint64_t nextOpen=0;
    const uint64_t now=GetTickCount64();
    if(!wheelWire.packet&&now>=nextOpen){nextOpen=now+500;wheelWire.open(false);}
    kja_forcewheel50_wire::Request req;
    if(!wheelWire.receive(req))return 100;
    if(!req.at||now<req.at||now-req.at>350){wheelWire.close();return 100;}
    if(!timeScale)timeScale=gi.cvar("timescale","1",0);
    if(yielded||fabsf(timeScale->value-(owned?last:1.f))>.001f)return 100;
    kja_loadout gear{};kja_get_loadout(&in,&gear);
    if(req.player!=gear.player_id||!req.epoch||req.epoch!=KJA_CombatHostEpoch())return 100;
    kja_forcejka_wire::Host identity;
    if(!wire.open(false)||!kja_forcejka_wire::read(wire.data,identity)||identity.player!=req.player||
       identity.area!=req.area||identity.epoch!=req.epoch)return 100;
    InterlockedExchange64(&wheelWire.packet->ready,LONG64(now));
    return req.percent>=10&&req.percent<100?req.percent:100;
}
static void Frame(gentity_t* ent,const kja_k2_block& in,bool live,bool frozen){
    if(!kja::fresh(in))wheelWire.close();
    if(wheelClock&&(!live||frozen||in.player_owner!=KJA_OWNER_JA||in.combat_mode!=KJA_COMBAT_ACTION))
        Restore("wheel_boundary");
    if(!Boundary(in,live&&!frozen&&ent&&ent->client&&ent->health>0))return;
    if(!live||frozen||!ent||!ent->client||ent->health<=0)return;
    const unsigned wheelPercent=WheelPercent(in);
    const bool wheelNow=wheelPercent<100;
    kja_forcejka_wire::Host h;
    if(!Heartbeat(in,h)){
        if(!wheelNow){Restore("stale_or_identity");return;}
        h={};h.epoch=KJA_CombatHostEpoch();
    }
    LARGE_INTEGER frequency{};QueryPerformanceFrequency(&frequency);
    const uint64_t now=kja::now(),freq=uint64_t(frequency.QuadPart);
    if(epoch!=h.epoch){Restore("epoch");epoch=h.epoch;yielded=false;}
    if(!h.tier&&!wheelNow){Restore("effect_end");yielded=false;return;}
    if(h.fx&&!playing){
        SoundAllow();G_Sound(ent,G_SoundIndex("sound/weapons/force/speed.wav"));
        priorLoop=ent->s.loopSound;ourLoop=G_SoundIndex("sound/weapons/force/speedloop.wav");
        if(!priorLoop)ent->s.loopSound=ourLoop;
        playing=true;gi.Printf("FORCEJKA speed sound tier=%u start=speed.wav loop=speedloop.wav\n",h.tier);
    }else if(!h.fx&&playing){if(ent->s.loopSound==ourLoop)ent->s.loopSound=priorLoop;playing=false;}
    if(!timeScale)timeScale=gi.cvar("timescale","1",0);
    if(!smooth)smooth=gi.cvar("kja_speed_smooth","1",CVAR_ARCHIVE);
    const float speedWant=(h.slow&1u)&&h.tier>=2?(h.tier==2?.5f:.25f):1.f;
    const float want=wheelNow?float(wheelPercent)*.01f:speedWant;
    if(owned&&fabsf(timeScale->value-last)>.001f){Restore("external_clock_owner");yielded=true;}
    if(want>=1.f){if(owned)Restore("rank_or_switch");world=1.f;return;}
    if(yielded)return;
    const bool entering=!owned;
    if(!owned){
        if(fabsf(timeScale->value-1.f)>.001f){yielded=true;return;}
        Q_strncpyz(before,timeScale->string,sizeof before);owned=true;last=timeScale->value;
    }
    const float real_dt=lastQpc&&now>=lastQpc?float(double(now-lastQpc)/double(freq)):.008f;lastQpc=now;
    const float next=wheelNow?want:kja_speedfx13j::ease_clock(last,want,real_dt,smooth->integer!=0);
    if(fabsf(last-next)>.000001f){char value[32]{};sprintf(value,"%.6f",double(next));gi.cvar_set("timescale",value);last=timeScale->value;}
    Cadence(last);
    if(wheelClock!=wheelNow)gi.Printf("FORCEWHEEL50 peer_clock %s scale=%.3f sv_fps=%d\n",
        wheelNow?"acquire":"handoff",last,serverFps?serverFps->integer:0);
    wheelClock=wheelNow;
    if(entering||tier!=h.tier)
        gi.Printf("SPEEDFX13J clock tier=%u scale=%.3f target=%.2f smooth=%d sv_fps=%d real_hz=%d player=stock_inverse_timescale npc=JA missile=JA k2_damage=native\n",
            h.tier,last,want,smooth->integer,serverFps?serverFps->integer:0,worldHz?worldHz->integer:0);
    tier=h.tier;world=last;
}
}
bool KJA_ForceSpeedPlayer(const playerState_t* ps){
    return ps&&ps->clientNum==0&&kja_forcejka_speed::owned&&!kja_forcejka_speed::wheelClock&&kja_forcejka_speed::world<1.f;
}

// Included after the existing KNOCK01 helper in the NPC translation unit.
// No damage, saves or JA ForceThrow call: only the native-effect receipt may move the body.
cvar_t* force13cv=nullptr;float force13wave=80.f;
kja_forcepwr13_wire::Mapping force13map;kja_forcepwr13_wire::Host force13host;
uint64_t force13seen[8]{};uint32_t force13epoch=0;
#include "kja_pushdist_PUSHDIST13P_v001.inl"
void force13read(){
    push13Config();
    if(!force13cv){force13cv=gi.cvar("kja_force_power_motion13j","1",CVAR_ARCHIVE);
        gi.Printf("FORCEPWR13J JA config enabled=%d wave_push=80 knock_owner=KNOCK01 whirlwind_owner=K2\n",force13cv->integer);}
    force13host={};
    kja_forcepwr13_wire::Host next;
    if(force13map.open(false)&&kja_forcepwr13_wire::read(force13map.data,next))force13host=next;
    if(force13epoch!=k2.host_epoch){for(auto& x:force13seen)x=0;force13epoch=k2.host_epoch;}
}
bool force13apply(gentity_t* e,unsigned i,uint32_t id,uint32_t gen,uint32_t owner,uint32_t bits){
    if(e&&i<8&&push13Flying(e)){push13Tick(e,i);return true;}
    using namespace kja_forcepwr13_wire;
    if(!force13cv||!force13cv->integer||!usable||!e||!e->client||e->health<=0||i>=8||
       !force13host.enabled||force13host.epoch!=k2.host_epoch||force13host.area!=k2.area_id||
       force13host.player!=k2.player_id||!kja_npc::fresh(force13host.qpc,kja_npc::now(),kja_npc::frequency()))return false;
    const auto& r=force13host.records[i];const auto now=kja_npc::now(),freq=kja_npc::frequency();
    constexpr uint32_t transferredAir=0x80000000u;
    const bool air=(r.padding&transferredAir)!=0;
    if(r.target!=id||r.generation!=gen||r.owner!=owner||!r.effect||!r.qpc||r.qpc>now||!freq||now-r.qpc>freq*600/1000||
       (r.kind!=Push&&r.kind!=Wave)||(!air&&!(bits&KJA_NPC_E_KNOCKDOWN)))return false;
    if(force13seen[i]==r.effect)return true;
    force13seen[i]=r.effect; // never replay a refusal or manufacture a second knockdown
    if (air) {
        if (i>=KJA_NPC_SLOTS || r.caster!=k2.player_id ||
            !jetstate241::currentHit(slots[i].jetFlight.started,r.qpc,r.qpc) ||
            !KJA_JetstateBeginControl(e,&g_entities[0],KJA_JetControl::Push,r.effect)) return false;
        push13Begin(e,i,r);
        if (!push13Flying(e)) KJA_JetstateEndControl(e,KJA_JetControl::Push,r.effect,false);
        return true;
    }
    // Push is the existing native sidecar family (player Push/Pull). Wave and incoming casts never qualify.
    knock01Begin(id,gen,2500,r.kind==Push&&r.caster==k2.player_id?r.effect:0);
    auto* lease=knock01Lease(e);
    if(!lease||!lease->active)return false;
    if(push13Begin(e,i,r))return true;
    bool impulse=false;
    if(r.kind==Wave){
        vec3_t dir={r.direction[0],r.direction[1],.35f};
        const float d2=dir[0]*dir[0]+dir[1]*dir[1];
        if(std::isfinite(d2)&&d2>.99f&&d2<1.01f&&!(e->flags&FL_NO_KNOCKBACK)){
            vec3_t before;VectorCopy(e->client->ps.velocity,before);
            VectorNormalize(dir);G_Throw(e,dir,force13wave);
            impulse=DistanceSquared(before,e->client->ps.velocity)>.01f;
            if(impulse)e->client->ps.groundEntityNum=ENTITYNUM_NONE;
            e->forcePushTime=level.time+600;
        }
    }
    gi.Printf("FORCEPWR13J JA ran target=%08x effect=%llu kind=%s down_ms=2500 impulse=%d velocity=%.2f,%.2f,%.2f\n",id,r.effect,r.kind==Wave?"wave":"push",int(impulse),double(e->client->ps.velocity[0]),double(e->client->ps.velocity[1]),double(e->client->ps.velocity[2]));
    return true;
}

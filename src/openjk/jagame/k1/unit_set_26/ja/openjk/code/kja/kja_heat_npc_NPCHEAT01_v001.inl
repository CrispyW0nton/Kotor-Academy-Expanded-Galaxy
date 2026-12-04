// GPL-2.0-only. NPCHEAT01 v001 (Fable 2026-11-09): the NPC-only half of the ancestor HEAT01 v001 (kja_heat_HEAT01_v001.inl).
// Included once in the combat TU directly after kja_blasters_impl_BLASTER01_v001.inl. It reuses that file's live cfg, status
// block and event ring (namespace kja_heat_ja) and never touches the player's gun, tune or the GUNPLAY01 charge/heat policy.
//   * AIDROID02 / ENEMYAI05 fire owners call KJA_HeatNpcGate before a shot and KJA_HeatNpcShot after it.
//   * Off (gate true, gap 1, no state) when the cfg is not live, KJA is not active, the bridge key heat01_npc=0 (F_NPC) or the
//     NPC's weapon family has no heat: byte for byte the no-heat cadence.
//   * Stock trooper ShootThink, NPC spread and NPC bolt speed from the ancestor are NOT restored here (no current caller).
// Log (cfg F_LOG): "HEAT01 npc ..." on a vent or lockout.
namespace kja_heat_ja {
    // One heat state per JA entity, keyed by the owned grant identity.
    struct Npc { uint32_t id=0,generation=0,fam=0;int last=0;bool valid=false;kja_heat::NpcGun gun; };
    static Npc npcs[MAX_GENTITIES];
    static cvar_t *sndNpcVent=nullptr,*sndDroidVent=nullptr;static int npcSweepAt=-1;
    static void npcCvars(){
        if(sndNpcVent)return;   // same names and defaults as the ancestor; not CVAR_ARCHIVE
        sndNpcVent=gi.cvar("kja_heat01_snd_npc_vent","sound/effects/air_burst.mp3",0);
        sndDroidVent=gi.cvar("kja_heat01_snd_droid_vent","sound/chars/remote/misc/hiss.wav",0);
    }
    static const kja_heat::Cfg* npcLive(){return cfgLive&&active?&cfg:nullptr;}
    static bool npcDroid(const gentity_t* e){
        if(!e||!e->client)return false;
        switch(e->client->NPC_class){case CLASS_ASSASSIN_DROID:case CLASS_REMOTE:case CLASS_SEEKER:case CLASS_PROBE:case CLASS_MARK1:
            case CLASS_MARK2:case CLASS_SENTRY:case CLASS_INTERROGATOR:return true;default:return false;}
    }
    static uint32_t npcFam(gentity_t* e,kja_npc_attack& a){
        if(!e||e->s.number<=0||e->s.number>=MAX_GENTITIES||!KJA_NpcAttackInfo(e,a))return kja_heat::FamNone;
        const auto& w=a.right.weapon_class==KJA_W_NONE?a.left:a.right;return kja_heat::family_of(w.weapon_class);
    }
    // Owned NPC records whose body left: forget (once per game frame).
    static void npcSweep(){
        if(npcSweepAt==level.time)return;npcSweepAt=level.time;
        for(int i=1;i<MAX_GENTITIES;++i)if(npcs[i].valid&&(!g_entities[i].inuse||!KJA_NpcOwned(&g_entities[i])))npcs[i]=Npc{};
    }
    // Step (or reset) the NPC heat of e. Returns the record when NPC heat applies to it.
    static Npc* npcStep(gentity_t* e,bool reckless){
        const kja_heat::Cfg* c=npcLive();kja_npc_attack a{};const uint32_t f=npcFam(e,a);
        if(!kja_heat::npc_on(c,f))return nullptr;
        Npc& n=npcs[e->s.number];
        if(!n.valid||n.id!=a.id||n.generation!=a.generation||n.fam!=f){n=Npc{};n.valid=true;n.id=a.id;n.generation=a.generation;n.fam=f;n.last=level.time;}
        n.gun.reckless=reckless;
        const int dt=level.time-n.last;n.last=level.time;
        if(dt>0&&dt<5000)kja_heat::npc_step(n.gun,kja_heat::tune(c->fam[f]),kja_heat::npc_tune(c->npc),float(dt));
        return &n;
    }
    static void npcEvent(uint32_t kind,gentity_t* e,const Npc& n,int value_ms){
        kja_heat::Event v{};v.seq=++status.event_head;v.kind=kind;v.k2_id=n.id;v.fam=n.fam;
        float m[3];
        if(e->client&&e->client->renderInfo.mPCalcTime>=level.time-2*FRAMETIME){
            m[0]=e->client->renderInfo.muzzlePoint[0];m[1]=e->client->renderInfo.muzzlePoint[1];m[2]=e->client->renderInfo.muzzlePoint[2];}
        else{m[0]=e->currentOrigin[0];m[1]=e->currentOrigin[1];m[2]=e->currentOrigin[2]+(e->client?float(e->client->ps.viewheight):0.f);}
        const float u=metres>0.f?metres:36.f;
        v.point[0]=m[0]/u;v.point[1]=m[1]/u;v.point[2]=m[2]/u;v.heat_x100=int(n.gun.heat*100.f);v.value_ms=value_ms;v.entity=e->s.number;
        status.events[(v.seq-1u)%kja_heat::EventRing]=v;
    }
    static void npcCue(gentity_t* e,Npc& n,int ev){
        if(ev==kja_heat::NE_NONE)return;
        const kja_heat::Cfg* c=npcLive();if(!c)return;
        const auto nt=kja_heat::npc_tune(c->npc);const bool vent=ev==kja_heat::NE_VENT;
        if(vent)++status.npc_vents;else ++status.npc_locks;
        cvar_t* snd=npcDroid(e)?sndDroidVent:sndNpcVent;
        if(snd&&snd->string&&snd->string[0])G_SoundOnEnt(e,CHAN_AUTO,snd->string);
        npcEvent(vent?kja_heat::EV_NPC_VENT:kja_heat::EV_NPC_LOCK,e,n,int(vent?nt.vent_ms:nt.lock_ms));
        if(c->flags&kja_heat::F_LOG)gi.Printf("HEAT01 npc ent=%d id=%08x fam=%s shots=%u heat=%.0f %s_ms=%d reckless=%d\n",e->s.number,n.id,
            kja_heat::fam_name(n.fam),n.gun.shots,n.gun.heat,vent?"vent":"lock",int(vent?nt.vent_ms:nt.lock_ms),int(n.gun.reckless));
    }
}
// May this owned NPC fire now? gapScale stretches its cadence with heat. True with gap 1 whenever NPC heat does not apply.
bool KJA_HeatNpcGate(gentity_t* ent,bool reckless,float* gapScale){
    using namespace kja_heat_ja;if(gapScale)*gapScale=1.f;
    npcCvars();npcSweep();
    const kja_heat::Cfg* c=npcLive();if(!c||!ent)return true;
    Npc* n=npcStep(ent,reckless&&(c->flags&kja_heat::F_RECKLESS_HEAVY));if(!n)return true;
    if(gapScale)*gapScale=kja_heat::npc_gap_scale(n->gun,kja_heat::npc_tune(c->npc));
    return kja_heat::npc_ready(n->gun);
}
// The owned NPC fired one shot (the caller already passed the gate this command).
void KJA_HeatNpcShot(gentity_t* ent){
    using namespace kja_heat_ja;const kja_heat::Cfg* c=npcLive();if(!c||!ent||ent->s.number<=0||ent->s.number>=MAX_GENTITIES)return;
    Npc& n=npcs[ent->s.number];kja_npc_attack a{};const uint32_t f=npcFam(ent,a);
    if(!n.valid||n.id!=a.id||!kja_heat::npc_on(c,f))return;
    ++status.npc_shots;
    npcCue(ent,n,kja_heat::npc_fire(n.gun,kja_heat::tune(c->fam[f]),kja_heat::npc_tune(c->npc)));
}

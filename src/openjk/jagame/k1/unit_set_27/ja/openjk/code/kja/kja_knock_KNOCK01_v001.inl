// Included in the NPC translation unit after forcedKnockdown and knockDir.
cvar_t* knock01cv=nullptr;
struct KnockLease{uint32_t host=0,id=0,gen=0,owner=0;int entity=-1,until=0,immune=0;bool active=false;uint64_t playerPushEffect=0;int pose=-1;};
KnockLease knock01lease[KJA_NPC_SLOTS+1]{};
bool knock01On(){
    if(!knock01cv){knock01cv=gi.cvar("kja_creature_knockdown01","1",CVAR_ARCHIVE);
        gi.Printf("KNOCK01 JA config enabled=%d native=forcedKnockdown getup=PM_GettingUpFromKnockDown immunity_ms=1500\n",knock01cv->integer);}
    return knock01cv->integer!=0;
}
KnockLease* knock01Lease(const gentity_t* e){
    if(!e||!e->client||!knock01On())return nullptr;
    const int i=e->s.number==0?int(KJA_NPC_SLOTS):slotIndex(e);
    if(i<0)return nullptr;auto& z=knock01lease[i];
    const bool match=usable&&e->health>0&&z.host==k2.host_epoch&&z.entity==e->s.number&&
        (i==KJA_NPC_SLOTS?z.id==k2.player_id:
        live(slots[i])&&z.id==slots[i].id&&z.gen==slots[i].generation&&z.owner==slots[i].epoch);
    if(!match){z={};return nullptr;}
    // CRUSH02: held victims use kja_stun_body::KnockLease because their Pmove is skipped.
    const uint32_t heldMask=i==KJA_NPC_SLOTS?k2.player.effects:slots[i].grant.effects;
    if(kja_stun::held(heldMask)||KJA_GripOwns_CRUSH03(const_cast<gentity_t*>(e))){z={};return nullptr;}
    if(z.active&&level.time>=z.until&&!PM_InKnockDown(&e->client->ps)){
        z.active=false;z.immune=level.time+1500;
        gi.Printf("KNOCK01 JA getup_done target=%08x immunity_ms=1500\n",z.id);
    }
    return &z;
}
bool knock01Hold(gentity_t* e){
    auto* z=knock01Lease(e);if(!z||!z->active||level.time>=z->until)return false;
    auto& ps=e->client->ps;const int left=z->until-level.time;
    ps.legsAnimTimer=std::max(ps.legsAnimTimer,left);ps.torsoAnimTimer=std::max(ps.torsoAnimTimer,left);
    return true;
}
bool knock01Input(gentity_t* e,usercmd_t* cmd){
    auto* z=knock01Lease(e);if(!z||!z->active)return false;
    if(cmd)kja_stun::hold_input(*cmd);return true;
}
void knock01Begin(uint32_t target,uint32_t generation,unsigned ms,uint64_t playerPushEffect=0){
    if(!knock01On()||!usable||ms<2000||ms>3000)return;
    gentity_t* e=nullptr;int i=-1;
    if(target==k2.player_id){i=KJA_NPC_SLOTS;e=&g_entities[0];}
    else for(int j=0;j<int(KJA_NPC_SLOTS);++j)if(slots[j].id==target&&slots[j].generation==generation&&slots[j].state==KJA_NPC_JA_ACTIVE&&live(slots[j])){i=j;e=slots[j].ent;break;}
    if(!e||!e->client||e->health<=0)return; // K2-owned victims stay entirely on the K2 effect path.
    const uint32_t heldMask=i==KJA_NPC_SLOTS?k2.player.effects:slots[i].grant.effects;
    if(kja_stun::held(heldMask)||KJA_GripOwns_CRUSH03(e))return; // the existing held KnockLease also owns flight after native expiry
    auto* old=knock01Lease(e);if(old&&(old->active||level.time<old->immune))return;
    auto& z=knock01lease[i];z={};z.host=k2.host_epoch;z.id=target;z.entity=e->s.number;
    if(i<int(KJA_NPC_SLOTS)){z.gen=slots[i].generation;z.owner=slots[i].epoch;}
    vec3_t dir;knockDir(e,nearestOwned(e),dir);forcedKnockdown(e,dir,0);
    if(!PM_InKnockDown(&e->client->ps)){z={};return;}
    z.playerPushEffect=playerPushEffect;z.pose=e->client->ps.legsAnim;
    z.until=level.time+int(ms);z.active=true;knock01Hold(e);
    gi.Printf("KNOCK01 JA down target=%08x ms=%u anim=%d\n",target,ms,e->client->ps.legsAnim);
}

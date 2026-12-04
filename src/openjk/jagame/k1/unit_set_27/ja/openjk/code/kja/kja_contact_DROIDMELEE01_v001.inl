// DROIDMELEE01 v001 (Claude 2026-10-09; design research/droidmelee01_v001/DROIDMELEE01_DESIGN_v001.md section 5, G1).
// JA-side body-contact floor. Included ONCE by kja_npc_ENEMY01_v002_STEALTH01_v005.cpp right after
// kja_enemyai_ENEMYAI04_v001.inl, so it uses that translation unit's slots[], live(), slotIndex() and
// kja_eai04_game::unitsPerMetre(); kja_enemyai_AIDROID02_v002.inl, kja_enemyai05_ENEMYAI05_v003.inl and KJA_NpcMeleeCmd use it.
// Only grants whose ENEMYAI05 extension word carries the capability bit (K2 [kja] capability=..., non-humanoid bodies) are
// touched: before forwardmove/rightmove are written, the inward radial component of the move is removed when the predicted
// distance to the player or a JA-owned party member would drop below the floor (K2 hitradius(self) + hitradius(player) +
// contact_margin_m, packed by the bridge). The K2 ingest clamp (enemy_runtime G2) stays the hard guarantee.
// Log (cvar kja_eai05_log, at most every 5 s per slot): ENEMYAI05 contact_floor id=.. by=ENEMYAI05|AIDROID02|ENEMY03 dist=.. floor=..
namespace kja_dm01_game {
int logAt[KJA_NPC_SLOTS]{};uint32_t clamps[KJA_NPC_SLOTS]{};uint32_t clampIds[KJA_NPC_SLOTS]{};
cvar_t* logging=nullptr;
bool logOn(){if(!logging)logging=gi.cvar("kja_eai05_log","1",0);return logging&&logging->integer;}
// The player and every party member JA owns (never the mover itself).
int party(const gentity_t* self,const gentity_t** out,int max){
    int n=0;const gentity_t* pl=&g_entities[0];
    if(pl->inuse&&pl->client&&pl->health>0&&pl!=self&&n<max)out[n++]=pl;
    for(int j=0;j<int(KJA_NPC_SLOTS)&&n<max;++j){const Slot& o=slots[j];
        if(o.state!=KJA_NPC_JA_ACTIVE||!live(o)||o.ent==self||!kja_companion::ally(o.grant)||!o.ent->client||o.ent->health<=0)continue;
        out[n++]=o.ent;}
    return n;
}
// (mx,my) = world move direction of this think (may shrink: the usercmd scales with it), stepM = metres it covers.
bool clampMove(gentity_t* e,int i,float& mx,float& my,float stepM,float floorM,const char* who){
    if(!e||!(floorM>0.f))return false;
    if(i>=0&&i<int(KJA_NPC_SLOTS)&&hull50Active(slots[i]))return false;
    const float m=kja_eai04_game::unitsPerMetre();
    const gentity_t* t[KJA_NPC_SLOTS+1];const int n=party(e,t,int(KJA_NPC_SLOTS)+1);bool any=false;float dmin=1e9f;
    for(int k=0;k<n;++k){
        const float tx=(t[k]->currentOrigin[0]-e->currentOrigin[0])/m,ty=(t[k]->currentOrigin[1]-e->currentOrigin[1])/m;
        const float d=sqrtf(tx*tx+ty*ty);if(d>kja_dm01::PartyScanM+floorM)continue;
        if(kja_dm01::inward_clamp(mx,my,tx,ty,stepM,floorM)){any=true;if(d<dmin)dmin=d;}
    }
    if(any&&i>=0&&i<int(KJA_NPC_SLOTS)){
        if(clampIds[i]!=slots[i].id){clampIds[i]=slots[i].id;clamps[i]=0;logAt[i]=0;}
        ++clamps[i];
        if(logOn()&&level.time>=logAt[i]){logAt[i]=level.time+5000;
            gi.Printf("ENEMYAI05 contact_floor id=%08x by=%s dist=%.2f floor=%.2f clamps=%u\n",slots[i].id,who,dmin,floorM,clamps[i]);}
    }
    return any;
}
// Legacy ENEMY03 path (ENEMYAI05 off): the Grenadier chase of a non-humanoid melee grant stops at the floor.
void meleeClamp(gentity_t* e,usercmd_t* cmd){
    const int i=slotIndex(e);if(i<0||!cmd||!e->client||!kja_enemy03::valid(slots[i].grant))return;
    const kja_eai05::Ext x=kja_eai05::ext_unpack(slots[i].grant.profile_id);if(!x.cap)return;
    const float floorM=kja_eai05::ext_floor_m(x);if(!(floorM>0.f)||(!cmd->forwardmove&&!cmd->rightmove))return;
    const float yaw=SHORT2ANGLE(cmd->angles[YAW]+e->client->ps.delta_angles[YAW]);
    vec3_t f,r,ang={0,yaw,0};AngleVectors(ang,f,r,nullptr);
    float mx=(f[0]*cmd->forwardmove+r[0]*cmd->rightmove)/127.f,my=(f[1]*cmd->forwardmove+r[1]*cmd->rightmove)/127.f;
    const float m=kja_eai04_game::unitsPerMetre();const float mps=float(e->client->ps.speed>0?e->client->ps.speed:150)/m;
    if(!clampMove(e,i,mx,my,mps*.1f,floorM,"ENEMY03"))return;
    auto q=[](float v){const float c=v*127.f;return (signed char)(c>127.f?127:c<-127.f?-127:int(c));};
    cmd->forwardmove=q(mx*f[0]+my*f[1]);cmd->rightmove=q(mx*r[0]+my*r[1]);
}
}

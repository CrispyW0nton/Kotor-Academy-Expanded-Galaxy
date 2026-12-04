// Included in the NPC unit after its ordinary ally spawn helper.
namespace ajFighter {
Slot body{};
aj328::Channel channel;
aj328::Snapshot witness{};
aj328::Row row{};
uint32_t usedTicket=0, usedEpoch=0;
int bladeAt=0,muzzle=-1,fadeEnd=0,spawnFreeTime=0;
bool own(const gentity_t* e){
    return e && e==body.ent && begun(body) && e->freetime==spawnFreeTime &&
        e->NPC_type && !Q_stricmp(e->NPC_type,"aj328_reborn");
}
void echo(unsigned alive) {
    if(row.ticket && channel.data)
        aj328::publish(channel.data->peer,aj328::Echo{row.session,row.epoch,row.caster,row.actor,row.ticket,GetTickCount(),alive});
}
void remove() {
    echo(0);
    if(own(body.ent)){
        auto* e=body.ent;
        if(!fadeEnd)G_Sound(e,G_SoundIndex("sound/weapons/saber/enemy_saber_off.wav"));
        auto& p=g_entities[0];
        if(p.client && p.client->ps.saberLockEnemy==body.number){
            p.client->ps.saberLockEnemy=ENTITYNUM_NONE;p.client->ps.saberLockTime=0;
        }
        for(auto& s:slots)if(begun(s) && s.ent->enemy==e)G_ClearEnemy(s.ent);
        int saber=e->client->ps.saberEntityNum;
        if(saber>0 && saber<ENTITYNUM_WORLD && g_entities[saber].inuse && g_entities[saber].owner==e)
            G_FreeEntity(&g_entities[saber]);
        G_FreeEntity(e);
    }
    body=Slot{};row={};fadeEnd=0;muzzle=-1;bladeAt=0;
}
bool usableRow() {
    return !fadeEnd && live(body) && own(body.ent) && usable && KJA_CombatActive() &&
        aj328::current(row,KJA_Aj328Session(),KJA_CombatHostEpoch(),KJA_CombatPlayerId(),GetTickCount());
}
bool target(gentity_t* e) {
    uint32_t id=0,gen=0;
    return usableRow() && e && e!=body.ent && e->health>0 && KJA_CompIdentity(e,id,gen) &&
        id!=row.caster && id!=row.actor && aj328::allowed(witness,id,gen);
}
void hit(int amount) {
    if(!usableRow() || amount<=0)return;
    auto* e=body.ent;
    if(amount<e->health){e->health-=amount;e->client->ps.stats[STAT_HEALTH]=e->health;return;}
    fadeEnd=level.time+2000;
    e->takedamage=qfalse;e->contents=0;e->clipmask=0;e->flags|=FL_NOTARGET;
    e->NPC->scriptFlags|=SCF_DONT_FIRE;e->client->ps.SaberDeactivate();
    G_ClearEnemy(e);e->s.loopSound=0;
    e->s.powerups|=(1<<PW_CLOAKED)|(1<<PW_UNCLOAKING);
    e->client->ps.powerups[PW_CLOAKED]=fadeEnd+1;
    e->client->ps.powerups[PW_UNCLOAKING]=fadeEnd;
    e->e_ThinkFunc=thinkF_NULL;e->nextthink=0;gi.linkentity(e);
    G_Sound(e,G_SoundIndex("sound/weapons/saber/enemy_saber_off.wav"));echo(2);
}
void frame(bool connected) {
    aj328::Snapshot snap{};aj328::Row next{};
    if(connected && channel.open(false) && aj328::read(channel.data->host,snap)){
        for(const auto& r:snap.rows)if(aj328::current(r,KJA_Aj328Session(),KJA_CombatHostEpoch(),
            KJA_CombatPlayerId(),GetTickCount())){next=r;break;}
    } else if(connected && channel.data && row.ticket &&
        aj328::current(row,KJA_Aj328Session(),KJA_CombatHostEpoch(),KJA_CombatPlayerId(),GetTickCount()))return;
    if(row.ticket && (row.ticket!=next.ticket || row.actor!=next.actor || row.epoch!=next.epoch ||
       row.session!=next.session || !own(body.ent))){remove();}
    if(!next.ticket)return;
    witness=snap;
    if(!row.ticket) {
        if((usedEpoch==next.epoch && usedTicket>=next.ticket) ||
           !(std::isfinite(next.x)&&std::isfinite(next.y)&&std::isfinite(next.z)&&std::isfinite(next.yaw)))return;
        usedEpoch=next.epoch;usedTicket=next.ticket;row=next;
        kja_npc_grant g{};g.flags=kja_companion::Ally;g.object_id=row.actor;
        g.feet={row.x,row.y,row.z};g.yaw=row.yaw*float(M_PI)/180.f;
        Q_strncpyz(g.npc_type,"aj328_reborn",sizeof(g.npc_type));
        if(!spawn(body,g)){remove();return;}
        auto* e=body.ent;spawnFreeTime=e->freetime;
        if(!own(e) || e->client->NPC_class!=CLASS_REBORN || e->e_ThinkFunc==thinkF_NPC_Begin){remove();return;}
        e->NPC->scriptFlags|=SCF_CHASE_ENEMIES;
        if(k2.reserved[2])e->NPC->followDist=float(k2.reserved[2])*.01f*metres;
        kja_tame::apply_team(e,true,TEAM_PLAYER,TEAM_ENEMY,&g_entities[0]);
        auto& ps=e->client->ps;
        ChangeWeapon(e,WP_SABER);ps.SaberActivate();
        ps.forcePowersKnown=(1<<FP_SABER_OFFENSE)|(1<<FP_SABER_DEFENSE);
        ps.forcePowersActive=0;std::memset(ps.forcePowerLevel,0,sizeof(ps.forcePowerLevel));
        ps.forcePowerLevel[FP_SABER_OFFENSE]=ps.forcePowerLevel[FP_SABER_DEFENSE]=2;
        ps.saber[0].saberFlags2|=SFL2_NO_BLADE|SFL2_NO_BLADE2;
        int model=e->weaponModel[0];
        if(model>=0 && model<e->ghoul2.size())muzzle=gi.G2API_AddBolt(&e->ghoul2[model],"*flash");
        e->s.loopSound=G_SoundIndex("sound/weapons/saber/saberhum3.wav");
        G_Sound(e,G_SoundIndex("sound/weapons/saber/enemy_saber_on.wav"));
    }
    row=next;
    if(fadeEnd && level.time>=fadeEnd){remove();return;}
    echo(fadeEnd?2:1);
    if(fadeEnd || !usableRow())return;
    auto* e=body.ent;
    if(e->enemy && !target(e->enemy))G_ClearEnemy(e);
    if(muzzle>=0 && level.time>=bladeAt && e->client->ps.saber[0].Active()){
        bladeAt=level.time+32;
        int weapon=e->weaponModel[0];
        if(weapon>=0 && weapon<e->ghoul2.size()){
            mdxaBone_t matrix{};
            if(gi.G2API_GetBoltMatrix(e->ghoul2,weapon,muzzle,&matrix,e->currentAngles,
                                      e->currentOrigin,level.time,nullptr,e->s.modelScale)){
                vec3_t start,direction;
                gi.G2API_GiveMeVectorFromMatrix(matrix,ORIGIN,start);
                gi.G2API_GiveMeVectorFromMatrix(matrix,NEGATIVE_Y,direction);
                if(VectorNormalize(direction)>=.5f)G_PlayEffect("kja/aj324/spectral",start,direction);
            }
        }
    }
}
}

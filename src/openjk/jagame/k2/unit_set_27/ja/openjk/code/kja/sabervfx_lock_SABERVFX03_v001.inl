
// SABERVFX03: called at the actual native JA lock-break transition, before it
// clears either duelist's lock identity. This observer never writes JA state.
void KJA_SaberFx03Lock(gentity_t* a,gentity_t* b){
    if(!active||!a||!b||!a->inuse||!b->inuse||!a->client||!b->client||
       a->client->ps.saberLockEnemy!=b->s.number||b->client->ps.saberLockEnemy!=a->s.number||
       !kja_cb::fresh(host.qpc,kja_cb::now(),kja_cb::frequency()))return;
    kja_sabervfx03::Event fx{};uint32_t generation=0;
    if(!KJA_CompIdentity(a,fx.attacker,generation)||!KJA_CompIdentity(b,fx.victim,generation))return;
    if(fx.attacker!=host.player_id&&fx.victim!=host.player_id)return;
    fx.cause=kja_sabervfx03::lock_break;fx.qpc=kja_cb::now();fx.point_known=1;
    if(fx.attacker==host.player_id)fx.color=KJA_COLOR_ENUM(gear.right.color);
    else{kja_npc_attack info{};if(KJA_NpcAttackInfo(a,info))fx.color=KJA_COLOR_ENUM(info.right.color);}
    for(unsigned i=0;i<3;++i)fx.point[i]=(a->currentOrigin[i]+b->currentOrigin[i])/(2*metres);
    // Midpoint is known; no blade-intersection point is invented.
    KJA_SaberFx03(fx);
}

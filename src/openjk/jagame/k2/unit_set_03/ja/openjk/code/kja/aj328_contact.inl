// Shares CB01's snapshot, gear, blade geometry, producer session and reliable ring.
Proxy ajSwing{};
uint32_t ajCast=0;
void sampleAjSwing(gentity_t* fighter,uint32_t ticket) {
    if(ajCast!=ticket){ajCast=ticket;ajSwing=Proxy{};}
    if(fighter && fighter->client)refreshSwing(ajSwing,fighter->client->ps);
}
bool ajSwinging(gentity_t* e) {
    return e && e->client && e->client->ps.weapon==WP_SABER && !e->client->ps.saberInFlight &&
        !kickAnimOf(e->client->ps) && (PM_SaberInAttack(e->client->ps.saberMove) ||
        PM_SaberInSpecialAttack(e->client->ps.torsoAnim));
}
void ajContact(gentity_t* fighter,gentity_t* target,const float* point,int loc,int blade) {
    const uint32_t ticket=KJA_Aj328Ticket();
    if(fighter!=KJA_Aj328Fighter() || !ticket || !active || !(host.flags&KJA_CB_NATIVE_DAMAGE) || !ajSwinging(fighter) ||
       !KJA_Aj328Target(target) || fighter->enemy!=target || !KJA_CompFollow01AutoTarget(fighter,target) ||
       !kja_cb::fresh(host.qpc,kja_cb::now(),kja_cb::frequency()))return;
    sampleAjSwing(fighter,ticket);
    if(ajSwing.inHit[0]==ajSwing.inToken)return;
    auto* p=lookupOwned(target);if(!p)p=lookup(target);if(!p)return;
    int hand=gear.right.weapon_class==KJA_W_NONE && gear.left.weapon_class!=KJA_W_NONE;
    const auto& w=hand?gear.left:gear.right;
    if((!kja_blade_class(w.weapon_class) && w.weapon_class!=KJA_W_NONE) || gear.player_id!=host.player_id)return;
    kja_cb_event e{};
    e.host_epoch=host.host_epoch;e.attacker=gear.player_id;e.target=p->id;e.target_generation=p->generation;
    e.item_id=w.object_id;e.loadout_revision=gear.revision;e.weapon_class=w.weapon_class;
    e.kind=kja_cb::kind(w.weapon_class);e.hand=hand;e.result=KJA_CB_LANDED;e.location=location(loc);
    e.critical_hint=e.location==KJA_CB_HEAD;e.attack_token=ajSwing.inToken;e.qpc=kja_cb::now();
    const auto at=point?point:target->currentOrigin;e.point={at[0]/metres,at[1]/metres,at[2]/metres};
    kja_cb::DamageRequest request{};
    if(!kja_cb::request(e,host,gear,e.qpc,kja_cb::frequency(),request))return;
    kja_mesh_game::stage(e,out,fighter,target,nullptr,0,blade,metres);
    e.reserved=aj328::contact;e.critical_hint|=ticket<<1;
    if(kja_cb::push(out,host,e)){
        ajSwing.inHit[0]=ajSwing.inToken;
        pending[(out.head-1)%KJA_CB_EVENTS]={}; // no player animation for a Reborn's hit
        publish();
    }
}
bool ajDamage(gentity_t* target,gentity_t* attacker,const float* point,int damage,int flags,
              int mod,int loc,int hand,gentity_t* source,int blade){
    if(KJA_Aj328Body(attacker)){
        if((!source || source==attacker) && mod==MOD_SABER && !hand && blade==0 && damage>0 &&
           !(flags&DAMAGE_NO_DAMAGE))ajContact(attacker,target,point,loc,blade);
        return true;
    }
    if(KJA_Aj328Body(source) || (source && KJA_Aj328Body(source->owner)) ||
       (attacker && KJA_Aj328Body(attacker->owner)) || aj308Indirect(source) || aj308Indirect(attacker))return true;
    if(!KJA_Aj328Body(target))return false;
    if(target==KJA_Aj328Fighter() && active && KJA_Aj328Ticket() && KJA_Aj328Target(attacker) && KJA_NpcOwned(attacker) &&
       !KJA_NpcHeld(attacker) && KJA_StealthAllows(attacker,target) && damage>0 && !(flags&DAMAGE_NO_DAMAGE)){
        if((!source || source==attacker) && (mod==MOD_SABER || mod==MOD_MELEE))
            emitIn(attacker,point,loc,hand,blade,kickAnimOf(attacker->client->ps),target,nullptr,false,false,damage);
        else rangedDamage(target,attacker,source,point,mod,loc,damage);
    }
    return true;
}

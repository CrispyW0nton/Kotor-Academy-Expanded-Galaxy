// Included inside kja_enemy::Runtime, after ENEMYAI08's runtime methods.
// NPCs release to K2 before using real items. Never clears or consumes the caster's inventory.
struct MdbhRecord {uint32_t id=NONE,gen=0;uint64_t touched=0,scan=0,hold=0,next[5]{};};
MdbhRecord mdbh_record[64]{};
kja_e08::Pending mdbh_pending{},mdbh_pull_wait{};
kja_mdbh13s1::Item mdbh_item;
uint32_t mdbh_area=NONE,mdbh_host=0;
bool mdbh_live()const{
    const auto& c=kja_mdbh13s1::cfg;
    return (c.rockets||c.flame||c.grapple||c.gadgets)&&!kja_mdbh13s1::faulted&&live()&&peer_fresh&&module_ok()&&
        in.requested&&in.action&&!in.loading&&!in.paused&&!in.gui&&in.focus&&!in.scripted;
}
MdbhRecord& mdbh_get(uint32_t id,uint32_t gen){
    int oldest=0;
    for(int j=0;j<64;++j){auto& r=mdbh_record[j];
        if(r.id==id){if(r.gen!=gen)r=MdbhRecord{};r.id=id;r.gen=gen;r.touched=ms();return r;}
        if(r.touched<mdbh_record[oldest].touched)oldest=j;}
    auto& r=mdbh_record[oldest];r=MdbhRecord{};r.id=id;r.gen=gen;r.touched=ms();return r;
}
bool mdbh_blocks(uint32_t id,uint32_t gen)const{
    if(mdbh_pending.active&&mdbh_pending.actor==id)return true;
    if(mdbh_pull_wait.active&&mdbh_pull_wait.actor==id)return true;
    for(const auto& r:mdbh_record)if(r.id==id&&r.gen==gen&&ms()<r.hold)return true;
    return false;
}
void mdbh_begin(const kja_cb_k2& cb){
    kja_mdbh13s1::player=cb.player_id;
    if(cb.area_id!=mdbh_area||cb.host_epoch!=mdbh_host){
        for(auto& r:mdbh_record)r=MdbhRecord{};
        mdbh_pending={};mdbh_pull_wait={};mdbh_area=cb.area_id;mdbh_host=cb.host_epoch;
    }
    if(!mdbh_live()){mdbh_pending={};mdbh_pull_wait={};}
}
kja_e08::ReleaseGate mdbh_release_gate(const kja_e08::Pending& p){
    const auto& st=peer.status[p.slot];
    return kja_e08::release_gate(p,ms(),{owner.slot[p.slot].owner_epoch,st.object_id,st.generation,st.owner_epoch,
        owner.slot[p.slot].state==KJA_NPC_FREE,owner.find_owning(p.actor)>=0,peer_fresh,st.state==KJA_NPC_JA_RELEASED});
}
bool mdbh_target_ready(uint32_t target){
    // No qualified non-knockdown player transport exists in this feature. Refuse before charges.
    if(target==player||target==NONE||!mdbh_live())return false;
    nat::Facts f{};if(!nat::facts(target,f,false)||f.area!=area||f.hp<=0||f.commandable!=1||
        f.dialog_owner!=DIALOG_NONE||f.scripted_queue||
        (read_effects(nat::creature(target))&(kja_stun::hold_bits|KJA_NPC_E_KNOCKDOWN)))return false;
    if(mdbh_pull_wait.active){
        if(mdbh_pull_wait.actor!=target)return false;
        const auto gate=mdbh_release_gate(mdbh_pull_wait);
        if(gate==kja_e08::WaitRelease)return false;
        if(gate!=kja_e08::ReadyRelease){mdbh_pull_wait={};return false;}
        mdbh_get(target,mdbh_pull_wait.generation).hold=ms()+4000;mdbh_pull_wait={};return true;
    }
    const int i=owner.find(target);
    if(i<0)return true; // Native target already belongs to K2.
    if(owner.slot[i].state!=KJA_NPC_OWNED)return false;
    const auto gen=owner.slot[i].generation;
    release(i,KJA_NPC_R_SCRIPTED);
    if(owner.slot[i].state!=KJA_NPC_RELEASING)return false;
    mdbh_pull_wait={true,i,target,gen,owner.slot[i].owner_epoch,NONE,0,{},ms()+1500};
    if(log)log("MDBH13S1 grapple target=%08x release_requested=1 charges_spent=0 retry_after_release_ack=1",target);
    return false;
}
bool mdbh_context(uint32_t actor,uint32_t target,nat::Facts& a,nat::Facts& b,float& distance){
    const auto c=nat::creature(actor),t=nat::creature(target);
    if(!c||!t||!nat::facts(actor,a,false)||!nat::facts(target,b,false)||a.area!=area||b.area!=area||a.hp<=0||b.hp<=0||
        a.commandable!=1||a.dialog_owner!=DIALOG_NONE||a.scripted_queue||
        !kja_companion::direction(combat_context,actor,target)||!kja_stealth_runtime::may_cast(actor,target,area)||
        (read_effects(c)&(kja_stun::hold_bits|KJA_NPC_E_KNOCKDOWN)))return false;
    const float x=a.feet.x-b.feet.x,y=a.feet.y-b.feet.y,z=a.feet.z-b.feet.z;
    distance=std::sqrt(x*x+y*y+z*z);return !nat::faulted&&std::isfinite(distance);
}
int mdbh_kind(unsigned spell)const{
    return spell==kja_mdbh13s1::Flame?0:spell==kja_mdbh13s1::Grapple?1:
        spell==kja_mdbh13s1::Cloak?2:spell>=64&&spell<=66?3:spell>=99&&spell<=107?4:0;
}
int mdbh_score(unsigned spell,uint32_t actor,uint32_t target,const nat::Facts& a,float distance){
    const auto& c=kja_mdbh13s1::cfg;
    if(spell>=64&&spell<=66)return c.gadgets&&int64_t(a.hp)*100<int64_t(a.max_hp)*45?80:-1;
    if(spell>=99&&spell<=107)return c.gadgets&&!shield_up08(actor)&&distance<=12.f?60:-1;
    if(spell==kja_mdbh13s1::Cloak)return c.gadgets&&!nat::has_spell_effect(actor,spell)&&int64_t(a.hp)*100<int64_t(a.max_hp)*35?70:-1;
    if(spell==kja_mdbh13s1::Flame)return c.flame&&distance>=2.f&&distance<=8.f?40:-1;
    if(spell==kja_mdbh13s1::Grapple)return c.grapple&&target!=player&&distance>4.f&&distance<=10.f?30:-1;
    return c.rockets&&kja_bh13m::launcher_spell(spell)&&spell!=194&&distance>=4.f&&distance<=25.f?20:-1;
}
bool try_mdbh(int i,uintptr_t c,const nat::Facts& f){
    if(!mdbh_live()||mdbh_pending.active||owner.slot[i].state!=KJA_NPC_OWNED||!slot[i].active_echo||
        slot[i].cast.active||f.head!=HEAD_EMPTY||f.scripted_queue)return false;
    const auto& g=slot[i].grant;
    if(!kja_companion::ally(g)&&!kja_mdbh13s1::cfg.enemies)return false;
    auto& r=mdbh_get(g.object_id,g.generation);if(ms()<r.scan||ms()<r.hold)return false;r.scan=ms()+750;
    uint32_t target=NONE,target_gen=0;float best=1e9f;
    kja_stealth_runtime::targets(combat_context,g.object_id,[&](uint32_t who,uint32_t gen){
        nat::Facts a{},b{};float d=0;
        if(mdbh_context(g.object_id,who,a,b,d)&&d<best){target=who;target_gen=gen;best=d;}});
    if(target==NONE)return false;
    nat::Facts a{},b{};float distance=0;if(!mdbh_context(g.object_id,target,a,b,distance))return false;
    kja_mdbh13s1::Item items[48]{};const int count=kja_mdbh13s1::scan(c,items);
    int chosen=-1,score=-1;
    for(int j=0;j<count;++j){
        const int kind=mdbh_kind(items[j].spell);if(ms()<r.next[kind])continue;
        const int value=mdbh_score(items[j].spell,g.object_id,target,a,distance);
        if(value>score){score=value;chosen=j;}}
    if(chosen<0)return false;
    const auto item=items[chosen];
    if(item.spell==kja_mdbh13s1::Grapple&&!mdbh_target_ready(target))return false;
    const uint32_t actor=g.object_id,gen=g.generation;
    release(i,KJA_NPC_R_SCRIPTED);
    if(owner.slot[i].state!=KJA_NPC_RELEASING)return false;
    mdbh_item=item;mdbh_pending={true,i,actor,gen,owner.slot[i].owner_epoch,target,target_gen,{},ms()+1500};
    // Reserve only a scheduling interval; never reserve or spend item charges.
    r.scan=ms()+3500;r.next[mdbh_kind(item.spell)]=ms()+(item.spell>=99&&item.spell<=107?20000:8000);
    return true;
}
void drain_mdbh(){
    if(!mdbh_live()){mdbh_pending={};mdbh_pull_wait={};return;}
    if(mdbh_pull_wait.active&&ms()>mdbh_pull_wait.deadline)mdbh_pull_wait={};
    if(!mdbh_pending.active)return;
    const auto p=mdbh_pending;const auto gate=mdbh_release_gate(p);if(gate==kja_e08::WaitRelease)return;
    bool queued=false;
    if(gate==kja_e08::ReadyRelease){
        bool actor_ok=false,target_ok=p.target==player&&p.target_generation==0;
        for(uint32_t n=0;n<combat_context.entity_count&&n<KJA_CB_ENTITIES;++n){const auto& e=combat_context.entities[n];
            if(!kja_cb::valid(e)||e.hp<=0)continue;
            actor_ok|=e.object_id==p.actor&&e.generation==p.generation;
            target_ok|=e.object_id==p.target&&e.generation==p.target_generation;}
        nat::Facts a{},b{};float distance=0;const auto c=nat::creature(p.actor);
        if(actor_ok&&target_ok&&c&&mdbh_context(p.actor,p.target,a,b,distance)&&a.head==HEAD_EMPTY&&
            mdbh_score(mdbh_item.spell,p.actor,p.target,a,distance)>=0){
            const bool self=(mdbh_item.spell>=64&&mdbh_item.spell<=66)||(mdbh_item.spell>=99&&mdbh_item.spell<=107)||mdbh_item.spell==kja_mdbh13s1::Cloak;
            queued=kja_mdbh13s1::dispatch(c,mdbh_item,self?p.actor:p.target);
            if(queued)mdbh_get(p.actor,p.generation).hold=ms()+4000;
        }
    }
    if(log)log("MDBH13S1 item actor=%08x target=%08x item=%08x property=%u spell=%u native_queued=%d release_gate=%u rolls=K2 charges=K2 effects=unproven",
        p.actor,p.target,mdbh_item.item,mdbh_item.property,mdbh_item.spell,int(queued),unsigned(gate));
    mdbh_pending={};
}

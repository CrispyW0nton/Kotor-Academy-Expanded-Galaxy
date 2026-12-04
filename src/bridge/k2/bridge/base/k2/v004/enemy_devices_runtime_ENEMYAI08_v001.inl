    // Included inside Runtime; game-thread/exact-EXE/install gates are inherited.
    kja_e08::Scheduler devices08;
    bool droid53_abilities=true;
    uint32_t droid53_behavior=0;
#include "droidlive53_host_v001.inl"
    bool legacy_device_policy08()const{
        return kja_eai06::cfg.enabled&&kja_eai06::cfg.enemyai08.enabled;
    }
    bool enemy_device53(int i)const{
        const auto& g=slot[i].grant;
        return droid53_abilities&&g.object_id!=player&&!kja_companion::ally(g)&&
            !kja_companion_native::member(g.object_id)&&!kja_tame_native::member(g.object_id)&&
            !native09_owned(g.object_id)&&
            (kja_e07::machine(g)||device_actor08(i)||!_strnicmp(slot[i].appearance_label,"Droid_",6));
    }
    void device_log53(uint32_t actor,uint32_t target,const char* name){
        if(droid53_abilities&&log)log("DROIDABIL53 use id=%08x ability=%s target=%08x",actor,name,target);
        if(droidlive53_on&&droidlive53_devices) {
            const int i=owner.find_owning(actor);
            if(i>=0&&slot[i].droidlive53_family) {
                auto& next=slot[i].droidlive53_log_at[kja_droidlive::Ability];
                if(ms()>=next){next=ms()+600;droidlive53_act(kja_droidlive::Ability,actor);}
            }
            else if(devices08.pending.active&&devices08.pending.actor==actor&&droidlive53_release_actor==actor&&
                    devices08.pending.release_epoch==droidlive53_release_epoch)
                droidlive53_act(kja_droidlive::Ability,actor);
        }
    }
    void device_cue53(uint32_t actor,uint32_t target,uint32_t spell){
        if(!droid53_abilities)return;
        const auto family=kja_e08::family(spell);
        if(family==kja_e08::NoFamily)return;
        nat::Facts source{};
        if(nat::facts(actor,source,false)&&source.area==area&&kja_cb::finite(source.feet)){
            auto at=source.feet;
            at.z+=.70f;
            const bool hot=family==kja_e08::Flame||family==kja_e08::Plasma;
            const bool electric=family==kja_e08::Shock||family==kja_e08::Shield||
                family==kja_e08::Disruptor||family==kja_e08::Ion;
            const char* cue=hot?"pl_flameburst":family==kja_e08::Shield?"cb_sh_hvybl1":"k18_click";
            __try {
                kja_vfx_native::impactEffect(at,electric);
                kja_vfx_native::sound(cue,at);
            }__except(EXCEPTION_EXECUTE_HANDLER){}
        }
        device_log53(actor,target,spell==278?"charge_arm":kja_e08::name(family));
    }
    #include "bhabilclass02_hk47_v002.inl"
    #include "hk47kit01_host_v001.inl"
    static bool hk_flame_uses(const kja_e08::Item& device, uint16_t& uses) {
        __try {
            const auto server = kja_item_native::server();
            const auto item = server ? kja_item_native::resolve(server, device.item, true) : 0;
            const auto property = item ? ek04_item_property(item, device.property) : 0;
            if (!property || kja_item_native::field<uint16_t>(property, 0) != 10 ||
                kja_item_native::field<uint16_t>(property, 2) != device.spell) return false;
            const auto cost = kja_item_native::field<uint16_t>(property, 6);
            if (cost == 7 || cost == 13) return false;
            uses = reinterpret_cast<uint16_t(__thiscall*)(uintptr_t,uint8_t)>(0x603b50)(
                item, uint8_t(device.property));
            return true;
        } __except(EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }

    bool hk148_flame_item(uint32_t id, kja_e08::Item& flame, uint16_t& uses,
                          const kja_e08::Item* expectedItem = nullptr) {
        const auto c = nat::creature(id);
        if (!c) return false;
        constexpr kja_enemykit04::Item expected{"d_device_03",76,120};
        kja_e08::Item items[32]{};
        const int count = kja_e08_native::equipped(c,items);
        for (int j=0; j<count; ++j) {
            const auto& item = items[j];
            if (expectedItem && (item.item!=expectedItem->item || item.property!=expectedItem->property)) continue;
            if (item.spell==expected.spell && ek04_binding(item.item,expected,"k_sup_droid") &&
                hk_flame_uses(item,uses) && uses) {
                flame=item;
                return true;
            }
        }
        return false;
    }

    bool hk148_pay_flame(uint32_t actor, uint32_t target, const kja_e08::Item& expected,
                         uint16_t& before, uint16_t& after) {
        kja_e08::Item equipped{};
        if (!hk148_flame_item(actor,equipped,before,&expected)) return false;
        __try {
            const kja_item_native::Use use{actor,area,equipped.item,equipped.property,equipped.spell,target,{}};
            kja_item_native::consume(use);
            return hk_flame_uses(equipped,after) && after+1==before;
        } __except(EXCEPTION_EXECUTE_HANDLER) {
            nat::fail("HKREALTIME148 flame debit");
            return false;
        }
    }
    bool legacy_devices_live08()const{return legacy_device_policy08()&&
        (kja_eai06::cfg.enemyai08.devices||(ek04_on&&ek04_hk_on)||regular_droid_pending(devices08.pending));}
    bool device_world_live08()const{return live()&&!kja_e08_native::faulted&&peer_fresh&&module_ok()&&
        in.requested&&in.action&&!in.loading&&!in.paused&&!in.gui&&in.focus&&!in.scripted;}
    bool devices_live08()const{return legacy_devices_live08()&&device_world_live08();}
    bool release_devices_live53()const{return droid53_abilities&&device_world_live08();}
    bool device_actor08(int i)const{
        const auto& g=slot[i].grant;if(kja_companion::ally(g))return false;
        const auto k=kja_eai06::kind(unsigned(kja_dm01_k2::appearance_row(nat::creature(g.object_id))));
        return k==kja_eai06::Droid||k==kja_eai06::Floating||k==kja_eai06::Turret||kja_e07::hk_body(slot[i].appearance_label);
    }
    bool shield_up08(uint32_t id){
        for(uint32_t sp=99;sp<=115;++sp)if((sp<=107||sp>=110)&&nat::has_spell_effect(id,sp))return true;
        return nat::has_spell_effect(id,132);
    }
    bool device_context08(uint32_t actor,uint32_t target,const kja_e08::Item* item,kja_e08::Context& cx){
        nat::Facts a{},b{};const uintptr_t c=nat::creature(actor),t=nat::creature(target);
        if(!c||!t||!nat::facts(actor,a,false)||!nat::facts(target,b,false)||a.area!=area||b.area!=area||a.hp<=0||b.hp<=0||
           a.commandable!=1||a.dialog_owner!=DIALOG_NONE||a.scripted_queue||
           !kja_companion::direction(combat_context,actor,target)||!kja_stealth_runtime::may_cast(actor,target,area))return false;
        if((read_effects(c)&(kja_stun::hold_bits|KJA_NPC_E_KNOCKDOWN))!=0)return false;
        const float dx=a.feet.x-b.feet.x,dy=a.feet.y-b.feet.y,dz=a.feet.z-b.feet.z;
        cx.range=std::sqrt(dx*dx+dy*dy+dz*dz);cx.hp=a.hp;cx.max_hp=a.max_hp;cx.shield_up=shield_up08(actor);
        cx.target_held=(read_effects(t)&(kja_stun::hold_bits|KJA_NPC_E_KNOCKDOWN))!=0;
        char label[128]{};if(!kja_droid_native::appearance_label(t,label))return false;
        cx.target_droid=kja_playdroid::glob("*droid*",label)||kja_playdroid::glob("*t3m*",label);cx.ready=!nat::faulted;
        return cx.ready&&std::isfinite(cx.range)&&(!item||kja_e08::priority(*item,cx)>=0);
    }
    bool try_device08(int i,uintptr_t c,const nat::Facts& f){
        // The tagged HK owns its flame and wrist on the fresh JKA sideband.
        if (kja_hkai01::tagged(slot[i].grant.reserved[2])) return false;
        const auto hk_body = ek04_hk_body(i);
        const bool legacy=legacy_devices_live08();
        const bool wrist=legacy&&ek04_on&&ek04_hk_on&&kja_enemykit04::hk(hk_body)&&
            !kja_companion::ally(slot[i].grant)&&!kja_companion_native::member(slot[i].grant.object_id);
        const bool party=hk47_ai(i,c);
        const bool droid53=!party&&enemy_device53(i);
        const bool live53=droid53&&droidlive53_ability(i);
        auto& tell=slot[i].droidlive53_tell;
        const bool tactical=droidtac53_peer(slot[i]); // DROIDTAC53
        if (tactical) {
            const auto& g=slot[i].grant;
            const auto* close=regular_droid_record(g.object_id,g.generation);
            using kja_droid_close::Phase;
            if (close && ms()<close->until && close->phase!=Phase::Ready && close->phase!=Phase::Recovery) {
                tell={};
                return false;
            }
        }
        if(!live53||!device_world_live08()||!slot[i].active_echo||
           owner.slot[i].state!=KJA_NPC_OWNED||f.hp<tell.hp||
           (slot[i].effects.mask&(kja_stun::hold_bits|KJA_NPC_E_KNOCKDOWN)))tell={};
        if(droidlive53_on&&slot[i].droidlive53_family&&droid53&&droidlive53_devices&&
           slot[i].active_echo&&!kja_droidlive::tagged(slot[i].status.force_requests))
            droidlive53_skip(i,"peer_no_live_status");
        if(live53&&tell.at&&ms()>tell.expiry)tell={};
        const bool legacy_actor=legacy&&(wrist||party||(kja_eai06::cfg.enemyai08.devices&&device_actor08(i)));
        if(!(droid53&&release_devices_live53())&&!(legacy_actor&&devices_live08()))return false;
        if(owner.slot[i].state!=KJA_NPC_OWNED||!slot[i].active_echo||
           slot[i].cast.active||f.head!=HEAD_EMPTY||f.scripted_queue||
           (calo_busy&&calo_busy(unsigned(i),slot[i].grant))) {
            if(live53) droidlive53_skip(i,"native_queue_or_owner");
            tell={};
            return false;
        }
        const auto& g=slot[i].grant;
        if(live53&&!droidai53_device_window(i)){tell={};return false;}
        if(tell.at&&ms()<tell.at)return false;
        if(!tell.at&&!devices08.scan(g.object_id,g.generation,ms()))return false;
        if(droid53){
            const auto now=ms();
            kja_e08::Item items[32]{};
            const int count=kja_e08_native::equipped(c,items,false,true);
            const bool closeShock=tactical && regular_droid_body(i);
            if(!count||!scene_actor_allowed02(g.object_id,f)) {
                if(live53)droidlive53_skip(i, count?"scene_actor":"no_usable_item",count);
                tell={};return false;
            }
            if(live53&&!(slot[i].status.force_requests&kja_droidlive::Visible)) {
                droidlive53_skip(i,"no_visible_target",count);
                tell={};return false;
            }
            kja_e08::Item chosen{};
            uint32_t target=NONE,target_gen=0;
            float distance=1e9f;
            int best=-1;
            kja_stealth_runtime::targets(combat_context,g.object_id,[&](uint32_t id,uint32_t generation){
                kja_e08::Context cx{};
                if(kja_companion::direction(combat_context,g.object_id,id)!=2||
                   !(live53?droidlive53_hostile(g.object_id,id):nat::is_enemy(id,g.object_id))||!scene_actor_allowed02(id)||
                   !device_context08(g.object_id,id,nullptr,cx))return;
                int index=-1;
                if (closeShock && cx.range<=std::max(2.7f,regular_droid_reach(g.object_id,id)+.2f)) {
                    kja_e08::Item eligible[32]{};
                    int source[32]{}, used=0;
                    for (int n=0;n<count;++n) if (items[n].spell!=116 && items[n].spell!=117) {
                        eligible[used]=items[n];
                        source[used++]=n;
                    }
                    const int chosen=devices08.choose(g.object_id,g.generation,eligible,used,cx,now);
                    if (chosen>=0) index=source[chosen];
                } else index=devices08.choose(g.object_id,g.generation,items,count,cx,now);
                if(live53) {
                    const unsigned seat=kja_droidlive::target_seat(slot[i].status.force_requests)&15u; // DROIDCLOSE53: strip receipt bits
                    const bool matches=seat==1?id==player:
                        seat>=2&&seat<2+KJA_NPC_SLOTS&&slot[seat-2].active_echo&&
                        slot[seat-2].grant.object_id==id&&slot[seat-2].grant.generation==generation;
                    if(!matches||(tell.at&&(tell.target!=id||tell.generation!=generation)))return;
                }
                if(index<0)return;
                const int score=kja_e08::priority(items[index],cx);
                if(score<best||(score==best&&cx.range>=distance))return;
                chosen=items[index];target=id;target_gen=generation;distance=cx.range;best=score;
            });
            if(!chosen.usable) {
                if(live53)droidlive53_skip(i,"target_range_or_cooldown",count);
                tell={};return false;
            }
            if(live53) {
                if(!tell.at) {
                    tell={now+325,now+650,target,target_gen,f.hp,chosen};
                    auto point=f.feet;point.z+=.70f;
                    if(kja_blaster13n_hook::prefire_glint)kja_blaster13n_hook::prefire_glint(point,g.object_id);
                    kja_vfx_native::sound("k18_click",point);
                    return false;
                }
                if(tell.item.item!=chosen.item||tell.item.property!=chosen.property||tell.item.spell!=chosen.spell) {
                    tell={};return false;
                }
                if(devices08.pending.active)return false;
                tell={};
            }
            if(kja_e08::family(chosen.spell)==kja_e08::Shield){
                const int committed=kja_item_runtime::droidfx50_apply(c,chosen.item,chosen.property,g.object_id);
                if(committed>=0){
                    auto& record=devices08.get(g.object_id,g.generation,now);
                    record.next_any=now+3000;
                    if(committed){
                        record.next[kja_e08::Shield]=now+kja_e08::cooldown(kja_e08::Shield);
                        device_cue53(g.object_id,g.object_id,chosen.spell);
                    }
                    return committed!=0;
                }
            }
            const auto expected=kja_enemykit04::launcher(hk_body,ek04_campaign_k1);
            const bool wrist53=wrist&&chosen.spell==expected.spell&&ek04_binding(chosen.item,expected,"k_sup_droid");
            if(wrist53&&!ek04_hk_start(i,chosen,target,target_gen))return false;
            const uint32_t actor=g.object_id,generation=g.generation;
            release(i,KJA_NPC_R_SCRIPTED,false,{"spell,item,target,target_gen",
                    chosen.spell,chosen.item,target,target_gen},DroidChurnSite::here(),"droid_device");
            if(owner.slot[i].state!=KJA_NPC_RELEASING)return false;
            devices08.reserve(i,actor,generation,owner.slot[i].owner_epoch,target,target_gen,chosen,now);
            droidlive53_release_actor=live53?actor:NONE;
            droidlive53_release_epoch=owner.slot[i].owner_epoch;
            if(wrist53)ek04_hk_rearm=now+ek04_hk_rearm_ms;
            return true;
        }
        bool partyFlame=false;
        if (party) {
            kja_e08::Item equipped[32]{};
            const int count=kja_e08_native::equipped(c,equipped);
            for(int j=0;j<count;++j) if(equipped[j].spell==120 && hk47_matching(c,equipped[j])) partyFlame=true;
        }
        uint32_t target=NONE,target_gen=0;float best=1e9f;
        kja_stealth_runtime::targets(combat_context,g.object_id,[&](uint32_t who,uint32_t gen){
            kja_e08::Context cx;
            if(device_context08(g.object_id,who,nullptr,cx)&&cx.range<best&&
               (!party||(partyFlame&&hk47_flame_target(g.object_id,who,cx.range)))){
                target=who;target_gen=gen;best=cx.range;
            }});
        kja_e08::Item rocketItem{};
        const bool rocket = party && target==NONE &&
            bhabil_rocket_choice(i,c,target,target_gen,rocketItem)>=0;
        if(target==NONE)return false;
        kja_e08::Context cx;if(!device_context08(g.object_id,target,nullptr,cx))return false;
        kja_e08::Item items[32]{};const int n=kja_e08_native::equipped(c,items);
        int available = n;
        if (party) {
            available=0;
            for (int j=0; j<n; ++j)
                if (items[j].spell==120 && hk47_matching(c, items[j])) items[available++]=items[j];
        } else if (wrist) {
            const auto expected=kja_enemykit04::launcher(hk_body,ek04_campaign_k1);
            available=0;
            for(int j=0;j<n;++j)
                if(items[j].spell==expected.spell&&ek04_binding(items[j].item,expected,"k_sup_droid"))
                    items[available++]=items[j];
        } else if (regular_droid_body(i)) {
            available=0;
            for (int j=0;j<n;++j)
                if (items[j].spell!=116 && items[j].spell!=117) items[available++]=items[j];
        }
        const int chosen=devices08.choose(g.object_id,g.generation,items,available,cx,ms());
        if(!rocket&&chosen<0)return false;
        const auto item=rocket?rocketItem:items[chosen];
        if(!party&&!rocket&&kja_e08::family(item.spell)==kja_e08::Shield){
            const int committed=kja_item_runtime::droidfx50_apply(c,item.item,item.property,g.object_id);
            if(committed>=0){
                auto& record=devices08.get(g.object_id,g.generation,ms());
                record.next_any=ms()+3000;
                if(committed){
                    record.next[kja_e08::Shield]=ms()+kja_e08::cooldown(kja_e08::Shield);
                    if(droid53)device_cue53(g.object_id,g.object_id,item.spell);
                }
                return committed!=0;
            }
        }
        const bool flame=(wrist||party)&&kja_e08::family(item.spell)==kja_e08::Flame;
        if(flame&&!ek04_hk_start(i,item,target,target_gen))return false;
        if (rocket && !bhabil_rocket_tell(i,item,target,target_gen)) return false;
        const uint32_t actor=g.object_id,gen=g.generation;
        release(i,KJA_NPC_R_SCRIPTED,false,{"spell,item,target,target_gen",
                item.spell,item.item,target,target_gen},DroidChurnSite::here(),"native_device");
        if(owner.slot[i].state!=KJA_NPC_RELEASING)return false;
        devices08.reserve(i,actor,gen,owner.slot[i].owner_epoch,target,target_gen,item,ms());
        if (party) hk47_release=devices08.pending;
        if (rocket) {
            devices08.get(actor,gen,ms()).next_any=ms()+12000;
            bhabilRocketTell={};
        }
        if(flame)ek04_hk_rearm=ms()+ek04_hk_rearm_ms;
        return true;
    }
    void drain_device08(){
        if (bhabil_rocket_until && ms() > bhabil_rocket_until &&
            (nat::creature(hk47_release.actor)!=bhabil_rocket_actor ||
             !nat::queued(bhabil_rocket_actor,0x2e))) bhabil_rocket_until=0;
        const bool live_device = release_devices_live53()||devices_live08();
        if(!live_device){devices08.cancel();ek04_tell={};return;}if(!devices08.pending.active)return;
        const auto p=devices08.pending;
        const bool regular_stun=regular_droid_pending(p);
        const bool party=hk47_releasing(p);
        const bool rocket=party&&p.item.spell==190;
        const char* state=nullptr;const char* reason="none";
        const auto& st=peer.status[p.slot];
        // FREE by timeout alone never authorizes native dispatch. The pure gate
        // requires the fresh, exact released epoch and cancels on re-ownership.
        const kja_e08::ReleaseObservation observed{owner.slot[p.slot].owner_epoch,st.object_id,st.generation,st.owner_epoch,
            owner.slot[p.slot].state==KJA_NPC_FREE,owner.find_owning(p.actor)>=0,peer_fresh,st.state==KJA_NPC_JA_RELEASED};
        const auto gate=kja_e08::release_gate(p,ms(),observed);
        if(gate==kja_e08::WaitRelease)return;
        if(gate==kja_e08::ExpiredRelease){state="cancelled";reason="release_ack_timeout";}
        else{
            if(gate==kja_e08::ChangedRelease){state="cancelled";reason="owner_changed";}
            else{
                bool actor_current=false,target_current=p.target==player&&p.target_generation==0;
                for(uint32_t n=0;n<combat_context.entity_count&&n<KJA_CB_ENTITIES;++n){const auto& e=combat_context.entities[n];
                    if(e.object_id==p.actor&&e.generation==p.generation&&kja_cb::valid(e)&&e.hp>0)actor_current=true;
                    if(e.object_id==p.target&&e.generation==p.target_generation&&kja_cb::valid(e)&&e.hp>0)target_current=true;}
                const bool wrist=ek04_on&&ek04_hk_on&&ek04_tell.actor==p.actor&&
                    ek04_tell.generation==p.generation&&ek04_tell.item.item==p.item.item&&
                    ek04_tell.item.property==p.item.property&&ek04_tell.target==p.target&&
                    ek04_tell.target_gen==p.target_generation;
                if(target_current&&droid53_abilities&&!party&&!wrist&&!regular_stun&&
                   (kja_companion::direction(combat_context,p.actor,p.target)!=2||
                    !((droidlive53_release_actor==p.actor&&droidlive53_release_epoch==p.release_epoch)?droidlive53_hostile(p.actor,p.target):nat::is_enemy(p.target,p.actor))))target_current=false;
                const auto c=nat::creature(p.actor);nat::Facts f{};kja_e08::Context cx;
                if(!actor_current||!c||!nat::facts(p.actor,f,false))reason="actor_changed";
                else if(!target_current)reason="target_changed";
                else if(f.head!=HEAD_EMPTY)reason="native_queue_head";
                else if(!scene_actor_allowed02(p.actor,f)||!scene_actor_allowed02(p.target))reason="scene_actor";
                else if(wrist&&!ek04_hk_clear(p.actor,p.target,ek04_tell.named_hk))reason="flame_clearance";
                else if(!device_context08(p.actor,p.target,rocket?nullptr:&p.item,cx))reason="device_context";
                if(std::strcmp(reason,"none"))state="cancelled";
                else if (party && (!hk47_live() || p.actor==player || !hk47_party(c,p.actor) ||
                         !hk47_matching(c,p.item) || (rocket ? !bhabil_rocket_target(p.actor,p.target,cx.range) :
                         (!wrist || !hk47_flame_target(p.actor,p.target,cx.range))))) {
                    state="refused";reason="party_equipment_or_target_changed";
                }
                else{
                    const auto target=kja_e08::family(p.item.spell)==kja_e08::Shield?p.actor:p.target;
                    const bool expanded=droid53_abilities&&!party&&!wrist&&!regular_stun;
                    const bool queued=kja_e08_native::dispatch(c,p.item,target,rocket,expanded);
                    if(queued&&droid53_abilities&&!party&&p.actor!=player&&
                       !kja_companion_native::member(p.actor)&&!kja_tame_native::member(p.actor))
                        device_cue53(p.actor,target,p.item.spell);
                    if (regular_stun) {
                        auto* close=regular_droid_record(p.actor,p.generation);
                        const auto now=ms();
                        if (close && close->dispatched(now,queued) && droidtac53_close_lease(*close)) {
                            close->until=now+1700;
                            if (log) log("DROIDTAC53 event id=%08x kind=stun_queued",p.actor);
                        } else if (close && !queued && droidtac53_close_lease(*close)) droidtac53_disengage(*close,now,true);
                    }
                    if (rocket && queued) {
                        bhabil_rocket_until=ms()+5000;
                        bhabil_rocket_actor=c;bhabil_rocket_victim=nat::creature(target);
                        bhabil_rocket_action=0;bhabil_rocket_committed=false;
                    }
                    if(wrist&&log)log("ENEMYKIT04 hk_dispatch id=%08x gen=%u item=%08x spell=%u queued=%d",
                        p.actor,p.generation,p.item.item,p.item.spell,int(queued));
                    state=queued?"native_queued":"refused";
                    reason=kja_e08_native::faulted?"native_fault":"native_result";
                    devices08.get(p.actor,p.generation,ms()).hold_until=ms()+(rocket?5500:regular_stun?1600:3500);
                }
            }
        }
        if(state){
            if (regular_stun && std::strcmp(state,"native_queued")) {
                auto* close=regular_droid_record(p.actor,p.generation);
                if(droidclose53_on && droidtac53_close_lease(*close))
                    droidtac53_disengage(*close,ms(),true);
                else close->dispatched(ms(),false);
            }
            if (party && std::strcmp(state,"native_queued"))
                hk47_log("refuse",p.actor,p.item.item,rocket?kja_hk47kit01::Ability::rocket:kja_hk47kit01::Ability::flame,reason);
            if(log)log("ENEMYAI08 device family=%s actor=%08x target=%08x item=%08x property=%u spell=%u state=%s reason=%s effect=unproven",
            kja_e08::name(kja_e08::family(p.item.spell)),p.actor,kja_e08::family(p.item.spell)==kja_e08::Shield?p.actor:p.target,p.item.item,p.item.property,p.item.spell,state,reason);
            if(ek04_tell.actor==p.actor&&ek04_tell.generation==p.generation){
                if(log&&ek04_tell.named_hk)
                    log("HUNTERNATIVE146 hk_handoff host=%u area=%08x slot=%d id=%08x gen=%u epoch=%u target=%08x target_gen=%u item=%08x state=%s reason=%s",
                        devices08.host,area,p.slot,p.actor,p.generation,p.release_epoch,p.target,p.target_generation,p.item.item,state,reason);
                ek04_tell={};
            }
            devices08.cancel();}
    }

// Included inside holster13s1 after paint. Native actor policy never owns AI or equipment.
bool npc_mode() {
    return npc_enabled&&native_enabled&&control.requested&&control.combat_mode==KJA_COMBAT_ACTION&&
        host.player_valid&&GetCurrentThreadId()==game_thread;
}

bool keep_npc_drawn(uint32_t id) {
    if(!output.module_name[0])return true;
    char tag[32]{};kja_companion_native::tag(id,tag);
    if(!tag[0])return true;
    char key[66]{};
    sprintf_s(key,"%s/%s",output.module_name,tag);
    for(const auto* entry:npc_keep_drawn)if(!_stricmp(key,entry))return true;
    wchar_t wide_key[66]{};
    swprintf_s(wide_key,L"%hs",key);
    return npc_ini[0]&&GetPrivateProfileIntW(L"HolsterNpcKeepDrawn",wide_key,0,npc_ini)!=0;
}

bool npc_armed(const kja_loadout& gear) {
    const bool right=stow(gear.right)!=hc::Stow::none,left=stow(gear.left)!=hc::Stow::none;
    // Keep pairs together when a grenade, shield, or body-mounted weapon has no carry socket.
    return (right||left)&&(right||gear.right.object_id==KJA_ITEM_NONE)&&(left||gear.left.object_id==KJA_ITEM_NONE);
}

bool npc_idle_queue(uint32_t head) {
    return head==kja_npc_core::HEAD_EMPTY||head==1; // native movement may continue
}

void npc_saber(Actor& a,const kja_loadout& gear,bool stowed,bool arm,bool cue) {
    if((!stowed&&!a.power[0]&&!a.power[1])||!kja_saber_gate::original||!current(a))return;
    namespace nat=kja_enemy_native;
    const auto cc=nat::client_creature(nat::creature(a.state.actor));
    const kja_equipped_weapon* hand[]={&gear.right,&gear.left};
    __try {
        for(unsigned h=0;h<2;++h) {
            const auto& w=*hand[h];
            if(a.power[h]&&a.power[h]!=w.object_id)a.power[h]=0;
            const bool retail_power=kja_drawsnd01::powered_melee(w);
            if(!hc::saber_class(w.weapon_class)&&!retail_power)continue;
            const auto item=nat::client_item(cc,h?0x20:0x10);
            if(retail_power&&!kja_drawsnd01::same_item(item,w))continue;
            const int before=nat::item_powered(item);
            if(before!=0&&before!=1)continue;
            if(stowed&&!a.power[h]) {
                a.power[h]=w.object_id;
                a.was_lit[h]=before!=0;
            }
            if(!a.power[h])continue;
            const int want=stowed?0:int(arm||a.was_lit[h]);
            if(!stowed)a.power[h]=0;
            if(before!=want) {
                if(retail_power) {
                    if(kja_drawsnd01::set_power(item,want,cue))
                        log("DRAWSND01 native power actor=%08x item=%08x base=%u draw=%d",
                            a.state.actor,w.object_id,w.base_item,want);
                } else kja_saber_gate::call(item,want,1);
            }
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){
        // call() marks its own invocation so the stock gate allows it.
        kja_saber_gate::bridge_call=false;
        a.power[0]=a.power[1]=0;
        npc_fault=true;
    }
}

const char* npc_clip(const kja_loadout& gear,bool drawn) {
    const auto right=gear.right.weapon_class,left=gear.left.weapon_class;
    if(right==KJA_W_PISTOL&&left==KJA_W_PISTOL)
        return drawn?"kfp_dual_draw_w":"kfp_dual_holster_w";
    if(right==KJA_W_PISTOL||left==KJA_W_PISTOL)
        return drawn?"kfp_pst_draw_w":"kfp_pst_holster_w";
    const auto primary=right?right:left;
    if(primary==KJA_W_HEAVY)return drawn?"kfp_hvy_draw_w":"kfp_hvy_holster_w";
    if(hc::gun_class(primary))return drawn?"kfp_rfl_draw_w":"kfp_rfl_holster_w";
    // The shipped native equip gesture is the fallback for blade-bearing humanoid rigs.
    return "equip";
}

bool play_npc_clip(Actor& a,bool drawn) {
    const auto body=body_now(a.state.actor);
    if(!body||!hn::body_ok(body)||!hn::guard())return false;
    const auto identity=hn::root(body);
    if(!identity.part)return false;
    if(a.body!=body||!identity.same(a.identity)) {
        a.registry.forget_all();a.hidden_count=0;a.clip={};a.clip_run=0;a.clip_generation=0;
        a.power[0]=a.power[1]=0;
        a.body=body;a.identity=identity;
    }
    const char* name=npc_clip(a.gear,drawn);
    __try {
        // Use the same qualified native allocation and playback entries as
        // TPACTION01. Never commandeer another owner's same-name run.
        if(!npc_motion_qualified) {
            using kja_run_generation_native::exact_hash;
            npc_motion_qualified=kja_run_generation_native::bind()&&exact_hash(0x4dcf50,298,"ff4b4566a3aeaa29bcef86458be7bc880d1b5167cc9743c1ddf41194e0392c1f")&&
                exact_hash(0x449170,76,"e2bdf2c39f23604db5da9442cf9bc8d58b706ecd9757b8beda1f68fae6e31af8");
            if(!npc_motion_qualified){npc_motion_refused=true;return false;}
        }
        const auto vt=*reinterpret_cast<uintptr_t*>(body);
        if(!vt||!kja_tpaction::play_target(*reinterpret_cast<uintptr_t*>(vt+0x18)))return false;
        kja_droid_native::Clip probe{};
        if(!hn::model_name(body,probe.model))return false;
        strcpy_s(probe.name,name);probe.active=true;
        if(kja_droid_native::owned_run(body,probe))return false;
        if(!kja_droid_native::play(body,name,0,clock_ms,a.clip)) {
            if(!strcmp(name,"equip"))return false;
            strcpy_s(probe.name,"equip");
            if(kja_droid_native::owned_run(body,probe)||!kja_droid_native::play(body,"equip",0,clock_ms,a.clip))
                return false;
        }
        const auto run=kja_droid_native::owned_run(body,a.clip);
        const auto resource=run?*reinterpret_cast<const uintptr_t*>(run):0;
        a.clip_generation=kja_run_generation_native::generation(run,resource);
        if(!a.clip_generation){a.clip={};return false;}
        a.clip_run=run;
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){npc_motion_refused=true;a.clip={};return false;}
}

void stop_npc_clip(Actor& a) {
    if(!a.clip.active)return;
    __try {
        if(current(a)&&hn::guard()) {
            const auto run=kja_droid_native::owned_run(a.body,a.clip);
            const auto resource=run?*reinterpret_cast<const uintptr_t*>(run):0;
            if(run&&run==a.clip_run&&kja_run_generation_native::generation(run,resource)==a.clip_generation&&
                !kja_droid_native::stop(a.body,a.clip))npc_motion_refused=true;
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){npc_motion_refused=true;}
    a.clip={};a.clip_run=0;a.clip_generation=0;
}

void present_npc(Actor& a,bool drawn,bool urgent,bool visual,bool ja_motion) {
    const auto now=clock_ms;
    if(urgent||!visual) {
        stop_npc_clip(a);
        a.npc_target=true;a.npc_carried=false;a.npc_contact=0;
        npc_saber(a,a.gear,false,urgent,urgent&&visual&&!ja_motion);
        release(a);
        return;
    }
    if(drawn!=a.npc_target) {
        stop_npc_clip(a);
        a.npc_target=drawn;
        if(ja_motion) {
            a.npc_contact=now+(drawn?100u:kja_holster_npc::ally_contact_ms);
        } else {
            const bool played=!npc_motion_refused&&play_npc_clip(a,drawn);
            // Limit handoff to the authored motion's running interval.
            const auto duration=played?a.clip.until-now:0;
            a.npc_contact=now+(drawn?duration/3:duration*2/3);
            if(!played&&!drawn)a.npc_contact=0; // unsupported motion stays in hand
            log("HOLSTERNPC01 actor=%08x native_clip=%s result=%s draw=%d",a.state.actor,
                played?a.clip.name:npc_clip(a.gear,drawn),played?"started":"unavailable",int(drawn));
        }
    }
    if(a.npc_contact&&now>=a.npc_contact) {
        a.npc_carried=!a.npc_target;
        a.npc_contact=0;
    } else if(drawn&&!a.npc_contact) {
        a.npc_carried=false;
    }
    if(a.clip.active&&now>=a.clip.until)stop_npc_clip(a);

    if(a.npc_carried)paint(a,true,true,1);
    else if(a.registry.size()||a.hidden_count)release(a);
    if(!ja_motion)npc_saber(a,a.gear,a.npc_carried&&a.hidden_count!=0,drawn,true);
}

bool npc_hostility(uint32_t id,uint32_t leader,bool& hostile) {
    __try {
        const auto server=kja_cb_native::server();
        if(!server||!kja_cb_native::creature(server,id)||!kja_cb_native::creature(server,leader))return false;
        hostile=kja_cb_native::is_enemy(server,id,leader)||kja_cb_native::is_enemy(server,leader,id);
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){npc_fault=true;return false;}
}

bool npc_near(const kja_vec3& pos) {
    const float x=pos.x-host.feet.x,y=pos.y-host.feet.y,z=pos.z-host.feet.z;
    return x*x+y*y+z*z<=1600.f;
}

void drop_ambient(Actor& a,bool arm,bool cue) {
    if(!a.state.initialized)return;
    stop_npc_clip(a);
    kja_loadout current_gear{};
    if((a.power[0]||a.power[1])&&kja_enemy_native::loadout(a.state.actor,current_gear))
        npc_saber(a,current_gear,false,arm,cue);
    release(a);
    a.forget();
}

void clear_ambient() {
    for(auto& a:ambient_actors)drop_ambient(a);
    npc_scan_at=0;npc_scan_cursor=0;
}

bool party_id(uint32_t id,const uint32_t (&ids)[3]) {
    return id==ids[0]||id==ids[1]||id==ids[2];
}

void admit_ambient(uint32_t id,uint32_t area,uint32_t leader) {
    using namespace kja_enemy_native;
    Actor* free=nullptr;
    for(auto& a:ambient_actors){
        if(a.state.initialized&&a.state.actor==id)return;
        if(!a.state.initialized&&!free)free=&a;
    }
    if(!free)return;
    Facts facts{};
    if(!kja_enemy_native::facts(id,facts,false)||facts.area!=area||facts.hp<=0||
        facts.combat_state||facts.scripted_queue||!npc_idle_queue(facts.head)||!npc_near(facts.feet))return;
    bool hostile=false;
    if(!npc_hostility(id,leader,hostile)||hostile)return;
    kja_loadout gear{};
    if(!loadout(id,gear)||!npc_armed(gear)||keep_npc_drawn(id)||!body_now(id))return;
    auto& a=*free;
    a.state.actor=id;a.state.area=area;a.state.initialized=true;a.state.drawn=true;
    a.gear=gear;a.hp=facts.hp;a.hp_seen=true;a.npc_calm_since=clock_ms;
}

void find_ambient(uint32_t area,const uint32_t (&ids)[3]) {
    using kja_cb_native::field;
    if(clock_ms<npc_scan_at)return;
    __try {
        const auto server=kja_cb_native::server();
        const auto leader=server?kja_cb_native::creature(server,ids[0]):0;
        if(!leader||field<uint32_t>(leader,0x90)!=area)return;
        // Same area list as CB01. Read the index directly and leave the script iterator alone.
        const auto area_ptr=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(leader);
        if(!area_ptr)return;
        const auto list=field<uintptr_t>(area_ptr,0x194);
        const int count=field<int>(area_ptr,0x198);
        if(count<=0||count>65536||!list)return;
        if(npc_scan_cursor>=unsigned(count))npc_scan_cursor=0;
        const unsigned end=(std::min)(unsigned(count),npc_scan_cursor+96);
        for(;npc_scan_cursor<end&&!npc_fault;++npc_scan_cursor) {
            const auto id=field<uint32_t>(list,npc_scan_cursor*4);
            if(!id||id==KJA_ITEM_NONE||party_id(id,ids))continue;
            const auto creature=kja_cb_native::creature(server,id);
            if(!creature||field<uint32_t>(creature,0x90)!=area||!npc_near(field<kja_vec3>(creature,0x94)))continue;
            admit_ambient(id,area,ids[0]);
        }
        if(npc_scan_cursor>=unsigned(count)) {npc_scan_cursor=0;npc_scan_at=clock_ms+kja_holster_npc::discover_ms;}
    }__except(EXCEPTION_EXECUTE_HANDLER){npc_fault=true;}
}

void tick_ambient(uint32_t area,const uint32_t (&ids)[3],const kja_script::Sample& s) {
    if(!npc_mode()||npc_fault||scene(s)||!hn::context.allowed()||!ids[0]||ids[0]==KJA_ITEM_NONE) {
        clear_ambient();return;
    }
    if(s.pause||host.paused||s.gui||s.party)return;
    for(auto& a:ambient_actors) {
        if(!a.state.initialized)continue;
        const auto id=a.state.actor;
        kja_enemy_native::Facts facts{};kja_loadout gear{};
        bool hostile=false;
        if(party_id(id,ids)||!kja_enemy_native::facts(id,facts,false)||facts.area!=area||!npc_near(facts.feet)||
            !kja_enemy_native::loadout(id,gear)||!npc_hostility(id,ids[0],hostile)) {
            drop_ambient(a);continue;
        }
        const bool incoming=incoming_verdict(id,area)||(facts.hp<a.hp&&facts.last_damager!=id&&facts.last_damager!=KJA_ITEM_NONE);
        const bool attack=facts.combat_state!=0||kja_classic::combat_action(facts.head);
        const bool scripted=facts.scripted_queue||(!attack&&!npc_idle_queue(facts.head));
        const auto mode=kja_holster_npc::ambient(facts.hp>0,npc_armed(gear),false,false,hostile,attack,scripted,incoming);
        const bool same_gear=a.gear.right.object_id==gear.right.object_id&&a.gear.left.object_id==gear.left.object_id;
        if(mode==kja_holster_npc::Ambient::ready&&hostile&&!attack&&!incoming&&!scripted&&same_gear&&
            (a.npc_carried||a.clip.active)&&current(a)) {
            a.state.reason="ambient_alert";
            present_npc(a,true,false,true,false);
            if(!a.npc_carried&&!a.clip.active)drop_ambient(a,true);
            continue;
        }
        if(mode!=kja_holster_npc::Ambient::calm) {
            drop_ambient(a,mode==kja_holster_npc::Ambient::ready,attack||incoming);continue;
        }
        if(!same_gear||(a.body&&!current(a))) {
            drop_ambient(a);continue;
        }
        a.hp=facts.hp;a.gear=gear;
        if(clock_ms-a.npc_calm_since<kja_holster_npc::native_settle_ms)continue;
        a.state.drawn=false;a.state.sheath=kja_h13::Sheath::Holstered;a.state.reason="ambient_calm";
        present_npc(a,false,false,true,false);
    }
    if(!npc_fault)find_ambient(area,ids);
    else clear_ambient();
}

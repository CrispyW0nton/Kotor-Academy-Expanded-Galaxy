// Included inside the bridge's existing anonymous namespace, after native adapters.
bool hk50_recovery_enabled=false;
bool hk50_recovery_owned(uint32_t id){
    // Do not use runtime.owns(): its live() gate can hide a retained owner.
    return id==kja_hk50_recovery::actor&&kja_enemy::runtime.owner.owns(id);
}
bool hk50_recovery_yield(uint32_t id){
    auto& r=kja_enemy::runtime;
    if(id!=kja_hk50_recovery::actor||!game_thread||GetCurrentThreadId()!=game_thread||
       r.thread!=game_thread||r.faulted||kja_enemy::nat::faulted)return false;
    const int slot=r.owner.find_owning(id);
    if(slot>=0)r.release(slot,KJA_NPC_R_SCRIPTED);
    // This repair releases only the exact stranded HK. Never clear a queue or
    // invoke release_all/fault_check here; normal runtime fault handling owns that.
    return !r.faulted&&!kja_enemy::nat::faulted&&!r.owner.owns(id);
}
// Bounded changes only, opt-in recovery only. Never claims native completion.
void hk50_recovery_activation(const kja_hk50_recovery::Input& i){
    using namespace kja_hk50_recovery;
    if(!hk50_recovery_enabled)return;
    static bool have=false;static Activation last=Activation::disabled;static const char* last_probe="";static unsigned count=0;
    const auto reason=activation(kja_hk50_recovery_native::driver,i);
    const char* probe=kja_hk50_recovery_native::probe_reason;
    if(count<64&&(!have||reason!=last||strcmp(probe,last_probe)!=0)){
        have=true;last=reason;last_probe=probe;++count;
        log("HK50REC01 activation=%s probe=%s configured=1 native=%d actor=%08x player=%08x area=%08x generation=%u; gameplay_completed=0%s",
            activation_name(reason),probe,int(native_enabled),actor,i.player,i.area,i.load_generation,count==64?" log_limit=64":"");
    }
}
void hk50_recovery_frame(){
    using namespace kja_hk50_recovery;
    Input i{};i.now=GetTickCount64();i.enabled=hk50_recovery_enabled&&native_enabled;
    i.exact=true; // Full executable hash passed before bridge initialization.
    i.thread=game_thread&&GetCurrentThreadId()==game_thread;
    if(!i.enabled||!i.thread){kja_hk50_recovery_native::driver.due(i);hk50_recovery_activation(i);return;}
    // This is the final native job. Refresh scene, PC and area now, not from the
    // earlier combat snapshot. The adapter re-resolves them after resource leases.
    const auto scene=kja_script::read();
    i.loading=scene.loading||scene.no_world;
    i.paused=host.paused||scene.pause;
    i.gui=host.gui||scene.gui||scene.party;
    i.scripted=scene.fault||scene.server_dialogue||scene.client_dialogue||scene.cutscene||
        scene.movie||scene.stunt||scene.approach||testkit_native_busy;
    i.classic_round=host.classic_round;
    i.module=_stricmp(output.module_name,"101per")==0;
    __try{
        i.loading=i.loading||kja_form_native::save_load_flag();
        uintptr_t pc=0;uint32_t id=0;
        if(!i.loading&&kja_race_native::controlled({game_thread,true,true},id,pc)&&id==scene.player_id){
            i.player=id;i.area=kja_testkit_native::at<uint32_t>(pc,0x90);
            i.alive=kja_cb_native::hp(pc)>0;
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){i.scripted=true;}
    static Context context;
    i.load_generation=context.observe(i.loading||scene.fault,i.player,i.area,module_rt.epoch);
    kja_hk50_recovery_native::frame(game_thread,i,hk50_recovery_owned,hk50_recovery_yield,log);
    hk50_recovery_activation(i);
}

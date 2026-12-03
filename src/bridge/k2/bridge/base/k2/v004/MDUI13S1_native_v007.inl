// Included once inside the bridge namespace, immediately after INPUT02b glue.
// No new detours, keyboard hooks, mode-switch implementation, holster path or damage calls.
bool foreground();
const char* md13s1_native_guide();
bool md13s1_guide=false,md13s1_volume=false,md13s1_hud=false,md13s1_emotes=false,md13s1_gamepad=false;
int md13s1_master=100,md13s1_pad_index=0,md13s1_look_rate=1800;
uint64_t md13s1_pad_used=0;
uint64_t md13s1_pad_ms=0;uint32_t md13s1_pad_dx=0,md13s1_pad_dy=0,md13s1_pad_wheel=0;
float md13s1_frac_x=0,md13s1_frac_y=0;
kja_mdui13s1::Pad md13s1_pad;
kja_mdui13s1::PadResult md13s1_pad_result;
kja_mdui13s1::PadChannel md13s1_pad_channel;
HMODULE md13s1_xinput=nullptr;
using MDUI13S1_GetState=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
MDUI13S1_GetState md13s1_get_state=nullptr;
void md13s1_configure(const wchar_t* ini){
    md13s1_guide=GetPrivateProfileIntW(L"kja",L"md13s1_combat_guide",0,ini)!=0;
    md13s1_volume=GetPrivateProfileIntW(L"kja",L"md13s1_volume",0,ini)!=0;
    md13s1_hud=GetPrivateProfileIntW(L"kja",L"md13s1_hud",0,ini)!=0;
    md13s1_emotes=GetPrivateProfileIntW(L"kja",L"md13s1_emotes",0,ini)!=0;
    md13s1_gamepad=GetPrivateProfileIntW(L"kja",L"md13s1_gamepad",0,ini)!=0;
    md13s1_master=kja_mdui13s1::percent(int(GetPrivateProfileIntW(L"kja",L"md13s1_master_pct",100,ini)));
    md13s1_pad_index=(std::min)(3,int(GetPrivateProfileIntW(L"kja",L"md13s1_pad_index",0,ini)));
    md13s1_look_rate=(std::max)(100,(std::min)(6000,int(GetPrivateProfileIntW(L"kja",L"md13s1_look_counts_per_s",1800,ini))));
    if(md13s1_gamepad){
        // Absolute System32 path, no DLL search in the game directory and no additional import library.
        wchar_t dll[MAX_PATH]{};const UINT n=GetSystemDirectoryW(dll,MAX_PATH);
        if(n&&n<MAX_PATH-16){wcscat_s(dll,L"\\xinput1_4.dll");md13s1_xinput=LoadLibraryW(dll);}
        if(md13s1_xinput)md13s1_get_state=reinterpret_cast<MDUI13S1_GetState>(GetProcAddress(md13s1_xinput,"XInputGetState"));
        if(!md13s1_get_state){md13s1_gamepad=false;log("MDUI13S1 gamepad refused why=xinput1_4_unavailable native_K2_unchanged=1");}
    }
    kja_optmenu13p::guide_text=md13s1_guide?&md13s1_native_guide:nullptr;
    kja_optmenu13p::option_count=kja_optmenu13p::all_options-(md13s1_guide?0:1);
    log("MDUI13S1 config guide=%d volume=%d hud=%d emotes=%d gamepad=%d master_pct=%d defaults=off uncompiled_candidate=1",
        int(md13s1_guide),int(md13s1_volume),int(md13s1_hud),int(md13s1_emotes),int(md13s1_gamepad),md13s1_master);
}
bool md13s1_pad_live(){return md13s1_gamepad&&control.active&&control.requested&&host.player_valid&&host.foreground&&
    !host.gui&&!host.paused&&!host.scripted_reason&&!control.lease_now()&&!classic_cursor&&output.player_owner==KJA_OWNER_JA&&
    control.combat_mode==KJA_COMBAT_ACTION&&!flourish.withhold()&&!kja_rageanim::withhold()&&!kja_throw::yielding()&&!kja_item_runtime::animation.live();}
void md13s1_pad_poll(){
    if(!md13s1_gamepad||!md13s1_get_state)return;
    const auto script=kja_script::read();
    const bool world=foreground()&&host.player_valid&&!devcon_capture()&&!script.fault&&!script.loading&&!script.no_world&&
        kja_script::reason(script,host.player_valid)==KJA_SCRIPT_NONE&&!host.paused&&!host.gui&&!host.scripted_reason&&!control.lease_now();
    XINPUT_STATE xs{};kja_mdui13s1::PadSample s{};
    s.connected=md13s1_get_state(DWORD(md13s1_pad_index),&xs)==ERROR_SUCCESS;
    if(s.connected){const auto& p=xs.Gamepad;s.buttons=p.wButtons;s.rt=p.bRightTrigger;s.lt=p.bLeftTrigger;s.lx=p.sThumbLX;s.ly=p.sThumbLY;s.rx=p.sThumbRX;s.ry=p.sThumbRY;}
    md13s1_pad_result=md13s1_pad.step(s,world&&md13s1_pad_live(),world,polled_equipment.player_id,polled_equipment.revision,module_rt.epoch);
    // This is a request to the existing toggle owner. Its validation/implementation are unchanged.
    if(md13s1_pad_result.toggle)InterlockedExchange(&toggle_pending,1);
    const uint64_t ms=GetTickCount64();
    if(md13s1_pad_result.attack||md13s1_pad_result.cast||md13s1_pad_result.wheel||md13s1_pad_result.x!=0||md13s1_pad_result.y!=0||md13s1_pad_result.lookx!=0||md13s1_pad_result.looky!=0)md13s1_pad_used=ms;
    const float dt=md13s1_pad_ms&&ms>=md13s1_pad_ms?float((std::min)(ms-md13s1_pad_ms,100ull))*.001f:0.f;
    md13s1_pad_ms=ms;
    if(world&&md13s1_pad_live()){
        md13s1_frac_x+=md13s1_pad_result.lookx*float(md13s1_look_rate)*dt;
        md13s1_frac_y-=md13s1_pad_result.looky*float(md13s1_look_rate)*dt;
        const int x=int(md13s1_frac_x),y=int(md13s1_frac_y);md13s1_frac_x-=x;md13s1_frac_y-=y;
        md13s1_pad_dx+=uint32_t(x);md13s1_pad_dy+=uint32_t(y);
        md13s1_pad_wheel+=uint32_t(md13s1_pad_result.wheel*120);
    }else md13s1_frac_x=md13s1_frac_y=0;
}
bool md13s1_pad_action(const char* action){
    if(!md13s1_pad_live())return false;
    return (!strcmp(action,"mdguard")&&md13s1_pad_result.guard)||(!strcmp(action,"attack")&&md13s1_pad_result.attack)||(!strcmp(action,"cast")&&md13s1_pad_result.cast);
}
void md13s1_pad_merge(bool* physical){
    if(!md13s1_pad_live())return;
    for(const char* a:{"attack","cast"}){const int key=input01.special(a);
        if(key>0&&key<kja_input::key_count&&input01.owners[kja_input::Action][key]!=kja_input::K2&&
            input01.owners[kja_input::Action][key]!=kja_input::Blocked)physical[key]=physical[key]||md13s1_pad_action(a);}
}
void md13s1_pad_publish(){
    if(!md13s1_gamepad)return;
    kja_mdui13s1::PadPacket p{};p.qpc=kja::now();p.frame=output.frame;
    p.actor=polled_equipment.player_id;p.revision=polled_equipment.revision;p.epoch=kja_get_script(&output).epoch;
    p.enabled=md13s1_pad_live()?1:0;
    if(p.enabled){int forward=0,right=0;kja_mdui13s1::command_axes(md13s1_pad_result.x,md13s1_pad_result.y,forward,right);p.forward=forward;p.right=right;}
    if(md13s1_pad_channel.open(true,GetTickCount64()))md13s1_pad_channel.write(p);
}
// Retail x86 read only. GetClientOptions and 4D/4E/4F are established by 0072FB00/007DA7B0.
bool md13s1_read_volumes(int& effects,int& voice,int& music){
    __try{const uintptr_t app=*reinterpret_cast<const uintptr_t*>(0xa1b4a4);
        const uintptr_t cl=app?*reinterpret_cast<const uintptr_t*>(app+4):0;if(!cl)return false;
        using Get=uintptr_t(__thiscall*)(uintptr_t);const uintptr_t opt=reinterpret_cast<Get>(0x72fb00)(cl);if(!opt)return false;
        music=*reinterpret_cast<const uint8_t*>(opt+0x4d);voice=*reinterpret_cast<const uint8_t*>(opt+0x4e);effects=*reinterpret_cast<const uint8_t*>(opt+0x4f);
        return music<=100&&voice<=100&&effects<=100;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
void md13s1_audio_tick(bool linked){
    if(!md13s1_volume||!linked||!shared)return;
    int effects=0,voice=0,music=0;const bool valid=md13s1_read_volumes(effects,voice,music);
    const bool active=valid&&control.active&&!classic_cursor&&host.foreground&&!host.gui&&!host.paused&&!host.scripted_reason;
    const auto gain=kja_mdui13s1::gains(md13s1_master,effects,voice,music,active);
    char command[128]{};sprintf_s(command,"s_volume %.3f;s_volumeVoice %.3f;s_musicvolume %.3f",double(gain.effects),double(gain.voice),double(gain.music));
    static char sent[128]{};static uint64_t sent_at=0;static uint32_t peer_frame=0;
    kja_ja_block peer{};const auto now=kja::now(),hz=kja::frequency();
    if(!kja::read(shared->ja,peer)||kja::age_ms(peer.qpc,now,hz)>KJA_STALE_MS)return;
    const bool restarted=peer.frame<peer_frame;peer_frame=peer.frame;
    // Heartbeat handles JA cvar reset/restart even when the K2 slider itself did not move.
    if(!strcmp(sent,command)&&!restarted&&now>=sent_at&&now-sent_at<hz)return;
    if(control.pending(output,&peer,now,hz)||control.motion.waiting)return;
    output.command=KJA_CMD_EXEC;strcpy_s(output.command_text,command);control.stamp_command(output,now);control.external_pending=true;
    strcpy_s(sent,command);sent_at=now;
    log("MDUI13S1 volume live=%d read=%d master=%d effects=%d voice=%d music=%d ja=%.3f/%.3f/%.3f",
        int(active),int(valid),md13s1_master,effects,voice,music,double(gain.effects),double(gain.voice),double(gain.music));
}
struct MDUI13S1_EmoteLease {bool active=false;uint32_t actor=0,revision=0,epoch=0;uintptr_t gob=0,model=0,run=0;uint64_t until=0;unsigned row=0,repairs=0;float cursor=.001f,length=0;char name[33]{};};
MDUI13S1_EmoteLease md13s1_emote;
int md13s1_emote_request=-1;uint64_t md13s1_emote_requested=0;
void md13s1_emote_stop(const char* reason){
    if(md13s1_emote.active){
        // Compare current actor incarnation/body/model and exact run pointer before removal.
        __try{uintptr_t anim=0,gob=0;const auto cc=kja_item_present::client_creature(md13s1_emote.actor);
            if(md13s1_emote.epoch==module_rt.epoch&&md13s1_emote.revision==polled_equipment.revision&&
                md13s1_emote.actor==polled_equipment.player_id&&cc&&kja_item_present::body(cc,anim,gob)&&
                gob==md13s1_emote.gob&&kja_item_present::rd<uintptr_t>(gob+0x84)==md13s1_emote.model&&
                kja_item_present::find_run(gob,md13s1_emote.name,false)==md13s1_emote.run)
                kja_item_present::remove(gob,md13s1_emote.name);
        }__except(EXCEPTION_EXECUTE_HANDLER){}
        log("MDUI13S1 emote stop actor=%08x reason=%s",md13s1_emote.actor,reason);
    }
    md13s1_emote={};
}
bool md13s1_emote_start(int index){
    __try{using namespace kja_item_present;
        uintptr_t anim=0,gob=0;const auto cc=client_creature(polled_equipment.player_id);
        if(!cc||!body(cc,anim,gob))return false;
        using Map=uint16_t(__thiscall*)(uintptr_t,uint32_t);using Length=float(__thiscall*)(uintptr_t,uint32_t);
        const unsigned row=reinterpret_cast<Map>(0x863650)(anim,kja_mdui13s1::emotes[index].state);
        if(!row||row>=10000)return false;
        const float duration=reinterpret_cast<Length>(0x860610)(anim,row);
        if(!std::isfinite(duration)||duration<100||duration>8000)return false;
        if(find_run(gob,nullptr,true))return false; // do not claim another presentation owner's fresh run
        submit(anim,row,.001f);const uintptr_t run=find_run(gob,nullptr,true);if(!run)return false;
        const uintptr_t clip=rd<uintptr_t>(run);if(!clip)return false;
        md13s1_emote={};md13s1_emote.active=true;md13s1_emote.actor=polled_equipment.player_id;
        md13s1_emote.revision=polled_equipment.revision;md13s1_emote.epoch=module_rt.epoch;
        md13s1_emote.gob=gob;md13s1_emote.model=rd<uintptr_t>(gob+0x84);md13s1_emote.run=run;
        memcpy(md13s1_emote.name,reinterpret_cast<const void*>(clip+8),32);md13s1_emote.name[32]=0;
        md13s1_emote.row=row;md13s1_emote.length=duration*.001f;
        md13s1_emote.until=GetTickCount64()+uint64_t(duration)+150;
        third_person_actions.stop();
        log("MDUI13S1 emote start actor=%08x id=%s row=%u name=%s ms=%.0f",md13s1_emote.actor,kja_mdui13s1::emotes[index].id,row,md13s1_emote.name,double(duration));return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){md13s1_emote={};return false;}
}
bool md13s1_emote_maintain();
void md13s1_emote_tick(const kja_ja_block* peer,bool stun){
    const auto now=kja::now(),hz=kja::frequency();
    const bool fresh=peer&&kja::age_ms(peer->qpc,now,hz)<=KJA_STALE_MS;
    const auto& state=combat_stream.state;
    bool threat=host.in_combat||!state.host_epoch||state.player_id!=polled_equipment.player_id||
        !(state.flags&KJA_CB_ENABLED)||!kja_cb::fresh(state.qpc,now,hz)||state.entity_count>KJA_CB_ENTITIES;
    for(uint32_t i=0;!threat&&i<state.entity_count;++i)if((state.entities[i].flags&KJA_CB_ALIVE)&&
        !(state.entities[i].flags&kja_companion::Party)&&state.entities[i].hp>0)threat=true;
    bool intentional=md13s1_pad_result.attack||md13s1_pad_result.cast||md13s1_pad_result.x!=0||md13s1_pad_result.y!=0||
        md13s1_pad_result.lookx!=0||md13s1_pad_result.looky!=0||md13s1_pad_result.wheel!=0;
    static uint32_t last_dx=0,last_dy=0;
    AcquireSRWLockShared(&input_lock);
    intentional=intentional||buttons!=0||dx!=last_dx||dy!=last_dy;last_dx=dx;last_dy=dy;
    for(const char* a:{"forward","back","left","right","jump","crouch","attack","altattack","cast","flourish","saber","targetprev","targetnext"})intentional=intentional||input02_down(a);
    ReleaseSRWLockShared(&input_lock);
    const bool ground=fresh&&(peer->flags&KJA_JA_ON_GROUND)&&!(peer->flags&(KJA_JA_IN_AIR|KJA_JA_FORCE_JUMP|KJA_JA_WALL_MOVE|KJA_JA_ACROBATIC));
    const double speed2=fresh?double(peer->velocity_k2.x)*peer->velocity_k2.x+double(peer->velocity_k2.y)*peer->velocity_k2.y+double(peer->velocity_k2.z)*peer->velocity_k2.z:100.;
    kja_mdui13s1::EmoteGuard guard{false,fresh&&(peer->flags&KJA_JA_THIRD_PERSON)!=0,threat,
        stun||flourish.withhold()||kja_rageanim::withhold()||kja_force02::yielding()||kja_throw::yielding()||
        kja_item_runtime::animation.live()||third_person_actions.holding_ready(),intentional,ground&&speed2<.01,state.player_hp>0};
    // Emotes do not require a connected/enabled gamepad.
    guard.live=md13s1_emotes&&control.active&&control.requested&&host.player_valid&&host.foreground&&!host.gui&&!host.paused&&
        !host.scripted_reason&&!control.lease_now()&&!classic_cursor&&output.player_owner==KJA_OWNER_JA&&control.combat_mode==KJA_COMBAT_ACTION;
    const bool allowed=kja_mdui13s1::emote_allowed(guard);
    if(md13s1_emote.active&&(!allowed||md13s1_emote.actor!=polled_equipment.player_id||md13s1_emote.revision!=polled_equipment.revision||
        md13s1_emote.epoch!=module_rt.epoch||!md13s1_emote_maintain()||GetTickCount64()>=md13s1_emote.until))md13s1_emote_stop(!allowed?"combat_input_or_barrier":"end_or_identity");
    if(md13s1_emote_request>=0){
        if(threat||GetTickCount64()-md13s1_emote_requested>10000){md13s1_emote_request=-1;log("MDUI13S1 emote request cancelled reason=combat_or_timeout");}
        else if(allowed){const int which=md13s1_emote_request;md13s1_emote_request=-1;md13s1_emote_stop("replace");
            if(!md13s1_emote_start(which))log("MDUI13S1 emote refused reason=body_or_clip");}
    }
}
bool md13s1_emote_maintain(){
    if(!md13s1_emote.active)return false;
    __try{using namespace kja_item_present;uintptr_t anim=0,gob=0;const auto cc=client_creature(md13s1_emote.actor);
        if(!cc||!body(cc,anim,gob)||gob!=md13s1_emote.gob||rd<uintptr_t>(gob+0x84)!=md13s1_emote.model)return false;
        const auto run=find_run(gob,md13s1_emote.name,false);
        if(run){if(run!=md13s1_emote.run)return false;const float c=rd<float>(run+0x10);
            if(!std::isfinite(c)||c<0)return false;md13s1_emote.cursor=c;return c<md13s1_emote.length-.025f;}
        // K2 may replace its looping base run during Update. Repair only our known row/cursor, bounded like ITEMANIM02.
        if(md13s1_emote.repairs>=6||md13s1_emote.cursor>=md13s1_emote.length-.05f||find_run(gob,nullptr,true))return false;
        submit(anim,md13s1_emote.row,(std::max)(.001f,md13s1_emote.cursor));
        const auto repaired=find_run(gob,md13s1_emote.name,false);if(!repaired)return false;
        md13s1_emote.run=repaired;++md13s1_emote.repairs;return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
float md13s1_emote_weight(){return md13s1_emote.active?0.f:1.f;}

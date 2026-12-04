// Inside bridge anonymous namespace, after all presentation includes. No new
// hook, no IPC-layout change. Captured values only; fresh actor/tree resolution
// precedes every native read/write, including restoration of an outgoing fade.
#include "posecut53_native_v001.inl"
namespace dlgpose13s {
using kja_pose::PartTRS;
struct Fade {
    bool active=false;uint32_t actor=0,area=0,generation=0;unsigned weapon=0;
    uintptr_t gob=0,model=0,root=0;const kja_pose::Map* map=nullptr;
    double start=0.;bool member[kja_pose::max_nodes]{},touched[kja_pose::max_nodes]{};
    PartTRS from[kja_pose::max_nodes]{},saved[kja_pose::max_nodes]{},written[kja_pose::max_nodes]{};
    bool fj_member[kja_fpj::joint_count]{},fj_touched[kja_fpj::joint_count]{};
    PartTRS fj_from[kja_fpj::joint_count]{},fj_saved[kja_fpj::joint_count]{},fj_written[kja_fpj::joint_count]{};
};
Fade fades[KJA_NPC_SLOTS+1];
kja_pose::Cache probe; // one reusable read-only resolver, never an old-tree writer
bool was_live=false;uint32_t actor_seen=0;
double clock_s(){return double(kja::now())/double(kja::frequency());}
bool safe_world(){const auto s=kja_script::read();return !s.fault&&!s.loading&&!s.no_world&&!s.movie;}
uintptr_t current_body(uint32_t id){
    const uintptr_t c=kja_enemy::nat::creature(id);
    return c?kja_enemy::nat::gob_of(kja_enemy::nat::client_creature(c)):0;
}
bool resolve(Fade& f){
    if(!safe_world()||uint32_t(kja_target02::area)!=f.area)return false;
    const uintptr_t body=current_body(f.actor);
    // Compare tokens before touching the old tree; build walks only this fresh body.
    if(!body||body!=f.gob||!probe.build(body,f.generation)||probe.map!=f.map||probe.model!=f.model||probe.root!=f.root)return false;
    return probe.identity();
}
void finish_fade(Fade& f){
    if(!f.active)return;
    if(!resolve(f)){f={};return;}
    for(int i=0;i<f.map->count;++i)if(f.touched[i]){
        PartTRS cur{};auto& h=probe.h[i];
        if(kja_pose::copy_read(h.part+8,&cur,sizeof(cur))&&kja_pose::writable(h.part+8,sizeof(cur))){
            const auto out=kja_dlgpose13s::restore_channels(cur,f.written[i],f.saved[i]);
            kja_pose::copy_write(h.part+8,&out,sizeof(out));
        }
        f.touched[i]=false;
    }
    for(int i=0;i<kja_fpj::joint_count;++i)if(f.fj_touched[i]){
        const auto& j=probe.fpj[i];PartTRS cur{};
        if(probe.fpj_same(j)&&kja_pose::copy_read(j.part+8,&cur,sizeof(cur))&&kja_pose::writable(j.part+8,sizeof(cur))){
            const auto out=kja_dlgpose13s::restore_channels(cur,f.fj_written[i],f.fj_saved[i]);
            kja_pose::copy_write(j.part+8,&out,sizeof(out));
        }
        f.fj_touched[i]=false;
    }
    const unsigned char dirty=1;kja_pose::copy_write(f.gob+0x13,&dirty,1);
    if(clock_s()-f.start>=kja_dlgpose13s::blend_s)f={};
}
void finish(){
    if(!kja_dlgpose13s::enabled)return;
    kja_dlgpose13s::now_s=clock_s();
    __try{for(auto& f:fades)finish_fade(f);}
    __except(EXCEPTION_EXECUTE_HANDLER){for(auto& f:fades)f={};log("DLGPOSE13S release owner=k2 weapon=unknown reason=fade_restore_fault");}
}
const char* reason(const kja_script::Sample& s){
    if(s.fault||s.loading||s.no_world||!host.player_valid)return "world_unavailable";
    if(s.movie)return "movie";
    if(s.stunt||s.cutscene)return "cutscene";
    if(s.server_dialogue||s.client_dialogue)return "dialogue";
    if(s.gui||host.gui)return "gui";
    if(s.approach||control.lease_now())return "native_interaction";
    if(kja_item_runtime::animation.live())return "item_use";
    if(s.pause||host.paused)return "pause";
    if(party02.pending)return "party_switch";
    if(kja_script_blocked(&output)||control.script_hold)return "native_control";
    if(!control.requested||control.combat_mode!=KJA_COMBAT_ACTION)return "kotor_mode";
    if(!native_enabled||!control.active||!control.synced||control.resume_wait||output.player_owner!=KJA_OWNER_JA)return "await_gameplay";
    return nullptr;
}
const char* reason(){return reason(kja_script::read());}
void capture(const kja_pose::Cache& cache,uint32_t actor,unsigned weapon,const char* why){
    if(!kja_dlgpose13s::enabled||!actor||!safe_world()||!cache.map||!cache.identity())return;
    if(current_body(actor)!=cache.gob)return;
    for(auto& f:fades)if(f.active&&f.actor==actor&&f.gob==cache.gob)return; // never restart a fade on repeated barriers
    Fade* target=nullptr;for(auto& f:fades)if(!f.active){target=&f;break;}if(!target)return;
    auto& f=*target;f={};f.actor=actor;f.weapon=weapon;f.area=uint32_t(kja_target02::area);
    f.gob=cache.gob;f.model=cache.model;f.root=cache.root;f.map=cache.map;f.generation=cache.generation;f.start=clock_s();
    unsigned count=0;for(int i=0;i<cache.map->count;++i)if(cache.map->entries[i].parent>=0&&!kja_dlgpose13s::equal(cache.map->entries[i].name,"cutscenedummy")&&!kja_dlgpose13s::equal(cache.map->entries[i].name,"rootdummy")&&cache.h[i].has_previous&&kja_pose::unit_trs(cache.h[i].previous)){
        f.member[i]=true;f.from[i]=cache.h[i].previous;++count;
    }
    for(int i=0;i<kja_fpj::joint_count;++i)if((cache.fpj[i].touched||(cache.fpj_active&&cache.fpj_want[i]))&&kja_pose::unit_trs(cache.fpj[i].written)){
        f.fj_member[i]=true;f.fj_from[i]=cache.fpj[i].written;++count;
    }
    f.active=count!=0;
    log("DLGPOSE13S release owner=k2 weapon=%u reason=%s actor=%08x fade_nodes=%u blend_ms=%.0f",weapon,why,actor,count,double(kja_dlgpose13s::blend_s*1000));
}
void release_player(){
    if(!kja_dlgpose13s::enabled)return;
    const char* why=reason();if(!why)why="visual_release";
    capture(pose_stream.cache,polled_equipment.player_id,polled_equipment.right.weapon_class,why);
    // FPWEAP02 normally suspends in a kept GUI. Native body ownership instead
    // retires presentation, procedural deltas, READY contacts and named FP runs.
    fpweap02_off();kja_fpsuper::spin=0.;kja_fpsuper::delta_ok=false;
    pose_stream.fp_weight=0.f;pose_stream.blend=1.f;pose_stream.cast_source={};
    was_live=false;
}
bool poll(){
    if(!kja_dlgpose13s::enabled&&!posecut53::enabled)return false;
    const auto s=kja_script::read();
    posecut53::poll(s);
    if(!kja_dlgpose13s::enabled)return false;
    kja_dlgpose13s::now_s=clock_s();
    kja_dlgpose13s::native_control=reason(s)!=nullptr;
    if(kja_dlgpose13s::native_control){
        release_visuals(); // existing qualified run retirement + selective byte restoration
        return true;
    }
    return false;
}
void restored(){
    if(!kja_dlgpose13s::enabled||!pose_stream.ready||reason())return;
    if(!was_live||actor_seen!=polled_equipment.player_id){
        actor_seen=polled_equipment.player_id;was_live=true;
        log("DLGPOSE13S restore owner=ja weapon=%u reason=fresh_gameplay_pose actor=%08x blend_ms=%.0f",polled_equipment.right.weapon_class,actor_seen,double(kja_dlgpose13s::blend_s*1000));
    }
}
void render(){
    if(!kja_dlgpose13s::enabled)return;
    __try{
        for(auto& f:fades){
            if(!f.active)continue;
            // A new, paired NPC grant must not be painted over by its outgoing fade.
            const int slot=kja_enemy::runtime.owner.find_owning(f.actor);
            const bool npc_again=slot>=0&&kja_enemy::runtime.slot[slot].pose.ready&&
                kja_enemy::runtime.owner.slot[slot].state==KJA_NPC_OWNED;
            // A resumed native-to-JA fade owns this actor from now on.
            if(npc_again||(f.actor==polled_equipment.player_id&&!reason())||clock_s()-f.start>=kja_dlgpose13s::blend_s){finish_fade(f);f={};continue;}
            if(!resolve(f)){f={};continue;}
            const float w=1.f-kja_dlgpose13s::share(clock_s()-f.start);
            for(int i=0;i<f.map->count;++i)if(f.member[i]){
                auto& h=probe.h[i];PartTRS cur{};
                if(!kja_pose::copy_read(h.part+8,&cur,sizeof(cur))||!kja_pose::unit_trs(cur)||!kja_pose::writable(h.part+8,sizeof(cur)))continue;
                if(!f.touched[i])f.saved[i]=cur;
                else kja_dlgpose13s::observe_channels(f.saved[i],cur,f.written[i]);
                const auto out=kja_pose::mix(f.saved[i],f.from[i],w);
                if(kja_pose::copy_write(h.part+8,&out,sizeof(out))){f.written[i]=out;f.touched[i]=true;}
            }
            for(int i=0;i<kja_fpj::joint_count;++i)if(f.fj_member[i]){
                const auto& j=probe.fpj[i];PartTRS cur{};
                if(!probe.fpj_same(j)||!kja_pose::copy_read(j.part+8,&cur,sizeof(cur))||!kja_pose::unit_trs(cur)||!kja_pose::writable(j.part+8,sizeof(cur)))continue;
                if(!f.fj_touched[i])f.fj_saved[i]=cur;else kja_dlgpose13s::observe_channels(f.fj_saved[i],cur,f.fj_written[i]);
                const auto out=kja_pose::mix(f.fj_saved[i],f.fj_from[i],w);
                if(kja_pose::copy_write(j.part+8,&out,sizeof(out))){f.fj_written[i]=out;f.fj_touched[i]=true;}
            }
            const unsigned char dirty=1;kja_pose::copy_write(f.gob+0x13,&dirty,1);update_dependents(f.gob);
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){for(auto& f:fades)f={};log("DLGPOSE13S release owner=k2 weapon=unknown reason=fade_render_fault");}
}
} // namespace dlgpose13s
void dlgpose13s_finish(){posecut53::finish();dlgpose13s::finish();}
bool dlgpose13s_poll(){return dlgpose13s::poll();}
void dlgpose13s_release_player(){dlgpose13s::release_player();}
void dlgpose13s_restored(){dlgpose13s::restored();}
void dlgpose13s_render(){dlgpose13s::render();posecut53::draw(0);posecut53::diag();} // POSECUT53 v003: diag
void dlgpose13s_npc_restored(uint32_t actor,unsigned weapon){
    if(kja_dlgpose13s::enabled)log("DLGPOSE13S restore owner=ja weapon=%u reason=fresh_companion_pose actor=%08x blend_ms=80",weapon,actor);
}
void dlgpose13s_configure(const wchar_t* ini){
    posecut53::configure(ini);
    kja_dlgpose13s::enabled=GetPrivateProfileIntW(L"kja",L"dlgpose13s",1,ini)!=0;
    kja_dlgpose13s::capture=dlgpose13s::capture;
    kja_dlgpose13s::restored=dlgpose13s_npc_restored;
    log("DLGPOSE13S config enabled=%d blend_ms=80 channels=q,p,scale companions=longgun native_runs=qualified",int(kja_dlgpose13s::enabled));
}

// Included inside kja_cr02_bridge before the existing RANCOR02 implementation.
inline bool epochkeep01=true;
inline kja_epochkeep::Scope epochkeep_scope;
inline uint64_t epochkeep_resume_until=0; // only a recorded soft-pause resume, maximum 1000 ms
inline kja_epochkeep::Pose epochkeep_pose[KJA_CR_SLOTS];
struct EpochkeepClip {uint32_t id=0,generation=0,owner=0,sequence=0;char name[33]{};float speed=0,time=0;};
inline EpochkeepClip epochkeep_clip[KJA_CR_SLOTS];

// AnimRun +4 is the speed passed to Gob::PlayAnimation (004e3270);
// +10 is the existing CREATURE02 owned-run cursor. Re-resolve every time.
inline bool epochkeep_run(int i,bool hold){
    auto& saved=epochkeep_clip[i];const auto& x=layer.s[i];
    if(x.st==N::St::Free){saved={};return true;}
    if(saved.id&&(saved.id!=x.id||saved.generation!=x.generation||saved.owner!=x.owner_epoch||saved.sequence!=x.clip_seq))saved={};
    __try {
        const uintptr_t run=kja_droid_native::owned_run(gob_for(x.id),lease[i]);
        if(!run){const bool ok=!saved.id;saved={};return ok;}
        float& speed=*reinterpret_cast<float*>(run+4);float& time=*reinterpret_cast<float*>(run+0x10);
        if(!std::isfinite(speed)||!std::isfinite(time)||speed<0||speed>100||time<0||time>120)return false;
        if(hold){
            if(!saved.id){saved.id=x.id;saved.generation=x.generation;saved.owner=x.owner_epoch;saved.sequence=x.clip_seq;
                strcpy_s(saved.name,lease[i].name);saved.speed=speed;saved.time=time;}
            if(strcmp(saved.name,lease[i].name))return false;
            speed=0;time=saved.time;return true;
        }
        if(saved.id){
            if(strcmp(saved.name,lease[i].name)||speed!=0)return false;
            time=saved.time;speed=saved.speed;saved={};
        }
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){++seh;return false;}
}
inline void epochkeep_runs(bool hold){
    if(!epochkeep01)return;
    for(int i=0;i<int(KJA_CR_SLOTS);++i)if(!epochkeep_run(i,hold)){
        if(logf)logf("EPOCHKEEP01 clip_lost slot=%d id=%08x why=owned_run_changed",i,layer.s[i].id);
        // A native status/clip replacement remains authoritative. The ordinary
        // observe/cancel path handles the brain; never revive an interrupted grab.
        if(layer.ops.capture_release)layer.ops.capture_release(layer.ops.ctx,layer.s[i].id,"pause_clip_lost");
        epochkeep_clip[i]={};
    }
}
inline uint32_t epochkeep_begin(bool hold,bool loading,uint32_t raw,uint32_t area){
    auto& rt=kja_enemy::runtime;
    if(!epochkeep01)return raw;
    N::Facts player{};const bool alive=op_facts(nullptr,rt.player,player)&&player.valid&&player.hp>0&&player.area==area;
    const bool hard=loading||!rt.live()||rt.in.scripted||!rt.in.requested||!rt.in.action||!alive;
    const auto d=epochkeep_scope.sample(raw,rt.player,area,layer.arena,hard,hold,now_ms());
    if(d.release||hard){
        const char* why=loading?"loading":!alive?"player_lost_or_dead":rt.in.scripted?"native_scene":d.why;
        if(d.release&&logf)logf("EPOCHKEEP01 release why=%s combat=%u creature=%u",why,raw,d.epoch);
        bool occupied=false;for(const auto& x:layer.s)occupied=occupied||x.st!=N::St::Free;
        epochkeep_resume_until=0;
        if(d.release||occupied)layer.release_all(why); // one retirement; no main-menu watermark flood
        for(auto& p:epochkeep_pose)p={};for(auto& c:epochkeep_clip)c={};
    }else if(d.keep){
        if(!hold&&d.paused_ms)epochkeep_resume_until=now_ms()+1000;
        for(int i=0;i<int(KJA_CR_SLOTS);++i)if(layer.s[i].st!=N::St::Free&&logf)
            logf("EPOCHKEEP01 keep slot=%d id=%08x why=%s paused_ms=%llu combat=%u creature=%u",i,layer.s[i].id,d.why,
                static_cast<unsigned long long>(d.paused_ms),raw,d.epoch);
    }
    // Retire before attaching a new owner, never one frame after its seed.
    layer.host_epoch=d.epoch;layer.area=area;
    epochkeep_runs(hold);return d.epoch;
}
inline bool epochkeep_seed(void*,uint32_t id,uint32_t generation,uint32_t owner,kja_cr02::V3& feet,float& yaw){
    if(!epochkeep01)return true;
    auto& rt=kja_enemy::runtime;const int i=rt.owner.find_owning(id);if(i<0||!epochkeep_scope.valid||rt.owner.slot[i].generation!=generation||rt.owner.slot[i].owner_epoch!=owner)return false;
    auto& r=rt.slot[i];const auto& memo=epochkeep_pose[i];const char* from="k2_first_grant";
    if(memo.id==id&&memo.generation==generation){feet={memo.x,memo.y,memo.z};yaw=memo.yaw;from="last_ja";}
    else if(r.have_transform){feet={r.feet.x,r.feet.y,r.feet.z};yaw=r.yaw;from="accepted_ja";}
    const kja_vec3 hint{feet.x,feet.y,feet.z};
    if(!kja_cb::finite(hint)||!std::isfinite(yaw))return false;
    if(r.have_transform){const float dx=hint.x-r.feet.x,dy=hint.y-r.feet.y,dz=hint.z-r.feet.z;
        if(dx*dx+dy*dy+dz*dz>9.f)return false;} // keep the ENEMY01 three-metre admission rule
    float floor=0;kja_vec3 placed{};
    if(!nat::walk_height(id,hint,floor)||!std::isfinite(floor)||std::fabs(floor-hint.z)>3.f)return false;
    const kja_vec3 ground{hint.x,hint.y,floor};
    if(!nat::place(id,ground,yaw,false,placed))return false;
    nat::Facts verify{};
    if(!nat::facts(id,verify,false)||!verify.valid||verify.area!=epochkeep_scope.area||verify.hp<=0||
       std::fabs(verify.feet.x-ground.x)>.01f||std::fabs(verify.feet.y-ground.y)>.01f||std::fabs(verify.feet.z-ground.z)>.01f)return false;
    feet={verify.feet.x,verify.feet.y,verify.feet.z};r.feet=verify.feet;r.yaw=yaw;r.have_transform=true;
    epochkeep_pose[i]={id,generation,owner,feet.x,feet.y,feet.z,yaw};
    if(logf)logf("EPOCHKEEP01 seed slot=%d id=%08x source=%s hint=(%.3f,%.3f,%.3f) placed=(%.3f,%.3f,%.3f) yaw=%.3f ground_once=1",
        i,id,from,hint.x,hint.y,hint.z,feet.x,feet.y,feet.z,yaw);
    return true;
}
// Only the exact currently owned Souls body can consume native route work.
// Real scenes, dialogue and saved script situations were checked by upkeep first.
// A pending jump (5) still hands back: its destination/producer is not qualified
// here. Action 4 is the observed post-jump inter-area route continuation.
inline bool epochkeep_queue(int i,uint32_t head){
    if(!epochkeep01||!enabled||faulted||!layer.enabled||!layer.T.g.souls01||!layer.souls_enabled||!epochkeep_scope.valid||i<0||i>=int(KJA_CR_SLOTS)||head!=4)return false;
    auto& rt=kja_enemy::runtime;auto& r=rt.slot[i];const auto& x=layer.s[i];const auto& os=rt.owner.slot[i];
    if(x.st==N::St::Free||x.id!=os.object_id||x.generation!=os.generation||x.owner_epoch!=os.owner_epoch||
       epochkeep_scope.player!=rt.player||epochkeep_scope.area!=rt.area||!r.have_transform||kja_e09::native_round(r.grant))return false;
    const kja_vec3 sim{x.feet.x,x.feet.y,x.feet.z};
    const float dx=sim.x-r.feet.x,dy=sim.y-r.feet.y,dz=sim.z-r.feet.z;
    if(!kja_cb::finite(sim)||!std::isfinite(x.yaw)||dx*dx+dy*dy+dz*dz>9.f)return false;
    nat::Facts before{};const uintptr_t c=nat::creature(x.id);kja_vec3 placed{};
    if(!c||!nat::facts(x.id,before,false)||!before.valid||before.area!=rt.area||before.hp<=0||before.scripted_queue||
       before.dialog_owner!=kja_npc_core::DIALOG_NONE||rt.suppression_slot02(x.id,c)!=i||!rt.audit_suppression02(i,x.id,"creature_route")||!nat::clear_actions(c)||!nat::place(x.id,sim,x.yaw,false,placed))return false;
    nat::Facts check{};
    if(!nat::facts(x.id,check,false)||!check.valid||check.area!=rt.area||check.hp<=0||
       std::fabs(check.feet.x-sim.x)>.01f||std::fabs(check.feet.y-sim.y)>.01f||std::fabs(check.feet.z-sim.z)>.01f)return false;
    placed=check.feet;r.feet=placed;r.yaw=x.yaw;r.have_transform=true;++rt.sweep_clear;
    if(logf)logf("EPOCHKEEP01 queue_hold slot=%d id=%08x head=0x%X native=(%.2f,%.2f,%.2f) placed=(%.2f,%.2f,%.2f) source=last_ja",
        i,x.id,head,before.feet.x,before.feet.y,before.feet.z,placed.x,placed.y,placed.z);
    return true;
}
inline void epochkeep_publish(){
    if(!epochkeep01)return;
    for(int i=0;i<int(KJA_CR_SLOTS);++i){const auto& x=layer.s[i];if(x.st==N::St::Free)continue;
        layer.out.grants[i].flags|=kja_epochkeep::Grant;
        epochkeep_pose[i]={x.id,x.generation,x.owner_epoch,x.feet.x,x.feet.y,x.feet.z,x.yaw};
    }
}

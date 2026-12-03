#pragma once
#include "pose_runtime_v004.h"
#include "droid_native_DROID01_v001.h"
#include "blaster02_native_DUALBLAST03_v001.h"
#include "../../protocol/kja_npc_ENEMY01_v002.h"
// NPCARMS01: scalar lease only. All native arguments are re-resolved by render/release.
// The adapter seam lets offline tests exercise the SAME state machine with no retail calls.
namespace kja_npc_arms {
inline int family(const kja_npc_grant& g,bool single){
    return kja_retail_blaster::family(g.right,g.left,single);
}
inline bool gate(unsigned mode,bool ally,const kja_npc_grant& g,const kja_npc_status& st,
                 bool owned,bool active,bool transform_only,bool pose_ready,int arm_family){
    return kja_retail_blaster::enabled(mode,ally)&&owned&&active&&!transform_only&&pose_ready&&
        st.state==KJA_NPC_JA_ACTIVE&&st.object_id==g.object_id&&st.generation==g.generation&&
        st.owner_epoch==g.owner_epoch&&arm_family!=0&&
        (!(st.flags&KJA_NPC_S_FOLLOW)||arm_family>=kja_retail_blaster::Rifle);
}
enum class Sample { gone, superseded, unconfirmed, confirmed, fault };
enum class Retire { retired, superseded, fault };
enum class Submit { unavailable, deferred, submitted, fault, release_fault };
enum class Fault { none, sample, submit, release };

inline const char* fault_step(Fault fault) {
    switch(fault){
    case Fault::sample: return "sample";
    case Fault::submit: return "submit";
    case Fault::release: return "release";
    default: return "none";
    }
}

struct Clip: kja_droid_native::Clip { kja_runown::Lease owned{}; };
struct Native {
    uintptr_t gob;
    const kja_pose::Cache* cache;

    bool ready() const {
        __try{return gob&&cache&&cache->gob==gob&&cache->identity();}
        __except(EXCEPTION_EXECUTE_HANDLER){return false;}
    }

    Sample sample(const Clip& lease) const {
        __try{
            uintptr_t run=0;
            if(kja_dlgpose13s::enabled){
                kja_blaster02_native::NativeRuns op;
                switch(lease.owned.presence(op,gob,lease.name)){
                case kja_runown::Presence::gone: return Sample::gone;
                case kja_runown::Presence::foreign: return Sample::superseded;
                case kja_runown::Presence::invalid: return Sample::fault;
                case kja_runown::Presence::owned: run=lease.owned.run;break;
                }
            }else run=kja_droid_native::owned_run(gob,lease);
            if(!run)return Sample::gone;
            const float cursor=kja_droid_native::at<float>(run,0x10);
            const float weight=kja_droid_native::at<float>(run,0x14);
            if(!std::isfinite(cursor)||!std::isfinite(weight))return Sample::fault;
            return cursor>.001f&&weight>=.999f?Sample::confirmed:Sample::unconfirmed;
        }__except(EXCEPTION_EXECUTE_HANDLER){return Sample::fault;}
    }

    Retire stop(Clip& lease) const {
        __try{
            if(!lease.active&&!lease.owned.valid())return Retire::retired;
            if(!ready()){lease={};return Retire::superseded;}
            if(!kja_dlgpose13s::enabled)
                return kja_droid_native::stop(gob,lease)?Retire::retired:Retire::fault;
            kja_blaster02_native::NativeRuns op;
            const auto present=lease.owned.presence(op,gob,lease.name);
            // Retail may already have put another owner on the same animation run address.
            // Do not detach its transition, unlink it, read its cursor, or destroy it.
            if(present==kja_runown::Presence::foreign){lease={};return Retire::superseded;}
            if(present==kja_runown::Presence::invalid)return Retire::fault;
            if(present==kja_runown::Presence::owned&&!lease.owned.release(op,gob,lease.name))return Retire::fault;
            lease={};
            return Retire::retired;
        }__except(EXCEPTION_EXECUTE_HANDLER){return Retire::fault;}
    }

    Submit play(Clip& lease,const char* name,uint32_t duration,uint64_t now) const {
        using namespace kja_droid_native;
        __try{
            const auto retired=stop(lease);
            if(retired==Retire::fault)return Submit::release_fault;
            if(retired==Retire::superseded||!ready())return Submit::deferred;
            if(kja_dlgpose13s::enabled){
                if(!kja_run_generation_native::bind())return Submit::unavailable;
                kja_blaster02_native::NativeRuns op;
                const auto prior=kja_runown::Lease::scan(op,gob,name,0x4b);
                if(!prior.valid)return Submit::fault;
                if(prior.names)return Submit::deferred;
            }
            // Retirement may change the model tree. Resolve all submission arguments after it.
            const uintptr_t model=at<uintptr_t>(gob,0x84);
            const uintptr_t root=at<uintptr_t>(gob,0x98);
            const uintptr_t clip=kja_blaster02_native::exact_clip(gob,name);
            if(!model||!root||!clip)return Submit::unavailable;
            const float length=at<float>(clip,0x50);
            if(!std::isfinite(length)||length<=.01f||length>60.f)return Submit::unavailable;
            const auto entry=at<uintptr_t>(at<uintptr_t>(gob),0x18);
            if(entry!=0x4e3270)return Submit::fault;
            if(!duration)duration=uint32_t(length*1000.f);
            const float speed=length/(float(duration)*.001f);
            strncpy_s(lease.name,name,32);
            memcpy(lease.model,reinterpret_cast<const void*>(model+8),32);
            lease.model[32]=0;
            reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,float,unsigned,float)>(entry)
                (gob,name,speed,0x4b,.001f);
            if(!ready()){lease={};return Submit::deferred;}
            lease.until=now+duration;lease.active=true;
            if(kja_dlgpose13s::enabled){
                kja_blaster02_native::NativeRuns op;
                lease.active=lease.owned.capture(op,gob,model,root,clip,name,0x4b);
            }else lease.active=owned_run(gob,lease)!=0;
            if(lease.active)return Submit::submitted;
            lease={};
            return Submit::deferred;
        }__except(EXCEPTION_EXECUTE_HANDLER){return Submit::fault;}
    }
};
struct Arms {
    Clip lease{};
    Fault fault=Fault::none;
    bool arms_failed=false,gate_on=false,firing=false,confirmed=false,holding=false,unavailable=false;
    uint32_t arms_shot=0,arms_seen=0,clip_serial=0;unsigned hand=0;
    uint64_t arms_enter=0,start=0,last=0,held_at=0,retry_at=0;float weight=0;
    uint32_t fade_ms=150,fire_ms=220;int fam=1;
    template<class N> void set_family(N& n,int f){if(f==fam)return;release(n);fam=f;hand=0;unavailable=false;}
    uint64_t log_at[6]{};unsigned log_count=0,log_next=0;
    bool log_on=false,log_firing=false,log_weight=false;unsigned log_hand=0;bool have_log=false;
    // Rule R: no native access, even to the lease's former Gob. Keep the fault latch until slot.clear/new grant.
    void forget(){lease={};gate_on=firing=confirmed=holding=unavailable=false;weight=0;arms_seen=arms_shot;last=retry_at=0;}
    void shot(unsigned chosen){hand=chosen&1u;++arms_shot;}
    void fail(Fault why){fault=why;arms_failed=true;forget();}
    template<class N> void release(N& n){
        if(lease.active && n.stop(lease)==Retire::fault){fail(Fault::release);return;}
        forget();
    }
    template<class N> bool play(N& n,bool fire,uint64_t now){
        const char* clip=kja_retail_blaster::clip(fam,fire);
        const auto result=n.play(lease,clip,fire?fire_ms:0,now);
        if(result==Submit::fault){fail(Fault::submit);return false;}
        if(result==Submit::release_fault){fail(Fault::release);return false;}
        if(result==Submit::deferred){retry_at=now+80;return false;}
        if(result==Submit::unavailable){unavailable=true;return false;}
        retry_at=0;
        unavailable=false;firing=fire;start=now;confirmed=false;++clip_serial;
        if(fire)arms_seen=arms_shot; // Only acknowledge a successfully submitted FIRE, including entry.
        return true;
    }
    template<class N> void tick(N& n,bool on,bool hold,uint64_t now){
        if(hold){if(!holding){held_at=now;holding=true;}return;} // mask, weight, cursor and run submission frozen
        if(holding){const uint64_t dt=now>=held_at?now-held_at:0;
            arms_enter+=dt;start+=dt;lease.until+=dt;if(retry_at)retry_at+=dt;last=now;holding=false;}
        if(arms_failed)return;
        const float dt=last&&now>=last?float(now-last):0.f;last=now;
        const Sample sample=lease.active?n.sample(lease):Sample::gone;
        if(sample==Sample::fault){fail(Fault::sample);return;}
        confirmed=sample==Sample::confirmed;
        if(sample==Sample::gone || sample==Sample::superseded){
            lease={};weight=0;
            // A replacement can have the same name or address. Never adopt that run.
            if(sample==Sample::superseded){retry_at=now+80;arms_enter=now;arms_seen=arms_shot;}
        }
        if(!on){
            gate_on=false;arms_seen=arms_shot;
            if(lease.active){
                const float next=std::max(0.f,weight-dt/float(fade_ms?fade_ms:1));
                // Retire the run before publishing zero; no renewal after FOLLOW/gate loss.
                if(next==0){release(n);last=now;}else weight=next;
            }
            return;
        }
        if(!gate_on){gate_on=true;arms_enter=now;unavailable=false;}
        // A newly submitted run at cursor .001 has not been evaluated. Keep the last confirmed weight.
        if(confirmed)weight=std::clamp(float(now-arms_enter)/float(fade_ms?fade_ms:1),0.f,1.f);
        if(now<retry_at)return;
        const bool fire=arms_shot!=arms_seen;
        if(fire){if(!unavailable)play(n,true,now);}
        else if(!lease.active||now>=lease.until){if(!unavailable)play(n,false,now);}
    }
    kja_pose::BlasterMask mask(bool spine)const{
        kja_pose::BlasterMask m;memset(&m,0,sizeof(m)); // deterministic object bytes, including padding, for HOLD snapshots
        m.weight=weight;m.firing=firing;m.hand=hand;m.clip=clip_serial;m.spine=spine;
        m.both=fam>=kja_retail_blaster::Rifle;m.model_aim=spine;m.spine_split=.5f;
        m.transition=std::clamp(float(last>=start?last-start:0)/float(fade_ms?fade_ms:1),0.f,1.f);return m;
    }
    bool diagnostic(uint64_t now){
        const bool weighted=confirmed&&weight>.01f;
        if(have_log&&log_on==gate_on&&log_firing==firing&&log_weight==weighted&&(!firing||log_hand==hand))return false;
        if(log_count==6&&now>=log_at[log_next]&&now-log_at[log_next]<10000)return false;
        log_at[log_next]=now;log_next=(log_next+1)%6;if(log_count<6)++log_count;
        have_log=true;log_on=gate_on;log_firing=firing;log_hand=hand;log_weight=weighted;return true;
    }
};
} // namespace kja_npc_arms

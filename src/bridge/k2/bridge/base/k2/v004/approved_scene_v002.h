// Detached source, included inside kja_bhabil_classic before WALKSEQ57.
// This header has NO native provider installation and NO INI bypass.

#include "approved_stage_data_v002.h"
namespace approved57 {
struct Identity {
    uint32_t area=0,visit=0,id=0;
    uint64_t incarnation=0; // monotonic native lifetime, NOT pointer identity
    uintptr_t creature=0;
};
inline bool same(const Identity& a,const Identity& b){
    return a.area==b.area&&a.visit==b.visit&&a.id==b.id&&a.incarnation==b.incarnation&&a.creature==b.creature;
}
struct Observation {
    Identity identity{};
    Pose root{};
    double rotation[3]{},scale[3]{};
    bool source_template_slot=false, previsible_start=false, articulated_pose=false;
    bool supported=false, blocked=false, foreign_command=false;
};
struct Plant {
    Identity actor{};uint64_t sequence=0,event=0,contact=0,clip=0,frame=0,time_ms=0;
    int foot=-1,support_face=-1;uint64_t support_room=0;
    double sole[16]{},support[3]{},normal[3]{},gap_min=0,gap_max=0,slip=0;
    bool qualified_new_plant=false,rendered_sole_vertices=false,chain_limits=false;
};
const char* const aliases[4]={"sound/chars/atst/fs_atst_01.wav","sound/chars/atst/fs_atst_02.wav",
    "sound/chars/atst/fs_atst_03.wav","sound/chars/atst/fs_atst_04.wav"};
const char* const payloads[4]={"96a77118689803fc247f799ff0b7d04c54d031bd0acde41669538f446ae95247",
    "4f4ef80335862e99ebe68eb3ce4d42d17c2d61653d46a2cc606e5997d35c5cc8",
    "8dc52c7033f0a0913e32a1dfa6631c7965ec9b4f1aaed20a2f6366ad0e143b76",
    "20be4dc60194dc5ec45c5f245680ce8d78905c4265d64e434f0e698548926b37"};
// Provider must read all 15 atomically in the game thread and reject ambiguous
// repeated tags. Pointer equality alone never supplies an incarnation.
struct Provider {
    bool (*capture)(Observation (&)[15])=nullptr;
    bool (*acquire)(const Identity (&)[15],uint64_t)=nullptr;
    bool (*plan)(const Actor (&)[15],uint64_t,double (&)[15])=nullptr;
    bool (*move)(const Identity&,const Actor&,uint64_t,double)=nullptr;
    bool (*pause)(uint64_t,bool)=nullptr;
    bool (*cancel_owned)(uint64_t)=nullptr;
    bool (*release)(uint64_t,bool)=nullptr;
    bool (*contact_current)(const Identity&,uint64_t)=nullptr;
    bool (*camera_ready)(uint64_t)=nullptr;
    bool (*audio_stop)(uint64_t)=nullptr;
    bool (*alias_registered)(const char*,const char*)=nullptr;
    bool (*next_plant)(uint64_t,Plant&)=nullptr;
    bool (*emit_plant)(const Plant&,const char*,const char*)=nullptr;
    bool (*anonymous_gate)(uint64_t,bool)=nullptr;
};
Provider provider{}; // Missing native seam: never populate from data/config.
enum class Result { refused, running, arrived, interrupted };
Identity identities[15]{};
bool owned=false,walking=false,held=false,paused=false,terminal=false;
uint32_t area=0,visit=~0u;
uint64_t sequence=0,started=0,settled=0,last_tick=0;
int current_cut=-1;
Plant plants[4]{};int plant_count=0;
const char* failure="missing_native_provider";
inline bool providers_ready(){
    return provider.capture&&provider.acquire&&provider.plan&&provider.move&&provider.pause&&
        provider.cancel_owned&&provider.release&&provider.contact_current&&provider.camera_ready&&provider.audio_stop&&
        provider.alias_registered&&provider.next_plant&&provider.emit_plant&&provider.anonymous_gate;
}
inline bool close(double a,double b,double tolerance){return std::isfinite(a)&&std::isfinite(b)&&std::fabs(a-b)<=tolerance;}
inline bool at(const Pose& a,const Pose& b){
    // Float32 world roots near 550 m need ~61 micrometre serialization allowance.
    for(int k=0;k<3;++k)if(!close(a.p[k],b.p[k],.0001))return false;
    return close(std::remainder(a.yaw-b.yaw,360.),0.,.001);
}
inline bool final_transform(const Observation& o,int i){
    if(!at(o.root,actors[i].final))return false;
    for(int k=0;k<3;++k)if(!close(o.rotation[k],actors[i].rotation[k],.000002)||
                            !close(o.scale[k],actors[i].scale[k],.000002))return false;
    return true;
}
inline bool valid(const Observation& o,int i){
    return same(o.identity,identities[i])&&o.source_template_slot&&o.articulated_pose&&
        o.supported&&!o.blocked&&!o.foreign_command;
}
inline bool read(Observation (&o)[15]){
    if(!providers_ready()||!provider.capture(o))return false;
    for(int i=0;i<15;++i)if(!valid(o[i],i))return false;
    return true;
}
inline bool stop(const char* why){
    failure=why;current_cut=-1;walking=held=paused=false;terminal=true;
    if(!owned)return true;
    // Cancellation provider revalidates every token/incarnation before touching
    // anything. No ClearAllActions, SetFacing, jump, root or pose restoration.
    const bool audio=provider.audio_stop&&provider.audio_stop(sequence);
    const bool cancel=provider.cancel_owned&&provider.cancel_owned(sequence);
    const bool markers=provider.anonymous_gate&&provider.anonymous_gate(sequence,false);
    if(!audio||!cancel||!markers){failure="owned_cleanup_unacknowledged";return false;}
    return true;
}
inline bool release(bool attack){
    if(!owned)return false;
    if(!stop("release"))return false;
    if(!provider.release||!provider.release(sequence,attack)){failure="handback_unacknowledged";return false;}
    owned=false;return true;
}
inline bool admit(uint32_t a,uint32_t v,uint64_t token){
    if(owned)return a==area&&v==visit&&!terminal;
    if(terminal&&a==area&&v==visit)return false;
    if(!providers_ready()){failure="missing_native_placement_identity_command_contact_audio_provider";return false;}
    Observation o[15]{};
    if(!provider.capture(o)){failure="capture_unqualified";return false;}
    for(int i=0;i<15;++i){
        const auto& id=o[i].identity;
        if(id.area!=a||id.visit!=v||!id.id||!id.incarnation||!id.creature||
           !o[i].source_template_slot||!o[i].previsible_start||!o[i].articulated_pose||
           !o[i].supported||o[i].blocked||o[i].foreign_command||!at(o[i].root,actors[i].start)){
            failure="start_or_spawn_identity_unqualified";return false;
        }
        for(int j=0;j<i;++j)if(id.id==o[j].identity.id||id.creature==o[j].identity.creature){failure="duplicate_live_actor";return false;}
    }
    for(int i=0;i<15;++i)identities[i]=o[i].identity;
    area=a;visit=v;sequence=token;
    if(!token||!provider.acquire(identities,sequence)){failure="acquire_refused";return false;}
    owned=true;walking=held=paused=terminal=false;current_cut=-1;last_tick=settled=0;plant_count=0;
    return true;
}
inline Result begin(uint64_t now){
    if(!owned||terminal)return Result::refused;
    Observation o[15]{};double launch[15]{};
    if(!read(o)||!provider.plan(actors,sequence,launch)){stop("route_clearance_or_timing_unqualified");return Result::interrupted;}
    for(int i=0;i<15;++i)if(!at(o[i].root,actors[i].start)){stop("prestart_drift");return Result::interrupted;}
    for(int i=0;i<4;++i)if(!provider.alias_registered(aliases[i],payloads[i])){stop("alias_unregistered");return Result::interrupted;}
    if(!provider.anonymous_gate(sequence,true)){stop("anonymous_gate_unqualified");return Result::interrupted;}
    //  Plan returns native scene-clock start delays based on measured supported
    //  gait/speed. All five target one arrival time; static rows never dispatch.
    for(int i=0;i<15;++i)if(actors[i].moving){
        if(!std::isfinite(launch[i])||launch[i]<0.||launch[i]>25.||
           !provider.move(identities[i],actors[i],sequence,launch[i])){
            stop("partial_dispatch");return Result::interrupted;
        }
    }
    started=last_tick=now;walking=true;return Result::running;
}
inline bool plant(const Plant& e,uint64_t now){
    if(!owned||!walking||paused||terminal||e.sequence!=sequence||e.time_ms!=now||
       !e.event||!e.contact||!e.clip||e.foot<0||e.foot>1||e.support_face<0||!e.support_room||
       !e.qualified_new_plant||!e.rendered_sole_vertices||!e.chain_limits)return false;
    int wi=-1;for(int i=0;i<15;++i)if(!strcmp(actors[i].tag,"kja_acpt_walker"))wi=i;
    if(wi<0||!same(e.actor,identities[wi])||!provider.contact_current(e.actor,sequence))return false;
    for(double x:e.sole)if(!std::isfinite(x))return false;
    for(double x:e.support)if(!std::isfinite(x))return false;
    double n=0;for(double x:e.normal){if(!std::isfinite(x))return false;n+=x*x;}
    if(!close(n,1.,.00001)||!std::isfinite(e.gap_min)||!std::isfinite(e.gap_max)||!std::isfinite(e.slip)||
       e.gap_min<-.02||e.gap_max>.02||e.gap_min>e.gap_max||e.slip<0||e.slip>.03)return false;
    for(int i=0;i<plant_count;++i){
        const auto& old=plants[i];
        if(old.event==e.event)return old.contact==e.contact&&old.foot==e.foot&&old.clip==e.clip&&old.frame==e.frame&&old.time_ms==e.time_ms;
        if(old.contact==e.contact&&old.foot==e.foot)return true; // same support plant, no second sound
    }
    if(plant_count>=4)return false;
    const unsigned sample=unsigned(e.event%4);
    if(!provider.alias_registered(aliases[sample],payloads[sample]))return false;
    // Mark before dispatch: an uncertain playback receipt must never cause a retry.
    plants[plant_count++]=e;
    return provider.emit_plant(e,aliases[sample],payloads[sample]);
}
inline Result tick(uint64_t now){
    if(!owned||terminal)return Result::interrupted;
    if(paused)return Result::running;
    if(now<last_tick||now-started>25000){stop("clock_or_timeout");return Result::interrupted;}
    last_tick=now;Observation o[15]{};
    if(!read(o)){stop("blocked_lost_or_foreign_actor");return Result::interrupted;}
    Plant e{};if(provider.next_plant(sequence,e)&&!plant(e,now)){stop("contact_or_audio_refused");return Result::interrupted;}
    bool all=true;
    for(int i=0;i<15;++i){
        if(!actors[i].moving&&!final_transform(o[i],i)){stop("stationary_drift");return Result::interrupted;}
        if(!provider.contact_current(identities[i],sequence)){stop("support_lost");return Result::interrupted;}
        all=all&&final_transform(o[i],i);
    }
    if(!all){settled=0;return Result::running;}
    if(!settled)settled=now;
    if(now-settled<1500)return Result::running;
    if(plant_count<2){stop("plant_coverage_missing");return Result::interrupted;}
    walking=false;held=true;return Result::arrived;
}
inline bool hold_valid(){
    if(!owned||!held||terminal)return false;
    Observation o[15]{};
    if(!read(o)){stop("hold_identity_or_support_lost");return false;}
    for(int i=0;i<15;++i)if(!final_transform(o[i],i)){stop("formation_drift");return false;}
    return true;
}
inline bool cut(int index){
    if(index<0||index>1||!hold_valid()||!provider.camera_ready(sequence)){current_cut=-1;return false;}
    current_cut=index;return true;
}
inline const Camera* camera(){return owned&&held&&!terminal&&current_cut>=0?&cameras[current_cut]:nullptr;}
inline bool pause(bool value){
    if(!owned||terminal||paused==value)return true;
    if(!provider.pause(sequence,value)){stop("pause_unacknowledged");return false;}
    paused=value;return true;
}
inline bool owns(uint32_t id){
    if(!owned)return false;
    for(int i=0;i<15;++i)if(identities[i].id==id)return true;
    return false;
}
} // approved57

// Included in the existing bridge namespace after the FPV05 pass owner.
// No new detour. DISM begins first; this owner restores before DISM ends.
#ifndef KJA_FPV06_SCENE_ADDRESS
#define KJA_FPV06_SCENE_ADDRESS uintptr_t(0xa20020)
#endif
#ifndef KJA_FPV06_NAME_TARGET
#define KJA_FPV06_NAME_TARGET uintptr_t(0x44b350)
#endif
#include "first_person_gates_FPSKIN02_v001.h"
kja_fp1_gate::EventLog fp1_event_log,fpfix_pack_log;
inline bool fp1_enabled(){return kja_fpv03p::level>0;}
// FPANIM02 (Claude 2026-11-07, CCFIX02/FPANIM02): [kja] fp_flourish_body_arms (default 1; 0 = h26e) and fp1_detail_log (default 1).
namespace kja_fpanim02 {
inline bool configured=false,flourish_body_arms=true,detail_log=true;
inline uint32_t entry_epoch=0;inline bool entry_refused=false,entry_recovered=false;inline const char* entry_first="";inline unsigned entry_refusals=0;
inline thread_local const char* gate_detail="-";
inline void entry(uint32_t epoch,bool first_person){if(!first_person||epoch!=entry_epoch){entry_epoch=epoch;entry_refused=entry_recovered=false;entry_first="";entry_refusals=0;}}
}
void fpanim02_configure_once(){
    if(kja_fpanim02::configured)return;kja_fpanim02::configured=true;wchar_t ini[MAX_PATH];path(ini,L"kja_bridge.ini");
    kja_fpanim02::flourish_body_arms=GetPrivateProfileIntW(L"kja",L"fp_flourish_body_arms",1,ini)!=0;
    kja_fpanim02::detail_log=GetPrivateProfileIntW(L"kja",L"fp1_detail_log",1,ini)!=0;
    log("FPANIM02 config fp_flourish_body_arms=%d fp1_detail_log=%d (0/0 = h26e FP1 behaviour)",int(kja_fpanim02::flourish_body_arms),int(kja_fpanim02::detail_log));
}
kja_fp1_tx::Transaction fp1_draw,fp1_shadow;
kja_fp365::MeshPlan fp365_plan;
inline unsigned fp365_options(){
    return unsigned(kja_fpuni::enabled)|(unsigned(kja_fpfix01::enabled)<<1)|
        (unsigned(kja_fpv03p::level)<<2);
}
bool fp1_draw_partial=false,fp1_shadow_partial=false;
unsigned fp1_draws=0,fp1_shadows=0,fp1_refusals=0,fp1_faults=0,fp1_abandons=0;
struct Fp1Reader {
    bool warming=false,restoring=false;uintptr_t required_gob=0,required_module=0;
    kja_fp1_gate::Stage stage=kja_fp1_gate::Stage::resolve_walk;
    bool resolved=false,layout_ok=false,handles_ok=false;
    const char* pack_reason="-";int pack_node=-1;
    const kja_fp1::Body* universal_body(const kja_fp1_native::Context& c,const char* model)noexcept{
        return kja_fpuni_native::select(c.owner.gob,c.module_generation,c.owner.area,model);
    }
    bool read(uintptr_t a,void* out,size_t n)noexcept{
        __try{if(a<0x10000||a+n<a)return false;memcpy(out,reinterpret_cast<const void*>(a),n);return true;}
        __except(EXCEPTION_EXECUTE_HANDLER){++fp1_faults;return false;}
    }
    bool name(uintptr_t node,char* out,size_t cap)noexcept{
        if(reinterpret_cast<uintptr_t>(fpv01_name)!=KJA_FPV06_NAME_TARGET)return false;
        __try{const char* raw=fpv01_name(node);if(!raw)return false;
            for(size_t i=0;i<cap;++i){out[i]=raw[i];if(!out[i])return i!=0;}return false;}
        __except(EXCEPTION_EXECUTE_HANDLER){++fp1_faults;return false;}
    }
    bool same_name(uintptr_t node,const char* expected,unsigned bytes)noexcept{
        if(reinterpret_cast<uintptr_t>(fpv01_name)!=KJA_FPV06_NAME_TARGET)return false;
        __try{const char* live=fpv01_name(node);return live&&!memcmp(live,expected,bytes);}
        __except(EXCEPTION_EXECUTE_HANDLER){++fp1_faults;return false;}
    }
    bool context(kja_fp1_native::Context& c)noexcept{
        c={};if(!initialized||failed||!native_enabled||GetCurrentThreadId()!=game_thread)return false;
        __try{kja_fpv03::Identity current{};if(!(warming?fp365_identity(current,gob_o1,gob_o2):fpv03_identity(current)))return false;
            if((required_gob&&current.gob!=required_gob)||(required_module&&current.module!=required_module))return false;
            const auto scene=*reinterpret_cast<uintptr_t*>(current.gob+0x94);
            // h26e (Claude, Nov 6; CCFIX02/FPANIM01 v003 finding): the area term compared the CLIENT creature +0x90 dword (CSWCObject
            // fade-state bytes, 0x0101) with the SERVER area id (1), so FP1 never claimed a draw pass on any body. Use the server
            // player creature area (kja_int03::native, the read TARGET02/INT03 use).
            if(!scene||scene!=*reinterpret_cast<uintptr_t*>(KJA_FPV06_SCENE_ADDRESS))return false;
            {kja_int03::Native server{};if(!kja_int03::native(server)||(server.area&0x7fffffffu)!=(current.area&0x7fffffffu))return false;}
            c.owner={current.module,current.gob,current.model,current.root,current.actor,current.area,
                pose_stream.packet.ownership_epoch,pose_stream.packet.entity_generation};
            c.creature=current.creature;c.scene=scene;c.module_generation=module_rt.epoch;
            c.cache_generation=pose_stream.cache_builds;c.equipment_revision=current.equipment;
            c.paused=fpv03_paused();return true;
        }__except(EXCEPTION_EXECUTE_HANDLER){++fp1_faults;return false;}
    }
    bool qualified(const kja_fp1_native::Context& c,const kja_fp1_tx::Snapshot& s,
                   const kja_fp1_native::Body& b)noexcept{
        // Exact Pack record and every measured transform are required. A fallback/family map never qualifies.
        // Restoring needs current identity/topology, not continued pose ownership or enable=true.
        try{return qualified_cpp(c,s,b);}catch(...){stage=kja_fp1_gate::Stage::pose_fault;++fp1_faults;return false;}
    }
    bool qualified_cpp(const kja_fp1_native::Context& c,const kja_fp1_tx::Snapshot& s,
                       const kja_fp1_native::Body& b){
        resolved=true;layout_ok=handles_ok=false;stage=kja_fp1_gate::Stage::pack;
        static const kja_fp1::Body* verified_body=nullptr;
        static const kja_pose::Map* verified_map=nullptr;
        static uint64_t verified_generation=0;
        if(kja_fpuni_native::derived_body(&b)){
            if(!restoring&&(!kja_appear::active()||!pose_stream.cache.map||!kja_fpuni_native::pose_matches(pose_stream.cache.map,b))){
                pack_reason="derived_pose_map_missing_or_different";return false;
            }
        }else{
        // BLASTER13J: these exact compiled bodies also work when the optional
        // Pack is absent, as their former FPUNI-derived route already did.
        if(!kja_appear::active()||(!kja_appear::pack.ready&&kja_blaster13j::find(b.model)!=&b)){pack_reason="no_record";return false;}
        if(verified_body!=&b||verified_generation!=kja_appear::pack.generation||!kja_appear::pack.ready){
        const auto* record=kja_appear::pack.find(b.model);
        const kja_pose::Map* exact=record?&record->map:nullptr;
        // BLASTER13J: only the two measured legacy rows may use their exact
        // compiled map, already selected by APPEAR01 before its Pack.
        // No family/fallback map or guessed donor is admitted.
        if(!record&&kja_blaster13j::find(b.model)==&b){
            if(kja_fp1::ieq(b.model,kja_pose::pmbom_map.name))exact=&kja_pose::pmbom_map;
            else if(kja_fp1::ieq(b.model,kja_pose::pmbem_map.name))exact=&kja_pose::pmbem_map;
        }
        if(!record&&exact&&kja_blaster13j::trace){static const kja_fp1::Body* seen=nullptr;
            if(seen!=&b){seen=&b;log("BLASTER13J exact_body model=%s nodes=%u pose_map=compiled skin=live_body",b.model,b.count);}}
        if(!exact){pack_reason="no_record";return false;}
        if(record&&record->signature!=b.signature){pack_reason="signature";return false;}
        if(exact->count!=int(b.count)){pack_reason="count";return false;}
        for(unsigned i=0;i<b.count;++i){const auto& e=exact->entries[i];const auto& n=b.nodes[i];pack_node=int(i);
            if(e.parent!=n.parent){pack_reason="parent";return false;}
            if(!kja_fpv06::ieq(e.name,n.name)){pack_reason="name";return false;}
            for(unsigned k=0;k<9;++k)if(std::abs(e.rest.r[k]-n.rest[k])>2e-5){pack_reason="rest";return false;}
            if(std::abs(e.rest.p.x-n.rest[9])>2e-5||std::abs(e.rest.p.y-n.rest[10])>2e-5||std::abs(e.rest.p.z-n.rest[11])>2e-5){pack_reason="rest";return false;}
        }
        verified_body=&b;verified_map=exact;verified_generation=kja_appear::pack.generation;
        }
        pack_node=-1;
        } // FPUNI: table still requires the exact FPFIX Pack
        if(restoring)return true;
        stage=kja_fp1_gate::Stage::module_epoch;
        if(!module_rt.enabled||!module_rt.epoch||module_rt.need_epoch||!fpv01_boundary())return false;
        if(c.paused){kja_fpv03::Identity now{};const bool ok=fpv03_identity(now)&&fpv03_pause.identity.same(now)&&now.gob==c.owner.gob;
            stage=ok?kja_fp1_gate::Stage::admitted:kja_fp1_gate::Stage::pause;return ok;}
        const auto& cache=pose_stream.cache;
        const auto right=polled_equipment.right.weapon_class;
        // FPANIM02: a confirmed native body flourish also owns the arms for a ranged loadout (h26e: !ranged only -> blaster flourish invisible in FP).
        const bool body_family=(!kja_fp4::ranged(right)||kja_fpanim02::flourish_body_arms)&&(polled_equipment.flags&KJA_EQUIP_VALID);
        const bool native_flourish=flourish_direct.active&&flourish_direct.player==polled_equipment.player_id&&
            flourish_direct.revision==polled_equipment.revision&&
            (flourish.phase==kja_flourish::blend_in||flourish.phase==kja_flourish::hold||flourish.phase==kja_flourish::blend_out)&&
            kja_flourish::sample_run(flourish_direct,c.owner.gob)&&flourish_direct.motion.moving;
        const bool ready=kja_fp10::body_pose_ready(pose_stream.ready,body_family,native_flourish,pose_stream.lease.owned);
        stage=kja_fp1_gate::pose(true,ready,pose_stream.lease.owned,pose_stream.faulted,true,true);
        if(stage!=kja_fp1_gate::Stage::admitted)return false;
        layout_ok=kja_fpuni_native::derived_body(&b)?kja_fpuni_native::pose_matches(cache.map,b):(verified_body==&b&&verified_map&&cache.map==verified_map)||kja_fp1::same_layout(cache.map,b);
        const bool identity=cache.gob==c.owner.gob&&cache.model==c.owner.model&&cache.root==c.owner.root&&cache.generation==c.owner.generation;
        stage=kja_fp1_gate::pose(true,true,true,false,layout_ok,identity);
        if(stage!=kja_fp1_gate::Stage::admitted)return false;
        // The fresh full graph/rest walk above plus every cache handle below is
        // stronger than calling cache.identity() again (which repeats hashing/allocation per leaf).
        for(unsigned i=0;i<s.count;++i){const auto& h=cache.h[i];const auto& p=s.nodes[i].part;
            if(h.part!=p.address||h.node!=p.node||h.parent!=p.parent||h.children!=p.children||h.count!=p.count){stage=kja_fp1_gate::Stage::cache_handles;return false;}}
        handles_ok=true;return true;
    }
    bool byte_if(uintptr_t address,uint8_t expected,uint8_t desired)noexcept{
        __try{auto& value=*reinterpret_cast<volatile uint8_t*>(address);
            if(value!=expected)return false;value=desired;return true;}
        __except(EXCEPTION_EXECUTE_HANDLER){++fp1_faults;return false;}
    }
};
#ifndef KJA_FPV06_ABI_PROBE
bool fp1_native_abi(){
    Fp1Reader reader;unsigned char got[8]{};
    const uintptr_t sites[]={0x44b350,0x458940,0x4558a0};
    const unsigned char wanted[][8]={{0x55,0x8b,0xec,0x83,0xec,0x18,0x89,0x4d},
        {0x55,0x8b,0xec,0x51,0x89,0x4d,0xfc,0x8b},{0x55,0x8b,0xec,0x51,0x89,0x4d,0xfc,0x33}};
    if(reinterpret_cast<uintptr_t>(fpv01_name)!=sites[0])return false;
    for(unsigned i=0;i<3;++i)if(!reader.read(sites[i],got,8)||memcmp(got,wanted[i],8))return false;
    return true;
}
#define KJA_FPV06_ABI_PROBE() fp1_native_abi()
#endif
// Third person prewarms only compiled rows. No generic skin-buffer capture.
struct Fp365WarmReader : Fp1Reader {
    const kja_fp1::Body* universal_body(const kja_fp1_native::Context& c,const char* name) noexcept {
        const auto* body=kja_fpfix_bodies::find(name);
        if(!body||!kja_fpuni::enabled)return body;
        try {kja_appear::Tree tree;
            return kja_appear::snapshot(c.owner.gob,tree)&&kja_fpuni_native::table_matches(tree,body)?body:nullptr;
        } catch(...){return nullptr;}
    }
};
bool fp365_attempted=false;
void fp365_warm_table(uintptr_t mod){
    const auto& cache=pose_stream.cache;
    if(fpv01_render||fp1_draw.active()||fp1_shadow.active()||!fp1_enabled()||!pose_stream.ready||
       !cache.appear_exact||!cache.map||!cache.gob||!kja_fpsuper::body_class_w(cache.name)||
       !native_enabled||!module_rt.enabled||module_rt.need_epoch||GetCurrentThreadId()!=game_thread)return;
    static uintptr_t last_mod=0,last_gob=0,last_root=0,last_model=0;
    static uint64_t epoch=0,build=0,pack=0;static uint32_t revision=0,actor=0;
    if(fp365_attempted&&last_mod==mod&&last_gob==cache.gob&&last_root==cache.root&&last_model==cache.model&&
       epoch==module_rt.epoch&&build==pose_stream.cache_builds&&pack==kja_appear::pack.generation&&
       revision==polled_equipment.revision&&actor==polled_equipment.player_id)return;
    last_mod=mod;last_gob=cache.gob;last_root=cache.root;last_model=cache.model;epoch=module_rt.epoch;
    build=pose_stream.cache_builds;pack=kja_appear::pack.generation;revision=polled_equipment.revision;
    actor=polled_equipment.player_id;fp365_attempted=true;
    if(strcmp(measured_exe_sha,EXPECTED_SHA)||!KJA_FPV06_ABI_PROBE()||!kja_fpv02::available())return;
    Fp365WarmReader reader;reader.required_module=mod;reader.required_gob=cache.gob;
    reader.warming=reader.restoring=true;kja_fp1_native::IO<Fp365WarmReader> io{reader};
    kja_fp1_tx::Snapshot s{};
    fp327::timed(fp327::rig_warm,[&]{
        if(io.resolve(s)&&s.owner.root==cache.root&&s.owner.model==cache.model)
            fp365_plan.bind(io,s,reinterpret_cast<uintptr_t>(cache.map),fp365_options(),pack);
    });
}
void fp365_prewarm(uintptr_t mod){
    __try{fp365_warm_table(mod);}__except(EXCEPTION_EXECUTE_HANDLER){fp365_plan.bound=false;++fp1_faults;}
}
// Read-only ownership proof: exact fresh live walk, Pack, cache/pose and identity.
// A mere body prefix or static table hit cannot suppress the recipe presenter.
bool fpfix01_body_owner(uintptr_t gob,const char* model){
    const bool candidate=kja_fpfix01::body_candidate(model)||(kja_fpuni::enabled&&model&&
        _strnicmp(model,"kja_w2",6)!=0&&kja_fp4::ranged(polled_equipment.right.weapon_class));
    if(!candidate||!gob||GetCurrentThreadId()!=game_thread||
       !fp1_enabled()||!kja_fpv02::available()||!KJA_FPV06_ABI_PROBE()||strcmp(measured_exe_sha,EXPECTED_SHA)||!native_enabled)return false;
    static Fp356FailedBody failure;
    const auto key=fp356_body_key();if(failure.blocks(key))return false;
    Fp1Reader reader;reader.required_gob=gob;kja_fp1_native::IO<Fp1Reader> io{reader};
    kja_fp1_tx::Snapshot s{};const bool admitted=io.resolve(s)&&s.owner.gob==gob&&kja_fp1::ieq(s.model,model)&&
        (kja_fpfix01::body_candidate(model)||kja_fpuni_native::derived_body(s.selected_body));
    if(admitted)failure.reason=nullptr;
    else failure.refuse(key,kja_fp1_gate::name(reader.stage));
    return admitted;
}
void fp1_invalidate(Fp1Reader& reader){kja_fp1_native::Context now{};if(!reader.context(now))return;
    for(auto* tx:{&fp1_draw,&fp1_shadow})if(tx->abandon_changed(now.owner,now.creature,now.scene,
        now.module_generation,now.cache_generation,now.equipment_revision))++fp1_abandons;
}
void fp1_release(){if(!fp1_draw.active()&&!fp1_shadow.active())return;Fp1Reader reader;reader.restoring=true;fp1_invalidate(reader);
    kja_fp1_native::IO<Fp1Reader> io{reader};fp1_draw.release(io);fp1_shadow.release(io);}
void fp1_note(Fp1Reader& reader,const kja_fp1_tx::Snapshot& s,bool shadow){
    if(shadow||GetCurrentThreadId()!=game_thread)return;
    const bool first=fp1_event_log.emit(module_rt.epoch);
    const bool pack_first=kja_fpfix01::enabled&&reader.stage==kja_fp1_gate::Stage::pack&&fpfix_pack_log.emit(module_rt.epoch);
    if(!first&&!pack_first)return;
    uint16_t row=0xffff;uintptr_t descriptor=0;
    if(s.creature&&reader.read(s.creature+0x224,&descriptor,sizeof(descriptor))&&descriptor)
        reader.read(descriptor+0x18,&row,sizeof(row));
    // FPANIM02: + gate= (failing pass gate; "-" for the other stages). Existing greps on the prefix still match.
    if(kja_fpfix01::enabled)log("FP1 stage=%s row=%u model=%s verdict=%s resolve_walk=%d pose_stream.ready=%d lease.owned=%d same_layout=%d cache_handles=%d module_rt.need_epoch=%d gate=%s pack=%s node=%d",
        kja_fp1_gate::name(reader.stage),unsigned(row),s.model[0]?s.model:"<unresolved>",
        reader.stage==kja_fp1_gate::Stage::admitted?"admitted":"refused",int(reader.resolved),int(pose_stream.ready),
        int(pose_stream.lease.owned),int(reader.layout_ok),int(reader.handles_ok),int(module_rt.need_epoch),
        kja_fpanim02::detail_log?kja_fpanim02::gate_detail:"-",reader.pack_reason,reader.pack_node);
    else log("FP1 stage=%s row=%u model=%s verdict=%s resolve_walk=%d pose_stream.ready=%d lease.owned=%d same_layout=%d cache_handles=%d module_rt.need_epoch=%d gate=%s",
        kja_fp1_gate::name(reader.stage),unsigned(row),s.model[0]?s.model:"<unresolved>",
        reader.stage==kja_fp1_gate::Stage::admitted?"admitted":"refused",int(reader.resolved),int(pose_stream.ready),
        int(pose_stream.lease.owned),int(reader.layout_ok),int(reader.handles_ok),int(module_rt.need_epoch),
        kja_fpanim02::detail_log?kja_fpanim02::gate_detail:"-");
}
// FPANIM02: refusal bookkeeping of the draw pass for the "FP1 recovered" line (one per FP entry).
void fpanim02_refused(bool shadow,const char* stage){if(shadow||GetCurrentThreadId()!=game_thread)return;
    if(!kja_fpanim02::entry_refused){kja_fpanim02::entry_refused=true;kja_fpanim02::entry_first=stage;}++kja_fpanim02::entry_refusals;}
void fpanim02_claimed(bool shadow,const char* model){if(shadow||GetCurrentThreadId()!=game_thread||!kja_fpanim02::detail_log)return;
    if(kja_fpanim02::entry_refused&&!kja_fpanim02::entry_recovered){kja_fpanim02::entry_recovered=true;
        log("FP1 recovered stage=admitted model=%s after_refusals=%u first_refusal=%s (FPANIM02: claimed later in the same FP entry)",
            model&&model[0]?model:"<unresolved>",kja_fpanim02::entry_refusals,kja_fpanim02::entry_first);}}
bool fp1_pass_begin(uintptr_t gob,uintptr_t bp,bool shadow){
    if((!fpv01_render||gob!=fpv01_body)&&!fp1_draw.active()&&!fp1_shadow.active())return false;
    if(GetCurrentThreadId()==game_thread){const bool first=fpv01_boundary();
        fp1_event_log.observe(module_rt.epoch,first);fpfix_pack_log.observe(module_rt.epoch,first);fpanim02_configure_once();
        kja_fpanim02::entry(module_rt.epoch,first);kja_fpanim02::gate_detail="-";}
    if(!fp1_enabled()&&!fp1_draw.active()&&!fp1_shadow.active())return false;
    Fp1Reader reader;
    if (fp1_draw.active() || fp1_shadow.active()) fp1_invalidate(reader);
    // Existing transactions exclusively own their exact pass, including a pending rollback.
    auto& tx=shadow?fp1_shadow:fp1_draw;
    auto& partial=shadow?fp1_shadow_partial:fp1_draw_partial;
    if(tx.active())return !partial;
    partial=false;
    if(gob!=fpv01_body||!fpv01_render)return false;
    if(!fp1_enabled()||!fpv02_deferred||!kja_fpv02::available()||
       fpv02_draw.active()||fpv02_shadow.active()||GetCurrentThreadId()!=game_thread||
       strcmp(measured_exe_sha,EXPECTED_SHA)||!KJA_FPV06_ABI_PROBE()){
        reader.stage=kja_fp1_gate::Stage::pass_gates;
        kja_fpanim02::gate_detail=!fp1_enabled()?"fp1_off":!fpv02_deferred?"fpv02_deferred":!kja_fpv02::available()?"fpv02_hooks":
            fpv02_draw.active()?"legacy_draw_active":fpv02_shadow.active()?"legacy_shadow_active":GetCurrentThreadId()!=game_thread?"thread":
            strcmp(measured_exe_sha,EXPECTED_SHA)?"exe_sha":"abi_probe";
        fpanim02_refused(shadow,"pass_gates");fp1_note(reader,{},shadow);return false;}
    const bool full_body=kja_fpall::select(kja_fpall::full_body_enabled&&!kja_fpall::blade_arms_only_enabled,fpv01_boundary(),
        (polled_equipment.flags&KJA_EQUIP_VALID)!=0,polled_equipment.right.weapon_class,
        polled_equipment.left.weapon_class,fpweap02_live()||fpvm01_exclusive());
    reader.required_gob=gob;reader.required_module=fpv01_module;
    kja_fp1_native::IO<Fp1Reader> io{reader};kja_fp1_tx::Snapshot snapshot{};
    reader.stage=kja_fp1_gate::Stage::resolve_walk;
    const auto map=reinterpret_cast<uintptr_t>(pose_stream.cache.map);
    const auto options=fp365_options();
    bool planned=!shadow&&fp365_plan.refresh(io,snapshot,map,options,kja_appear::pack.generation);
    if(!planned&&!shadow)fp365_plan.bound=false;
    if((!planned&&!io.resolve(snapshot))||snapshot.owner.gob!=gob||snapshot.owner.module!=fpv01_module){
        if(reader.stage==kja_fp1_gate::Stage::admitted)reader.stage=kja_fp1_gate::Stage::resolve_walk;
        fp356_arm_refusal=kja_fp1_gate::name(reader.stage);++fp1_refusals;fpanim02_refused(shadow,fp356_arm_refusal);fp1_note(reader,snapshot,shadow);return false;}
    reader.resolved=true;
    uintptr_t root_arg=0;if(shadow&&(!reader.read(bp+8,&root_arg,4)||root_arg!=snapshot.owner.root))return true;
    kja_fp1_tx::Gates gates{};
    gates.enabled=fp1_enabled();gates.first_person=fpv01_render&&fpv02_deferred&&gob==fpv01_body;
    gates.exact_exe=native_enabled&&!strcmp(measured_exe_sha,EXPECTED_SHA);
    gates.game_thread=GetCurrentThreadId()==game_thread;gates.pose_qualified=snapshot.eye_same_generation;
    gates.both_pass_hooks=kja_fpv02::pass_available(shadow);
    // This call is only inside the existing DISM begin/end bracket; legacy FPV02
    // cannot acquire while claimed. Draw-leaf and shadow-root masks are disjoint.
    gates.exclusive_visibility_writer=!fpv02_draw.active()&&!fpv02_shadow.active();
    // FPALL: use only the existing qualified body transaction. No private
    // saber/melee arm scene, root transform, new pose owner or camera write.
    // SABERFP01: retain the qualified arm leaves; hide torso, shoulders, neck, back and legs.

    if(!planned&&!shadow&&reader.handles_ok)
        planned=fp365_plan.bind(io,snapshot,map,options,kja_appear::pack.generation);
    const auto result=planned?tx.begin_draw(gates,bp,snapshot,fp365_plan,io,full_body):
        tx.begin(gates,shadow?kja_fpv02::Pass::shadow:kja_fpv02::Pass::draw,bp,io,full_body);
    if(result==kja_fp1_tx::Begin::active){
        reader.stage=kja_fp1_gate::Stage::admitted;fp1_note(reader,snapshot,shadow);fpanim02_claimed(shadow,snapshot.model);
        if(shadow)++fp1_shadows;else{++fp1_draws;KJA_FPWEAP02_ARMS_SEEN(true);
            KJA_FPV05_GL_TYPE gl;fpv05_cull.begin(bp,!tx.full_body()&&tx.pending_count()!=0,kja_fpv05::config.two_sided,gl);
            static uintptr_t logged_model=0;static int logged_mode=-1;
            if(logged_model!=snapshot.owner.model||logged_mode!=int(tx.full_body())){
                logged_model=snapshot.owner.model;logged_mode=int(tx.full_body());
                log("FPALL body full=%d model=%s right=%u left=%u camera=JA_CAM01 head=masked neck=masked native_review=pending",
                    int(tx.full_body()),snapshot.model,polled_equipment.right.weapon_class,polled_equipment.left.weapon_class);
            }}
        return true;
    }
    if(reader.stage==kja_fp1_gate::Stage::admitted)reader.stage=gates.allowed()?kja_fp1_gate::Stage::transaction:kja_fp1_gate::Stage::pass_gates;
    if(reader.stage==kja_fp1_gate::Stage::transaction)kja_fpanim02::gate_detail="transaction";
    fp356_arm_refusal=kja_fp1_gate::name(reader.stage);
    ++fp1_refusals;partial=tx.active();fpanim02_refused(shadow,kja_fp1_gate::name(reader.stage));fp1_note(reader,snapshot,shadow);
    // Pending writes retain their original restore owner. Refusal leaves the native body visible.
    return false;
}
void fp1_pass_end(uintptr_t bp,bool shadow){if(!fp1_draw.active()&&!fp1_shadow.active())return;Fp1Reader reader;reader.restoring=true;
    kja_fp1_native::IO<Fp1Reader> io{reader};
    if(!shadow&&fp1_draw.owns_draw(bp)&&fp365_plan.bound){
        kja_fp1_tx::Snapshot current{};
        if(fp365_plan.refresh(io,current,reinterpret_cast<uintptr_t>(pose_stream.cache.map),fp365_options(),kja_appear::pack.generation)&&
           fp1_draw.end_draw(bp,current,io))return;
    }
    fp1_invalidate(reader);
    (shadow?fp1_shadow:fp1_draw).end(shadow?kja_fpv02::Pass::shadow:kja_fpv02::Pass::draw,bp,io);
}
void fp1_status(){log("FP1 requested=%d models=%u hooks=%x draw=%u shadow=%u refusals=%u faults=%u abandoned=%u pending=%u/%u native_capture=unverified",
    int(fp1_enabled()),kja_fp1::body_count,kja_fpv02::hook_seen,fp1_draws,fp1_shadows,fp1_refusals,fp1_faults,fp1_abandons,
    fp1_draw.pending_count(),fp1_shadow.pending_count());}

bool fp356_pending_body_pass(){return fp1_draw.active()||fp1_shadow.active()||fpv06_draw.active()||
    fpv06_shadow.active()||fpv02_draw.active()||fpv02_shadow.active();}
bool fp1_dispatch_begin(uintptr_t gob,uintptr_t bp,bool shadow){
    if(fp1_pass_begin(gob,bp,shadow))return true;
    return fpv06_pass_begin(gob,bp,shadow);
}
void fp1_dispatch_end(uintptr_t bp,bool shadow){fp1_pass_end(bp,shadow);fpv06_pass_end(bp,shadow);}
void fp1_dispatch_release(){
    if(GetCurrentThreadId()==game_thread){const bool first=fpv01_boundary();
        fp1_event_log.observe(module_rt.epoch,first);fpfix_pack_log.observe(module_rt.epoch,first);
        static bool was_first=false;if(was_first&&!first){fp365_plan.bound=false;fp365_attempted=false;}
        kja_fpanim02::entry(module_rt.epoch,first);was_first=first;}
    fp1_release();fpv06_release();}

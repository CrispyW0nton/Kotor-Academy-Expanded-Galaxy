// Included in the existing bridge namespace after the FPV05 pass owner.
// No new detour. DISM begins first; this owner restores before DISM ends.
#ifndef KJA_FPV06_SCENE_ADDRESS
#define KJA_FPV06_SCENE_ADDRESS uintptr_t(0xa20020)
#endif
#ifndef KJA_FPV06_NAME_TARGET
#define KJA_FPV06_NAME_TARGET uintptr_t(0x44b350)
#endif
bool fpv06_enabled=false;
kja_fpv06_tx::Transaction fpv06_draw,fpv06_shadow;
bool fpv06_draw_partial=false,fpv06_shadow_partial=false;
unsigned fpv06_draws=0,fpv06_shadows=0,fpv06_refusals=0,fpv06_faults=0,fpv06_abandons=0;
struct Fpv06Reader {
    bool restoring=false;uintptr_t required_gob=0,required_module=0;
    bool read(uintptr_t a,void* out,size_t n)noexcept{
        __try{if(a<0x10000||a+n<a)return false;memcpy(out,reinterpret_cast<const void*>(a),n);return true;}
        __except(EXCEPTION_EXECUTE_HANDLER){++fpv06_faults;return false;}
    }
    bool name(uintptr_t node,char* out,size_t cap)noexcept{
        if(reinterpret_cast<uintptr_t>(fpv01_name)!=KJA_FPV06_NAME_TARGET)return false;
        __try{const char* raw=fpv01_name(node);if(!raw)return false;
            for(size_t i=0;i<cap;++i){out[i]=raw[i];if(!out[i])return i!=0;}return false;}
        __except(EXCEPTION_EXECUTE_HANDLER){++fpv06_faults;return false;}
    }
    bool context(kja_fpv06_native::Context& c)noexcept{
        c={};if(!initialized||failed||!native_enabled||GetCurrentThreadId()!=game_thread)return false;
        __try{kja_fpv03::Identity current{};if(!fpv03_identity(current))return false;
            if((required_gob&&current.gob!=required_gob)||(required_module&&current.module!=required_module))return false;
            const auto scene=*reinterpret_cast<uintptr_t*>(current.gob+0x94);
            // FPANIM02 (Claude 2026-11-07): same defect FP1 had (fixed in h26e): client +0x90 = CSWCObject fade-state bytes (0x0101),
            // never the server area id; compare the server player area (kja_int03::native) instead. FPV06 is off by default.
            if(!scene||scene!=*reinterpret_cast<uintptr_t*>(KJA_FPV06_SCENE_ADDRESS))return false;
            {kja_int03::Native server{};if(!kja_int03::native(server)||(server.area&0x7fffffffu)!=(current.area&0x7fffffffu))return false;}
            c.owner={current.module,current.gob,current.model,current.root,current.actor,current.area,
                pose_stream.packet.ownership_epoch,pose_stream.packet.entity_generation};
            c.creature=current.creature;c.scene=scene;c.module_generation=module_rt.epoch;
            c.cache_generation=pose_stream.cache_builds;c.equipment_revision=current.equipment;
            c.paused=fpv03_paused();return true;
        }__except(EXCEPTION_EXECUTE_HANDLER){++fpv06_faults;return false;}
    }
    bool qualified(const kja_fpv06_native::Context& c,const kja_fpv06_tx::Snapshot& s,
                   const kja_fpv06_native::Body& b)noexcept{
        // Exact Pack record and every measured transform are required. A fallback/family map never qualifies.
        // Restoring needs current identity/topology, not continued pose ownership or enable=true.
        try{return qualified_cpp(c,s,b);}catch(...){++fpv06_faults;return false;}
    }
    bool qualified_cpp(const kja_fpv06_native::Context& c,const kja_fpv06_tx::Snapshot& s,
                       const kja_fpv06_native::Body& b){
        if(!kja_appear::active()||!kja_appear::pack.ready)return false;
        const auto* record=kja_appear::pack.find(b.model);
        if(!record||record->signature!=b.signature||record->map.count!=int(b.count))return false;
        for(unsigned i=0;i<b.count;++i){const auto& e=record->map.entries[i];const auto& n=b.nodes[i];
            if(e.parent!=n.parent||!kja_fpv06::ieq(e.name,i?n.name:b.model))return false;
            for(unsigned k=0;k<9;++k)if(std::abs(e.rest.r[k]-n.rest[k])>2e-5)return false;
            if(std::abs(e.rest.p.x-n.rest[9])>2e-5||std::abs(e.rest.p.y-n.rest[10])>2e-5||std::abs(e.rest.p.z-n.rest[11])>2e-5)return false;
        }
        if(restoring)return true;
        if(!module_rt.enabled||!module_rt.epoch||module_rt.need_epoch||!fpv01_boundary())return false;
        if(c.paused){kja_fpv03::Identity now{};return fpv03_identity(now)&&fpv03_pause.identity.same(now)&&now.gob==c.owner.gob;}
        const auto& cache=pose_stream.cache;
        if(!pose_stream.ready||!pose_stream.lease.owned||pose_stream.faulted||cache.map!=&record->map||
           cache.gob!=c.owner.gob||cache.model!=c.owner.model||cache.root!=c.owner.root||
           cache.generation!=c.owner.generation)return false;
        // The fresh full graph/rest walk above plus every cache handle below is
        // stronger than calling cache.identity() again (which repeats hashing/allocation per leaf).
        for(unsigned i=0;i<s.count;++i){const auto& h=cache.h[i];const auto& p=s.nodes[i].part;
            if(h.part!=p.address||h.node!=p.node||h.parent!=p.parent||h.children!=p.children||h.count!=p.count)return false;}
        return true;
    }
    bool byte_if(uintptr_t address,uint8_t expected,uint8_t desired)noexcept{
        __try{auto& value=*reinterpret_cast<volatile uint8_t*>(address);
            if(value!=expected)return false;value=desired;return true;}
        __except(EXCEPTION_EXECUTE_HANDLER){++fpv06_faults;return false;}
    }
};
#ifndef KJA_FPV06_ABI_PROBE
bool fpv06_native_abi(){
    Fpv06Reader reader;unsigned char got[8]{};
    const uintptr_t sites[]={0x44b350,0x458940,0x4558a0};
    const unsigned char wanted[][8]={{0x55,0x8b,0xec,0x83,0xec,0x18,0x89,0x4d},
        {0x55,0x8b,0xec,0x51,0x89,0x4d,0xfc,0x8b},{0x55,0x8b,0xec,0x51,0x89,0x4d,0xfc,0x33}};
    if(reinterpret_cast<uintptr_t>(fpv01_name)!=sites[0])return false;
    for(unsigned i=0;i<3;++i)if(!reader.read(sites[i],got,8)||memcmp(got,wanted[i],8))return false;
    return true;
}
#define KJA_FPV06_ABI_PROBE() fpv06_native_abi()
#endif
void fpv06_invalidate(Fpv06Reader& reader){kja_fpv06_native::Context now{};if(!reader.context(now))return;
    for(auto* tx:{&fpv06_draw,&fpv06_shadow})if(tx->abandon_changed(now.owner,now.creature,now.scene,
        now.module_generation,now.cache_generation,now.equipment_revision))++fpv06_abandons;
}
void fpv06_release(){if(!fpv06_draw.active()&&!fpv06_shadow.active())return;Fpv06Reader reader;reader.restoring=true;fpv06_invalidate(reader);
    kja_fpv06_native::IO<Fpv06Reader> io{reader};fpv06_draw.release(io);fpv06_shadow.release(io);}
bool fpv06_pass_begin(uintptr_t gob,uintptr_t bp,bool shadow){
    if(!fpv06_enabled&&!fpv06_draw.active()&&!fpv06_shadow.active())return false;
    Fpv06Reader reader;
    if (fpv06_draw.active() || fpv06_shadow.active()) fpv06_invalidate(reader);
    // Existing transactions exclusively own their exact pass, including a pending rollback.
    auto& tx=shadow?fpv06_shadow:fpv06_draw;
    auto& partial=shadow?fpv06_shadow_partial:fpv06_draw_partial;
    if(tx.active())return !partial;
    partial=false;
    if(!fpv06_enabled||!fpv01_render||!fpv02_deferred||!kja_fpv02::available()||gob!=fpv01_body||
       fpv02_draw.active()||fpv02_shadow.active()||GetCurrentThreadId()!=game_thread||
       strcmp(measured_exe_sha,EXPECTED_SHA)||!KJA_FPV06_ABI_PROBE())return false;
    reader.required_gob=gob;reader.required_module=fpv01_module;
    kja_fpv06_native::IO<Fpv06Reader> io{reader};kja_fpv06_tx::Snapshot snapshot{};
    if(!io.resolve(snapshot)||snapshot.owner.gob!=gob||snapshot.owner.module!=fpv01_module||kja_fpv03p::find(snapshot.model)){++fpv06_refusals;return false;}
    uintptr_t root_arg=0;if(shadow&&(!reader.read(bp+8,&root_arg,4)||root_arg!=snapshot.owner.root))return true;
    kja_fpv06_tx::Gates gates{};
    gates.enabled=fpv06_enabled;gates.first_person=fpv01_render&&fpv02_deferred&&gob==fpv01_body;
    gates.exact_exe=native_enabled&&!strcmp(measured_exe_sha,EXPECTED_SHA);
    gates.game_thread=GetCurrentThreadId()==game_thread;gates.pose_qualified=snapshot.eye_same_generation;
    gates.both_pass_hooks=kja_fpv02::pass_available(shadow);
    // This call is only inside the existing DISM begin/end bracket; legacy FPV02
    // cannot acquire while claimed. Draw-leaf and shadow-root masks are disjoint.
    gates.exclusive_visibility_writer=!fpv02_draw.active()&&!fpv02_shadow.active();
    const auto result=tx.begin(gates,shadow?kja_fpv02::Pass::shadow:kja_fpv02::Pass::draw,bp,io);
    if(result==kja_fpv06_tx::Begin::active){
        if(shadow)++fpv06_shadows;else{++fpv06_draws;KJA_FPWEAP02_ARMS_SEEN(true);
            KJA_FPV05_GL_TYPE gl;fpv05_cull.begin(bp,tx.pending_count()!=0,kja_fpv05::config.two_sided,gl);}
        return true;
    }
    ++fpv06_refusals;partial=tx.active();
    // Pending writes retain their original restore owner. Refusal leaves the native body visible.
    return false;
}
void fpv06_pass_end(uintptr_t bp,bool shadow){if(!fpv06_draw.active()&&!fpv06_shadow.active())return;Fpv06Reader reader;reader.restoring=true;fpv06_invalidate(reader);
    kja_fpv06_native::IO<Fpv06Reader> io{reader};
    (shadow?fpv06_shadow:fpv06_draw).end(shadow?kja_fpv02::Pass::shadow:kja_fpv02::Pass::draw,bp,io);
}
void fpv06_status(){log("FPV06 requested=%d models=11 hooks=%x draw=%u shadow=%u refusals=%u faults=%u abandoned=%u pending=%u/%u native_capture=unverified",
    int(fpv06_enabled),kja_fpv02::hook_seen,fpv06_draws,fpv06_shadows,fpv06_refusals,fpv06_faults,fpv06_abandons,
    fpv06_draw.pending_count(),fpv06_shadow.pending_count());}

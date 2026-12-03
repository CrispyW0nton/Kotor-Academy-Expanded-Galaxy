// FPV05 v001 (c007 F4): first_person_native_FPV02_v001.inl plus the two-sided arm draw.
// Every FPV02 transaction, gate and log is unchanged; the FPV05 lines are marked.
// Requires first_person_presentation_FPV05_v001.h (kja_fpv05::TwoSided, config).
// Included inside the bridge namespace AFTER camera_native_FPV01_v003.h.
// All calls come from KPM callbacks on game_thread. No native ABI is replaced.
// Part+2C is per-instance. Node+189 is READ ONLY: it belongs to a shared model.
// DISM04 (Claude 2026-10-05): the bridge defines these to kja_dism4_native pass calls; fixtures get no-ops.
#ifndef KJA_DISM_PASS_BEGIN
#define KJA_DISM_PASS_BEGIN(gob,bp,shadow) ((void)0)
#endif
#ifndef KJA_FPV02_SNAPSHOT // FPV03-PERAGUS: the bridge may route the snapshot through a body-table dispatcher
#define KJA_FPV02_SNAPSHOT fpv02_snapshot
#endif
#define KJA_FPV02_SNAPSHOT_SEAM 1 // FPV03-PERAGUS tests require the routed snapshot seam (ported by the c007 integrator)
#ifndef KJA_DISM_PASS_END
#define KJA_DISM_PASS_END(bp,shadow) ((void)0)
#endif
// FPWEAP01 v002 (Claude 2026-10-09). The bridge routes these to FPV09/FPWEAP02; fixtures keep the v015 pass exactly.
#ifndef KJA_FPV09_TORSO_VISIBLE // QW2: true = this draw pass keeps the torso drawn (saber/unarmed hands, nothing presented)
#define KJA_FPV09_TORSO_VISIBLE() false
#endif
#ifndef KJA_FPWEAP02_ARMS_SEEN // QW3: the FP body's draw pass qualified (or not) the arms path this frame
#define KJA_FPWEAP02_ARMS_SEEN(arms) ((void)(arms))
#endif
#ifndef KJA_FPV06_BEGIN
#define KJA_FPV06_BEGIN(gob,bp,shadow) false
#define KJA_FPV06_END(bp,shadow) ((void)0)
#define KJA_FPV06_RELEASE() ((void)0)
#endif
kja_fpv02::Transaction fpv02_draw,fpv02_shadow;
unsigned fpv02_draws=0,fpv02_shadows=0,fpv02_fallbacks=0,fpv02_faults=0;
// FPV05: GL_CULL_FACE is off ONLY inside a DRAW pass whose FPV02 transaction
// masked the torso (arms drawn alone). Saved state is restored at the same
// call frame's end hook or on release. Shadow passes and fallbacks untouched.
#ifndef KJA_FPV05_GL_TYPE
struct Fpv05OpenGL {
    bool current()const{return wglGetCurrentContext()!=nullptr;}
    bool culling()const{return glIsEnabled(GL_CULL_FACE)!=GL_FALSE;}
    void set_culling(bool on)const{if(on)glEnable(GL_CULL_FACE);else glDisable(GL_CULL_FACE);}
};
#define KJA_FPV05_GL_TYPE Fpv05OpenGL
#endif
kja_fpv05::TwoSided fpv05_cull;
void fpv05_cull_begin(uintptr_t bp,const kja_fpv02::Transaction& tx){
    KJA_FPV05_GL_TYPE gl;
    fpv05_cull.begin(bp,tx.active()&&tx.call_frame==bp&&tx.torso&&tx.masked,kja_fpv05::config.two_sided,gl);
}
void fpv05_cull_end(uintptr_t bp){KJA_FPV05_GL_TYPE gl;fpv05_cull.end(bp,gl);}
void fpv05_cull_release(){KJA_FPV05_GL_TYPE gl;fpv05_cull.release(gl);}
// FPV05: one 'FPV05 projection' line (see kja_fpv05::Reporter). Read-only.
#ifndef KJA_FPV05_OBSERVE
kja_fpv05::Reporter fpv05_reporter;
void fpv05_observe(bool torso_masked){
    __try{
        kja_ja_block j{};if(!shared||!kja::read(shared->ja,j))return;
        const auto m=kja_fpv05::measure(j.cam_pos_k2.x,j.cam_pos_k2.y,j.cam_pos_k2.z,j.feet_k2.x,j.feet_k2.y,j.feet_k2.z,
            j.cam_forward.x,j.cam_forward.y);
        // FPWEAP01 repair v002: under FPV09 Hor+ the effective (settled) horizontal request is reported and keys the re-log;
        // with first_person_vfov=0 it is fpv03_fov and the line is the v015 one byte for byte.
        const bool horplus=fpv09_last.horplus&&fpv09_last.target_h>0;const float hfov=horplus?fpv09_last.target_h:fpv03_fov;
        if(!m.valid||!fpv05_reporter.due(GetTickCount64(),m.forward_cm,hfov,kja_fpv05::config.two_sided))return;
        if(horplus)
        log("FPV05 projection hfov=%.0f(horplus v=%.1f family=%s) hfov_key=%d legacy_fov_key=%d(ignored) incoming_h=%.3f written_v=%.3f eye_fwd_cm=%.1f eye_lat_cm=%.1f eye_h_cm=%.1f two_sided=%d torso_masked=%d cull_begins=%u cull_restores=%u cull_refusals=%u (JA logs requested offsets + collision_limited)",
            double(hfov),double(fpv09_last.target_v),kja_fpv09::family_name(fpv09_last.saber),kja_fpv05::config.hfov_key,kja_fpv05::config.legacy_key,double(j.fov_x_deg),double(cam_saved.wfov),
            double(m.forward_cm),double(m.lateral_cm),double(m.height_cm),int(kja_fpv05::config.two_sided),int(torso_masked),
            fpv05_cull.begins,fpv05_cull.restores,fpv05_cull.refusals);
        else
        log("FPV05 projection hfov=%.0f hfov_key=%d legacy_fov_key=%d(ignored) incoming_h=%.3f written_v=%.3f eye_fwd_cm=%.1f eye_lat_cm=%.1f eye_h_cm=%.1f two_sided=%d torso_masked=%d cull_begins=%u cull_restores=%u cull_refusals=%u (JA logs requested offsets + collision_limited)",
            double(fpv03_fov),kja_fpv05::config.hfov_key,kja_fpv05::config.legacy_key,double(j.fov_x_deg),double(cam_saved.wfov),
            double(m.forward_cm),double(m.lateral_cm),double(m.height_cm),int(kja_fpv05::config.two_sided),int(torso_masked),
            fpv05_cull.begins,fpv05_cull.restores,fpv05_cull.refusals);
    }__except(EXCEPTION_EXECUTE_HANDLER){++fpv02_faults;}
}
#define KJA_FPV05_OBSERVE(masked) fpv05_observe(masked)
#endif
// FPFLVIS01 BEGIN: current native-flourish owner, unchanged FP1 predicate.
namespace kja_fpanim02 { extern bool flourish_body_arms; }
void fpanim02_configure_once();
inline bool fpv02_body_pose_ready(uintptr_t body){
    fpanim02_configure_once();
    const auto right=polled_equipment.right.weapon_class;
    // FPANIM02: a confirmed native body flourish also owns the arms for a ranged loadout (h26e: !ranged only -> blaster flourish invisible in FP).
    const bool body_family=(!kja_fp4::ranged(right)||kja_fpanim02::flourish_body_arms)&&(polled_equipment.flags&KJA_EQUIP_VALID);
    const bool native_flourish=flourish_direct.active&&flourish_direct.player==polled_equipment.player_id&&
        flourish_direct.revision==polled_equipment.revision&&
        (flourish.phase==kja_flourish::blend_in||flourish.phase==kja_flourish::hold||flourish.phase==kja_flourish::blend_out)&&
        kja_flourish::sample_run(flourish_direct,body)&&flourish_direct.motion.moving;
    return kja_fp10::body_pose_ready(pose_stream.ready,body_family,native_flourish,pose_stream.lease.owned);
}
// FPFLVIS01 END
bool fpv02_snapshot(kja_fpv02::Snapshot& s){
    const auto mod=cam_module(),g=cam_player_body();
    if(!mod||!g||mod!=fpv01_module||g!=fpv01_body)return false;
    s={};s.owner.module=mod;s.owner.gob=g;
    s.owner.model=*reinterpret_cast<uintptr_t*>(g+0x84);
    s.owner.root=*reinterpret_cast<uintptr_t*>(g+0x98);
    s.owner.actor=polled_equipment.player_id;s.owner.area=kja_target02::area;
    s.owner.epoch=pose_stream.packet.ownership_epoch;
    s.owner.generation=pose_stream.packet.entity_generation;
    if(!s.owner.model||!s.owner.root)return false;
    char model[33]{};memcpy(model,reinterpret_cast<const void*>(s.owner.model+8),32);
    const bool robe=!_stricmp(model,"PMBOM"),medium=!_stricmp(model,"PMBEM");
    const auto* entries=robe?kja_pose::pmbom_entries:kja_pose::pmbem_entries;
    const unsigned expected=robe?68u:61u;
    const unsigned torso_index=robe?64u:57u,right_index=robe?65u:58u,left_index=robe?66u:59u;
    // Pause adapter owns its fresh actor/equipment/focus/script checks. A pause
    // flag alone is not sufficient; only this validated presentation hook opts in.
    const bool paused=fpv03_paused();
    uintptr_t todo[256]{s.owner.root},seen[256]{};unsigned pending=1,count=0;
    bool shape=robe||medium;bool matched[68]{};kja_fpv02::Part parts[68]{};
    unsigned matches=0,renderable=0;
    while(pending){
        const auto p=todo[--pending];if(!p||count==256)return false;
        for(unsigned i=0;i<count;++i)if(seen[i]==p)return false;
        seen[count++]=p;
        if(*reinterpret_cast<uintptr_t*>(p+0x40)!=g)return false;
        kja_fpv02::Part n{};n.address=p;n.node=*reinterpret_cast<uintptr_t*>(p+4);
        n.vtable=*reinterpret_cast<uintptr_t*>(p);n.parent=*reinterpret_cast<uintptr_t*>(p+0x3c);
        n.children=*reinterpret_cast<uintptr_t*>(p+0x30);n.count=*reinterpret_cast<uint32_t*>(p+0x34);
        n.visible=*reinterpret_cast<uint8_t*>(p+0x2c);
        if(!n.node||!n.vtable||n.count>128||pending+n.count>256||(n.count&&!n.children))return false;
        if(p==s.owner.root){if(n.parent)return false;s.root=n;}
        const char* raw=fpv01_name(n.node);char name[65]{};if(!raw)return false;
        bool terminated=false;for(unsigned i=0;i<65;++i){name[i]=raw[i];if(!name[i]){terminated=true;break;}}
        if(!terminated)return false;
        if(!n.count&&kja_fpj::reserved(name))continue; // FPJOINT01: fpj_ leaves are not body parts for the shape test
        int index=-1;
        for(unsigned i=0;i<expected;++i)if(!_stricmp(name,entries[i].name)){index=int(i);break;}
        if(index<0||matched[index])shape=false;
        else {matched[index]=true;parts[index]=n;++matches;
            if(!paused){const auto& h=pose_stream.cache.h[index];
                if(h.part!=p||h.node!=n.node||h.parent!=n.parent||h.children!=n.children||h.count!=n.count)shape=false;}
        }
        if(!_stricmp(name,"torso"))s.torso=n;
        if(!_stricmp(name,"LArm"))s.left=n;
        if(!_stricmp(name,"RArm"))s.right=n;
        if(robe&&!_stricmp(name,"cape"))s.cape=n;
        // Qualified vanilla AsMesh functions; never call an unknown vtable.
        const auto asmesh=*reinterpret_cast<uintptr_t*>(n.vtable+0x2c);
        if(asmesh==0x458940){
            if(*reinterpret_cast<uint8_t*>(n.node+0x189)){
                ++renderable;if(index!=int(torso_index)&&index!=int(right_index)&&index!=int(left_index)&&
                    !(robe&&index==63))shape=false;
            }
        }else if(asmesh!=0x4558a0)shape=false;
        for(unsigned i=0;i<n.count;++i){
            const auto child=*reinterpret_cast<uintptr_t*>(n.children+i*4);
            if(!child||*reinterpret_cast<uintptr_t*>(child+0x3c)!=p)return false;
            todo[pending++]=child;
        }
    }
    // Every fresh link must match the static map, even in paused mode where
    // normal pose ownership cleared the cache. Names/count alone are insufficient.
    for(unsigned i=0;i<expected;++i){const int parent=entries[i].parent;
        if(!matched[i]||parent>=int(expected)||parent< -1||
            parts[i].parent!=(parent<0?0:parts[parent].address))shape=false;}
    const auto& cache=pose_stream.cache;
    const bool cache_ok=paused||(fpv02_body_pose_ready(g)&&cache.gob==g&&cache.model==s.owner.model&&cache.root==s.owner.root&&
        cache.generation==s.owner.generation&&cache.map&&cache.map->count==int(expected)&&cache.map->entries==entries&&cache.identity());
    s.arms=shape&&count==expected&&matches==expected&&renderable==(robe?4u:3u)&&cache_ok&&
        s.torso.parent==s.root.address&&s.left.parent==s.root.address&&s.right.parent==s.root.address&&
        !s.torso.count&&!s.left.count&&!s.right.count&&
        (!robe||(s.cape.parent==s.root.address&&!s.cape.count));
    return true;
}
// A fresh root can retire an old shadow transaction even if the new layout
// has no arm presenter. A root-only snapshot never acquires a new mask.
bool fpv02_root_only(kja_fpv02::Snapshot& s){
    s={};const auto mod=cam_module(),g=cam_player_body();
    if(!mod||!g||mod!=fpv01_module||g!=fpv01_body)return false;
    s.owner={mod,g,*reinterpret_cast<uintptr_t*>(g+0x84),*reinterpret_cast<uintptr_t*>(g+0x98),
        polled_equipment.player_id,kja_target02::area,pose_stream.packet.ownership_epoch,pose_stream.packet.entity_generation};
    const auto p=s.owner.root;if(!s.owner.model||!p||*reinterpret_cast<uintptr_t*>(p+0x40)!=g)return false;
    s.root={p,*reinterpret_cast<uintptr_t*>(p+4),*reinterpret_cast<uintptr_t*>(p+0x3c),
        *reinterpret_cast<uintptr_t*>(p+0x30),*reinterpret_cast<uintptr_t*>(p),
        *reinterpret_cast<uint32_t*>(p+0x34),*reinterpret_cast<uint8_t*>(p+0x2c)};
    return s.root.node&&s.root.vtable&&!s.root.parent;
}
bool fpv02_current(kja_fpv02::Snapshot& s){
    __try {if(KJA_FPV02_SNAPSHOT(s))return true;}__except(EXCEPTION_EXECUTE_HANDLER){++fpv02_faults;}
    __try {return fpv02_root_only(s);}__except(EXCEPTION_EXECUTE_HANDLER){++fpv02_faults;return false;}
}
struct Fpv02IO {
    bool write_if(const kja_fpv02::Owner& owner_context,const kja_fpv02::Part& p,uint8_t expected,uint8_t desired){
        // Re-resolve even for a failed second-mask rollback: never dereference
        // the address in a retained Part until it matches this current tree.
        kja_fpv02::Snapshot now{};
        if(!fpv02_current(now)||!owner_context.same(now.owner))return false;
        const kja_fpv02::Part* current=nullptr;
        if(p.same(now.root))current=&now.root;
        else if(p.same(now.torso))current=&now.torso;
        else if(p.same(now.cape))current=&now.cape;
        if(!current)return false;
        if(desired==0&&(!now.arms||(!now.left.visible&&!now.right.visible)))return false;
        auto& byte=*reinterpret_cast<uint8_t*>(current->address+0x2c);
        if(desired==0&&(!now.arms||(!now.left.visible&&!now.right.visible)))return false;
        if(byte!=expected)return false;byte=desired;return true;
    }
};
void fpv02_release(){
    fp19b_mask_release();
    // Retain pending multi-mesh leases even if a native/GL callback faults.
    __try{KJA_FPV06_RELEASE();}__except(EXCEPTION_EXECUTE_HANDLER){++fpv02_faults;}
    fpv05_cull_release(); // FPV05: never strand GL_CULL_FACE off
    if(!fpv02_draw.active()&&!fpv02_shadow.active())return;
    __try {
        kja_fpv02::Snapshot s{};Fpv02IO io;
        if(fpv02_current(s)){
            if(fpv02_draw.active())fpv02_draw.end(fpv02_draw.call_frame,s,io);
            if(fpv02_shadow.active())fpv02_shadow.end(fpv02_shadow.call_frame,s,io);
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){++fpv02_faults;}
    fpv02_draw.clear();fpv02_shadow.clear();
}
// Record failed proofs only. Every successful mask still revalidates its native
// tree and the pending-restore paths always run, even on a changed owner.
struct Fp356BodyKey {
    kja_fpv03::Identity id{};
    uintptr_t scene=0,world_scene=0,children=0,map=0;
    uint64_t load=0,epoch=0,packet_epoch=0,generation=0,builds=0,asset=0;
    unsigned children_count=0,hooks=0;
    bool ready=false,leased=false,fault=false,need_epoch=false,paused=false;
    bool flourish=false,identity=false,pack=false;
    auto fields()const{return std::tie(scene,world_scene,children,map,load,epoch,packet_epoch,generation,builds,asset,
        children_count,hooks,ready,leased,fault,need_epoch,paused,flourish,identity,pack);}
    bool same(const Fp356BodyKey& other)const{return id.same(other.id)&&fields()==other.fields();}
};
struct Fp356FailedBody {
    Fp356BodyKey owner{};const char* reason=nullptr;
    uint64_t retry_at=0;
    unsigned delay_ms=0;
    bool blocks(const Fp356BodyKey& current,uint64_t now=GetTickCount64())const{
        return reason&&owner.same(current)&&now<retry_at;
    }
    bool refuse(const Fp356BodyKey& current,const char* why,uint64_t now=GetTickCount64()){
        // A live leaf, its parent visibility, or a native pose handle can change
        // in place. Probe again without logging or walking the tree every draw.
        const bool changed=!reason||!owner.same(current)||std::strcmp(reason,why)!=0;
        delay_ms=changed?125:(delay_ms<1000?delay_ms*2:1000);
        owner=current;reason=why;retry_at=now+delay_ms;return changed;
    }
};
Fp356BodyKey fp356_body_key(){
    Fp356BodyKey k{};
    k.load=fpvm01_generation;k.epoch=module_rt.epoch;k.need_epoch=module_rt.need_epoch;
    k.packet_epoch=pose_stream.packet.ownership_epoch;k.generation=pose_stream.packet.entity_generation;
    k.map=reinterpret_cast<uintptr_t>(pose_stream.cache.map);k.builds=pose_stream.cache_builds;
    k.asset=fp356_asset_revision;k.hooks=kja_fpv02::hook_seen;k.ready=pose_stream.ready;
    k.leased=pose_stream.lease.owned;k.fault=pose_stream.faulted;k.paused=fpv03_paused();
    k.flourish=flourish_direct.active&&flourish_direct.motion.moving;k.pack=kja_appear::pack.ready;
    __try{
        k.identity=fpv03_identity(k.id);
        if(k.identity){
            k.scene=kja_testkit_native::at<uintptr_t>(k.id.gob,0x94);
            k.world_scene=kja_testkit_native::at<uintptr_t>(0xa20020,0);
            k.children=kja_testkit_native::at<uintptr_t>(k.id.root,0x30);
            k.children_count=kja_testkit_native::at<unsigned>(k.id.root,0x34);
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){k.identity=false;}
    return k;
}
bool fp356_pending_body_pass();
const char* fp356_arm_refusal="no_qualified_arms";
void fpv02_pass_begin(uintptr_t gob,uintptr_t bp,bool shadow){
    // Let the first shadow return witness the epilogue before acquiring a mask.
    // Parts admission and the unrelated DISM/FX brackets run independently.
    if(shadow && !kja_fpv02::pass_available(true))return;
    if(!fpv01_render||gob!=fpv01_body||!fpv02_deferred||!fpv01_boundary())return;
    // A child shadow return cannot certify or invalidate the controlled root.
    if(shadow){__try{if(!bp||kja_testkit_native::at<uintptr_t>(bp,8)!=kja_testkit_native::at<uintptr_t>(gob,0x98))return;}
        __except(EXCEPTION_EXECUTE_HANDLER){return;}}
    static Fp356FailedBody refusals[2];
    auto& failed_body=refusals[shadow?1:0];const auto key=fp356_body_key();
    if(!fp356_pending_body_pass()&&failed_body.blocks(key)){
        if(!shadow)KJA_FPWEAP02_ARMS_SEEN(false);
        return;
    }
    fp356_arm_refusal="no_qualified_arms";
    __try{if(KJA_FPV06_BEGIN(gob,bp,shadow)){failed_body.reason=nullptr;return;}}
    __except(EXCEPTION_EXECUTE_HANDLER){++fpv02_faults;fpv02_release();return;}
    if(!fpv01_render||!fpv02_deferred||!kja_fpv02::available()||gob!=fpv01_body||!fpv01_boundary())return;
    __try {
        kja_fpv02::Snapshot s{};Fpv02IO io;
        if(!fpv02_current(s)||!s.arms||(!s.left.visible&&!s.right.visible)){
            if(!shadow){KJA_FPWEAP02_ARMS_SEEN(false);++fpv02_fallbacks;}
            if(!fp356_pending_body_pass()&&failed_body.refuse(key,fp356_arm_refusal)){
                log("FPLAPTOP356 fallback=native_body pass=%s reason=%s actor=%08x gear=%u root_masked=0",
                    shadow?"shadow":"parts",failed_body.reason,key.id.actor,key.id.equipment);
            }
            return;
        }
        // Shadow traversal recurses through this same function. Only root calls
        // belong to this transaction; child-return frames cannot release it.
        if(shadow&&*reinterpret_cast<uintptr_t*>(bp+8)!=s.root.address)return;
        if(!s.arms||!s.root.visible||(!s.left.visible&&!s.right.visible)){
            if(!shadow)KJA_FPWEAP02_ARMS_SEEN(false);return;
        }
        auto& tx=shadow?fpv02_shadow:fpv02_draw;
        // Publish arm authority only after the visibility transaction accepts this pass.
        // FPV09 QW2: seen as already hidden, the torso is not masked: the sleeve loops close and Transaction::begin leaves
        // masked=false, so TwoSided refuses (culling stays on). The PMBOM cape mask is unchanged; the shadow pass is untouched.
        if(!shadow&&s.arms&&s.torso.visible&&KJA_FPV09_TORSO_VISIBLE())s.torso.visible=0;
        // SABERFP01: retain the qualified arm leaves; hide torso, shoulders, neck, back and legs.
        const bool full_body=kja_fpall::select(kja_fpall::full_body_enabled&&!kja_fpall::blade_arms_only_enabled,fpv01_boundary(),
            (polled_equipment.flags&KJA_EQUIP_VALID)!=0,polled_equipment.right.weapon_class,
            polled_equipment.left.weapon_class,fpweap02_live()||fpvm01_exclusive());
        if(tx.begin(shadow?kja_fpv02::Pass::shadow:kja_fpv02::Pass::draw,bp,s,io,full_body)){
            failed_body.reason=nullptr;
            if(!shadow&&s.arms){
                KJA_FPWEAP02_ARMS_SEEN(true);
                static uintptr_t logged_model=0;static int logged_mode=-1;
                if(logged_model!=s.owner.model||logged_mode!=int(full_body)){
                    logged_model=s.owner.model;logged_mode=int(full_body);
                    log("FPALL legacy full=%d model=%p right=%u left=%u camera=JA_CAM01 head=masked native_review=pending",
                        int(full_body),reinterpret_cast<void*>(s.owner.model),polled_equipment.right.weapon_class,polled_equipment.left.weapon_class);
                }
            }
            if(shadow)++fpv02_shadows;
            else {++fpv02_draws;if(!s.arms)++fpv02_fallbacks;
                fpv05_cull_begin(bp,tx);KJA_FPV05_OBSERVE(tx.torso&&tx.masked);} // FPV05
        }else{
            if(!shadow)KJA_FPWEAP02_ARMS_SEEN(false);
            if(!fp356_pending_body_pass()&&failed_body.refuse(key,"parts_transaction"))
                log("FPLAPTOP356 fallback=native_body pass=%s reason=parts_transaction root_masked=0",shadow?"shadow":"parts");
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){++fpv02_faults;fpv02_release();
        if(!shadow)KJA_FPWEAP02_ARMS_SEEN(false);
        if(failed_body.refuse(key,"parts_read"))log("FPLAPTOP356 fallback=native_body reason=parts_read root_masked=0");}
}
void fpv02_pass_end(uintptr_t bp,bool shadow){
    __try{KJA_FPV06_END(bp,shadow);}__except(EXCEPTION_EXECUTE_HANDLER){++fpv02_faults;}
    if(!shadow)fpv05_cull_end(bp); // FPV05: restore at the SAME frame, even if FPV02 ends early
    auto& tx=shadow?fpv02_shadow:fpv02_draw;
    if(!tx.active()||tx.call_frame!=bp)return;
    __try {kja_fpv02::Snapshot s{};Fpv02IO io;if(fpv02_current(s))tx.end(bp,s,io);}
    __except(EXCEPTION_EXECUTE_HANDLER){++fpv02_faults;}
    tx.clear();
}
extern "C" void __cdecl KjaFpvPartsBegin(uintptr_t gob,uintptr_t bp){
    if(!initialized||failed||GetCurrentThreadId()!=game_thread)return;
    kja_fpv02::hook_seen|=1;alignas(16) unsigned char fp[512];_fxsave(fp);
    sabervfx03c::pass_begin(gob,bp,false);
    KJA_DISM_PASS_BEGIN(gob,bp,false); // DISM04 corpse subtree/root hide for this draw pass
    fp327::timed(fp327::draw_mask, [&]{ return fpv02_pass_begin(gob,bp,false); });fp19b_mask_begin(gob,bp);if (fp327::active() && gob && gob==pose_stream.cache.gob) { fp327::begin_body(bp,false); fp327_gpu::begin(fp327_gpu::body,bp,frame,polled_equipment.player_id,polled_equipment.revision); }
    if(holster326::enabled)holster326::draw(gob,false);
    _fxrstor(fp);
}
extern "C" void __cdecl KjaFpvPartsEnd(uintptr_t bp){
    if(!initialized||failed||GetCurrentThreadId()!=game_thread)return;
    kja_fpv02::hook_seen|=2;alignas(16) unsigned char fp[512];_fxsave(fp);
    if (fp327::active()) { fp327_gpu::end(fp327_gpu::body,bp); fp327::end_body(bp,false); }
    fp19b_mask_end(bp);fp327::timed(fp327::draw_mask, [&]{ return fpv02_pass_end(bp,false); });KJA_DISM_PASS_END(bp,false);sabervfx03c::pass_end(bp,false);_fxrstor(fp);
}
#include "holster355_shadow_v001.inl"
extern "C" void __cdecl KjaFpvShadowBegin(uintptr_t gob,uintptr_t bp){
    if(!initialized||failed||GetCurrentThreadId()!=game_thread)return;
    kja_fpv02::hook_seen|=4;alignas(16) unsigned char fp[512];_fxsave(fp);
    sabervfx03c::pass_begin(gob,bp,true);
    holster355_shadow::begin(gob,bp);
    KJA_DISM_PASS_BEGIN(gob,bp,true); // DISM04: same hide + visual re-pose for the shadow root
    fp327::timed(fp327::shadow_mask, [&]{ return fpv02_pass_begin(gob,bp,true); });if (fp327::active() && gob && gob==pose_stream.cache.gob) { fp327::begin_body(bp,true); fp327_gpu::begin(fp327_gpu::shadow,bp,frame,polled_equipment.player_id,polled_equipment.revision); }
    if(holster326::enabled)holster326::draw(gob,true);
    _fxrstor(fp);
}
extern "C" void __cdecl KjaFpvShadowEnd(uintptr_t bp){
    if(!initialized||failed||GetCurrentThreadId()!=game_thread)return;
    kja_fpv02::hook_seen|=8;alignas(16) unsigned char fp[512];_fxsave(fp);
    if (fp327::active()) { fp327_gpu::end(fp327_gpu::shadow,bp); fp327::end_body(bp,true); }
    fp327::timed(fp327::shadow_mask, [&]{ return fpv02_pass_end(bp,true); });KJA_DISM_PASS_END(bp,true);holster355_shadow::end(bp);sabervfx03c::pass_end(bp,true);_fxrstor(fp);
}
void fpv02_status(){
    log("FPV02 requested=%d hooks=%x deferred=%d draws=%u shadows=%u unsupported_draws=%u faults=%u two_sided=%d cull_begins=%u cull_restores=%u cull_refusals=%u cull_active=%d",
        int(kja_fpv02::requested),kja_fpv02::hook_seen,int(fpv02_deferred),
        fpv02_draws,fpv02_shadows,fpv02_fallbacks,fpv02_faults,int(kja_fpv05::config.two_sided),
        fpv05_cull.begins,fpv05_cull.restores,fpv05_cull.refusals,int(fpv05_cull.active()));
}

#pragma once
// SABERGUI03 v003 native campaign designer (Claude 2026-10-08, telos_blockers lane b1_saber_design, PATH_v001 G01; v002 = review
// repair, v003 = real write probe). Included at the end of saber_gui_native_SABERGUI02_v001.h (same namespace, same panel class,
// same predicates); model in saber_gui_campaign_core_SABERGUI03_v003.h; offline suite tests_saber_gui_SABERGUI03_v003.cpp.
//
// What it adds, DEFAULT OFF ([kja] saber01_gui_campaign=0 installs nothing; needs saber01_gui=1 and SABERGUI02 installed):
//  * the workbench's first screen (CSWGuiUpgradeSelection, layout upgradesel_p, built by ShowUpgradeScreen; every placed route
//    workbench is plc_workb_rep -> workbnch.dlg reply "[Use the workbench to upgrade items.]" k_workbench_t3, see
//    re/workbench_scan_v002.json) gets one cloned button "Lightsaber" in the right 150/304 of BTN_UPGRADEITEMS. It opens screen A
//    (kjasbr_cg_p, the chargen designer) in campaign mode: no chargen creature, seeded from the stored design.
//  * v003 write probe: the entry is shown only after distinct sentinels written into KJA_SBR_APPLIED and KJA_SBR_HILT2 through
//    the stock SetGlobalNumber / SetGlobalString handlers read back through GetGlobalNumber / GetGlobalString, and the originals
//    were restored and read back, in this session (the route had never run live; any step that does not round-trip keeps the
//    workbench native and points at the save tool). v002 wrote back the values it had read, which an ignored write also passed.
//  * OK arms a one-shot write; at the first KjaFrame where the world exists, no GUI/dialogue/pause/Classic round is active and
//    the VM is idle (the TESTKIT01 gate SABERGUI02 uses), the design is written with readback: marker 1, SABERGUI02 global_plan
//    (KJA_SBR_* + 003EBO_PC_*), marker 2. Refused (nothing written) once the saber was returned (KJA_SBR_EARLY >= 2), during the
//    Atris reveal (KJA_ATS2_PHASE != 0) or, since v002, once the Atris scene has begun at all (KJA_ATS2_EPOCH != 0).
//  * a save load before the write drops it; nothing is granted; no XP/feat/story global is touched.
// Three exact-byte sites, all or none (pinned from swkotor2.exe 306f3cf9...ae51 with capstone, see tools/re_selection_v001.py):
//  su1 0x008C6A85 E8 16 8B B4 FF  CSWGuiUpgradeSelection ctor: call CSWGuiPanel::StopLoadFromLayout 0x0040F5A0
//  su2 0x008C7092 E8 C9 77 B4 FF  ~CSWGuiUpgradeSelection:      call CSWGuiPanel::~CSWGuiPanel 0x0040E860
//  su3 0x009A8700 90 EC 40 00     CSWGuiUpgradeSelection vtable 0x009A86CC +0x34 Draw = CSWGuiPanel::Draw 0x0040EC90
// Members [C decomp 0x008C6650]: BTN_UPGRADEITEMS +0x2F8, BTN_BACK +0x4C8, BTN_CREATEITEMS +0x698 (CSWGuiButton, 0x1D0 each).
#include "saber_gui_native_SABERGUI02_v001.h"
#include "saber_gui_campaign_core_SABERGUI03_v003.h"

namespace kja_sabergui_native {
inline void rebuild_provider_loaded();
inline bool rebuild_provider_wants_vm();
inline bool rebuild_provider_frame(const tn::Vm&,uint32_t,bool);

namespace addr3 {
constexpr uintptr_t sel_vt=0x9a86cc,sel_ctor=0x8c6650,sel_dtor=0x8c6e90,sel_deleting_dtor=0x8c6e60,su1=0x8c6a85,su2=0x8c7092,su3=0x9a8700;
}
namespace sel {constexpr unsigned upgrade_items=0x2f8,back=0x4c8,create_items=0x698;}

namespace k1sb {extern bool enabled;inline void owner_draw(uintptr_t);inline void owner_closed(uintptr_t);inline void loaded();inline bool open_story(uintptr_t);}
inline bool campaign_installed=false;
inline ApplyOnce g_cmp_apply;inline uint32_t g_cmp_epoch=0;
struct CampaignCache {StoredDesign stored;CampaignVerdict verdict=CampaignVerdict::unknown;bool refresh=true;char module[17]{};int reads=0;
    ProbeState probe=ProbeState::pending;};
inline CampaignCache g_cmp;
struct SelClone {uintptr_t panel=0,button=0;Rect4 items_rect{},design_rect{},upgrade_rect{};int shown=-1,rebuild_shown=-1;};
inline SelClone g_sel;

// ------------------------------------------------------------------------------------------------ the workbench entry
inline void __fastcall design_click(uintptr_t p,uintptr_t,uintptr_t c);
inline bool clone_design_raw(uintptr_t p){
    const auto items=p+sel::upgrade_items;if(!member(p,items)||!member(p,p+sel::back))return false;
    const Rect4 ri=rect_of(items);Rect4 rd{},ru{};
    if(!selection_split(ri,rd,ru))return false;                                   // GUI mod narrowed it: refuse, native screen
    const int n=at<int>(p,panel::control_count);if(n<8||n>60)return false;uintptr_t made=0;
    __try{made=make_control(1);if(!bind(p,made,"BTN_UPGRADEITEMS",0))RaiseException(0xe0534707,0,0,nullptr);
        at<int>(made,ctl::id)=n;place(made,rd);for(unsigned off:{0x5cu,0x60u,0x64u,0x68u,0x6cu})at<int>(made,off)=-1;
        set_text(made+ctl::button_text,"Lightsaber");set_visible(made,false);
        register_click(made,p,reinterpret_cast<uintptr_t>(&design_click));
        reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t)>(va(addr::add_control))(p,made);
        if(at<int>(p,panel::control_count)!=n+1||!member(p,made))RaiseException(0xe0534708,0,0,nullptr);
        g_sel=SelClone{};g_sel.panel=p;g_sel.button=made;g_sel.items_rect=ri;g_sel.design_rect=rd;g_sel.upgrade_rect=ru;
        return true;}
    __except(EXCEPTION_EXECUTE_HANDLER){}
    __try{const auto l=at<uintptr_t>(p,panel::controls);const int k=at<int>(p,panel::control_count);
        if(k==n+1&&at<uintptr_t>(l,unsigned(n)*4)==made){at<uintptr_t>(l,unsigned(n)*4)=0;at<int>(p,panel::control_count)=n;}
        if(at<int>(p,panel::control_count)==n){if(made)destroy(made);}else fault("campaign clone rollback");}
    __except(EXCEPTION_EXECUTE_HANDLER){fault("campaign clone rollback");}
    return false;
}
inline void __fastcall sel_load(uintptr_t p,uintptr_t){
    if(on_thread()&&campaign_installed&&at<uintptr_t>(p)==va(addr3::sel_vt)){
        __try{if(!resource_exists(cfg.layout_cg,0x7ff))notef("SABERGUI03 %s.gui missing; workbench Lightsaber entry not shown",cfg.layout_cg);
            else if(clone_design_raw(p))note("SABERGUI03 workbench Lightsaber entry added (upgradesel_p, right half of Upgrade Items)");
            else note("SABERGUI03 workbench selection anchors differ; Lightsaber entry not shown");}
        __except(EXCEPTION_EXECUTE_HANDLER){fault("campaign clone");}}
    reinterpret_cast<ThisV>(va(addr::stop_load))(p);
}
inline void __fastcall sel_destroy(uintptr_t p,uintptr_t){
    uintptr_t owned=0;
    __try{if(GetCurrentThreadId()==thread&&g_sel.panel==p){k1sb::owner_closed(p);owned=g_sel.button;g_sel=SelClone{};}
        g_rebuild_route.cancel_owner(p); // includes stock Back before opening the custom panel
        if(g_panel&&g_panel->owner==p){cancel_rebuild_design(*g_panel);g_panel->owner=0;}}
    __except(EXCEPTION_EXECUTE_HANDLER){fault("campaign destroy snapshot");}
    reinterpret_cast<ThisV>(va(addr::panel_dtor))(p);
    __try{if(owned)destroy(owned);}__except(EXCEPTION_EXECUTE_HANDLER){fault("campaign clone cleanup");}
}
inline void sel_tick(uintptr_t p){
    if(k1sb::enabled){k1sb::owner_draw(p);return;}
    if(g_sel.panel!=p||!g_sel.button||g_panel)return;                             // our screen open: leave the owner as it is
    const bool rebuild=g_rebuild_route.ready();
    const bool show=!faulted&&(rebuild||campaign_entry_visible(g_cmp.verdict,g_cmp.probe));
    if(g_sel.shown==(show?1:0)&&g_sel.rebuild_shown==int(rebuild))return;             // only on change
    set_text(g_sel.button+ctl::button_text,rebuild?"New lightsaber":"Lightsaber");
    g_sel.rebuild_shown=int(rebuild);
    set_visible(g_sel.button,show);if(show)set_enabled(g_sel.button,true);
    place(p+sel::upgrade_items,show?g_sel.upgrade_rect:g_sel.items_rect);g_sel.shown=show?1:0;
    notef("SABERGUI03 workbench Lightsaber entry %s (verdict=%s probe=%s early=%d phase=%d epoch=%d marker=%d)",show?"shown":"hidden",
        name(g_cmp.verdict),name(g_cmp.probe),g_cmp.stored.early,g_cmp.stored.ats2_phase,g_cmp.stored.ats2_epoch,g_cmp.stored.marker);
}
inline void __fastcall sel_draw(uintptr_t p,uintptr_t,float dt){
    if(on_thread()&&g_sel.panel==p){__try{sel_tick(p);}__except(EXCEPTION_EXECUTE_HANDLER){fault("campaign tick");}}
    if(faulted&&installed&&GetCurrentThreadId()==thread&&g_sel.panel==p&&g_sel.button&&!g_panel&&g_sel.shown!=0){
        __try{set_visible(g_sel.button,false);place(p+sel::upgrade_items,g_sel.items_rect);g_sel.shown=0;}
        __except(EXCEPTION_EXECUTE_HANDLER){}}
    reinterpret_cast<void(__thiscall*)(uintptr_t,float)>(va(addr::base_draw))(p,dt);
}

// ------------------------------------------------------------------------------------------------ screen A, campaign mode
// open() with Mode::chargen reads the chargen creature at owner+0x68 (on CSWGuiUpgradeSelection that is LBL_TITLE), so the
// campaign screen is built here: identical construction and preview setup (keep in step with open(); SGROLL03 changes the
// turn setup line there), no creature, the stored design as the seed, the owner hidden like the workbench Customize.
// MEASURED live: open() built this same layout three times in the v012/v013 playtests ("SABERGUI01 open chargen layout=kjasbr_cg_p").
inline bool open_campaign(uintptr_t owner,bool rebuild=false){
    if(g_panel||!owner){note("SABERGUI03 open refused (a panel is already open)");return false;}
    const char* layout=cfg.layout_cg;
    if(!resource_exists(layout,0x7ff)){notef("SABERGUI03 layout %s.gui missing; nothing opened",layout);return false;}
    const auto manager=at<uintptr_t>(owner,panel::manager);if(!manager||!make_vtable())return false;
    auto st=std::make_unique<PanelState>();auto& s=*st;s.mode=Mode::chargen;s.campaign=!rebuild;s.rebuild=rebuild;s.owner=owner;s.count=cg_count;
    if(rebuild){
        if(!g_rebuild_route.ready())return false;
        s.rebuild_ticket=g_rebuild_route.request().ticket;
    }
    s.catalog.probe([](const std::string& m){return resource_exists(m.c_str(),2002)&&resource_exists(m.c_str(),3008);});
    const auto p=panel_new_raw(manager);if(!p){note("SABERGUI03 allocation refused");return false;}
    at<uintptr_t>(p)=reinterpret_cast<uintptr_t>(&g_vt[1]);
    at<uintptr_t>(p,panel::creature)=0;at<uintptr_t>(p,panel::owner)=owner;
    at<uint32_t>(p,panel::magic)=magic;s.panel=p;g_panel=st.release();
    int step=0;
    if(!open_safe(s,layout,step)){notef("SABERGUI03 %s construction refused at step %d; rolled back",layout,step);discard_safe(p);return false;}
    s.scene.view=s.get("3D_SABER");s.scene.dual_offset=cfg.dual_offset_m;s.preview=std::make_unique<Preview<NativeScene>>(s.scene);
    s.turn.rate=cfg.turn_deg_s;if(cfg.turn_deg_s==0.f)s.turn.visible=false;s.turn.max_pitch=cfg.max_pitch_deg;
    if(cfg.roll){s.turn.rate=0.f;s.turn.start=s.turn.yaw=cfg.display_yaw_deg;s.scene.spin=0.f;}
    if(cfg.square_icons&&!square_safe(s)){notef("SABERGUI03 %s icon fit faulted; rolled back",layout);discard_safe(p);return false;}
    SeedSource src=SeedSource::none;const Design seed=rebuild?g_rebuild_route.request().seed:seed_design(s.catalog,g_cmp.stored,&src);
    if(seed.valid)s.step.seed(seed);
    s.step.open(-1);s.scene.family=family_of(s.step.current().type);
    apply(s);
    const uintptr_t focus=s.get("BTN_HILT0");
    reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(va(addr::panel_set_visible))(owner,0);
    if(!add_safe(s,focus)){
        note("SABERGUI03 AddPanel faulted; panel marked for native deletion");
        reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(va(addr::panel_set_visible))(owner,1);
        s.closing=true;uint32_t& f=at<uint32_t>(p,panel::flags);f=(f&~0x380u)|0x200u;fault("campaign add panel");return false;}
    if(rebuild&&!g_rebuild_route.begin(owner)){close_panel(s,false);return false;}
    const Choice ch=to_choice(s.catalog,s.step.current());
    notef("SABERGUI03 open campaign layout=%s seed=%s type=%s hilt1=%s colour1=%d hilt2=%s colour2=%d verdict=%s probe=%s",layout,name(src),
        type_text(s.step.current().type),ch.hilt1.c_str(),ch.colour1,ch.hilt2.empty()?"-":ch.hilt2.c_str(),ch.colour2,name(g_cmp.verdict),
        name(g_cmp.probe));
    return true;
}
// OK in campaign mode (called from ok_impl): never touches the chargen design (g_design / g_apply).
inline void campaign_ok(PanelState& s){
    const Design d=s.step.ok();const Choice ch=to_choice(s.catalog,d);
    if(g_cmp_apply.arm(d,++g_cmp_epoch,true,false))
        notef("SABERGUI03 campaign design armed type=%s hilt1=%s colour1=%d hilt2=%s colour2=%d epoch=%u (written when the world is idle)",
            type_text(d.type),ch.hilt1.c_str(),ch.colour1,ch.hilt2.empty()?"-":ch.hilt2.c_str(),ch.colour2,g_cmp_epoch);
    else note("SABERGUI03 campaign design not armed (invalid design)");
    close_panel(s,true);
}
inline void __fastcall design_click(uintptr_t p,uintptr_t,uintptr_t c){
    if(!on_thread()||!campaign_installed||g_sel.panel!=p||c!=g_sel.button)return;
    __try{if(!at<int>(c,ctl::enabled)||!visible(c))return;if(k1sb::enabled)k1sb::open_story(p);else open_campaign(p,g_rebuild_route.ready());}
    __except(EXCEPTION_EXECUTE_HANDLER){fault("campaign open");}
}

// ------------------------------------------------------------------------------------------------ globals at the frame boundary
inline bool read_stored(const tn::Vm& v,StoredDesign& s){
    s=StoredDesign{};int reads=0;
    for(size_t i=0;i<stored_number_names().size();++i){int x=-1;if(!vm_get_number(v,stored_number_names()[i],x))return false;
        *stored_number(s,i)=x;++reads;}
    char a[33]{},b[33]{};if(!vm_get_string(v,"KJA_SBR_HILT1",a)||!vm_get_string(v,"KJA_SBR_HILT2",b))return false;
    s.hilt1=a;s.hilt2=b;s.valid=true;return reads==int(stored_number_names().size());
}
// v003 write probe (model and steps: run_write_probe in the core header), once per process, through the stock handlers on the
// idle VM. Never runs after the Atris scene began (probe_wanted). Logs one line per probe global and a verdict line.
struct VmProbeIo {
    const tn::Vm* vm=nullptr;
    bool get_number(const char* n,int& out){return vm_get_number(*vm,n,out);}
    bool set_number(const char* n,int value){return vm_set_number(*vm,n,value);}
    bool get_string(const char* n,std::string& out){char b[33]{};if(!vm_get_string(*vm,n,b))return false;out=b;return true;}
    bool set_string(const char* n,const std::string& value){return vm_set_string(*vm,n,value.c_str());}
};
inline void probe_text(const ProbeGlobal& g,const ProbeValue& x,char (&out)[40]){
    if(!x.read)std::snprintf(out,sizeof out,"-");
    else if(g.is_string)std::snprintf(out,sizeof out,"\"%.32s\"",x.text.c_str());
    else std::snprintf(out,sizeof out,"%d",x.number);
}
inline void run_probe(const tn::Vm& v,const char* module){
    const char* m=module&&module[0]?module:"-";
    if(!globals_handlers(v)){g_cmp.probe=ProbeState::failed;
        notef("SABERGUI03 write probe FAILED module=%s: a global handler is not the stock retail one (nothing written); workbench Lightsaber "
              "entry stays hidden; Route B: tools/kja_save_saber_design_v003.py",m);return;}
    VmProbeIo io;io.vm=&v;
    const ProbeReport r=run_write_probe(io);
    g_cmp.probe=probe_result(r);
    for(const auto& g:r.g){char o[40],s[40],a[40],b[40],z[40];
        probe_text(g,g.original,o);probe_text(g,g.sentinel,s);probe_text(g,g.first,a);probe_text(g,g.second,b);probe_text(g,g.restored,z);
        notef("SABERGUI03 write probe %s original=%s sentinel=%s readback=%s after_both=%s restored=%s",g.name,o,s,a,b,z);}
    if(g_cmp.probe==ProbeState::ok)
        notef("SABERGUI03 write probe module=%s sentinels=%d/2 restored=1 rounds=%d ok=1 (distinct sentinels written through the stock "
              "SetGlobalNumber/SetGlobalString, read back through GetGlobalNumber/GetGlobalString, originals restored and read back)",
              m,r.sentinels_seen,r.restore_rounds);
    else notef("SABERGUI03 write probe FAILED module=%s fault=%s global=%s sentinels=%d/2 restored=%d rounds=%d; workbench Lightsaber entry "
               "stays hidden; Route B: tools/kja_save_saber_design_v003.py",m,name(r.fault),r.fault_global?r.fault_global:"-",
               r.sentinels_seen,int(r.restored),r.restore_rounds);
    if(!r.restored)notef("SABERGUI03 write probe RESTORE FAILED module=%s: a probe global does not read its original again (lines above); "
                         "do not save in this session, reload the save",m);
}
// The authoritative write: re-reads the policy globals, then marker 1, the plan values, marker 2, each with readback.
inline void apply_campaign(const tn::Vm& v,const Design& d,const char* module){
    const char* m=module&&module[0]?module:"-";
    if(!globals_handlers(v)){note("SABERGUI03 campaign globals refused: a global handler is not the stock retail one (nothing written)");return;}
    const Catalog cat=effective_catalog();std::vector<GlobalValue> plan;
    if(!campaign_plan(cat,d,plan)){note("SABERGUI03 campaign globals refused: the design does not resolve in the installed content (nothing written)");return;}
    int early=-1,phase=-1,epoch=-1,before=-1;
    if(!vm_get_number(v,"KJA_SBR_EARLY",early)||!vm_get_number(v,"KJA_ATS2_PHASE",phase)||!vm_get_number(v,"KJA_ATS2_EPOCH",epoch)||
       !vm_get_number(v,marker_global,before)){
        note("SABERGUI03 campaign globals refused: policy read failed (nothing written)");return;}
    StoredDesign probe;probe.valid=true;probe.early=early;probe.ats2_phase=phase;probe.ats2_epoch=epoch;
    const CampaignVerdict verdict=campaign_verdict(probe);
    if(verdict!=CampaignVerdict::allowed){notef("SABERGUI03 campaign globals refused: verdict=%s early=%d phase=%d epoch=%d (nothing written)",
        name(verdict),early,phase,epoch);return;}
    int mk=-1;
    if(!vm_set_number(v,marker_global,1)||!vm_get_number(v,marker_global,mk)||mk!=1){
        notef("SABERGUI03 campaign globals refused: %s reads %d after writing 1 (globalcat.2da without the SABERGUI02 rows?); nothing else written",
            marker_global,mk);return;}
    int ok=0,values=0;
    for(size_t i=1;i+1<plan.size();++i){++values;ok+=write_verified(v,plan[i])?1:0;}
    int after=1;
    if(ok==values&&vm_set_number(v,marker_global,2)&&vm_get_number(v,marker_global,after)&&after==2){}
    else if(ok==values)after=-1;
    const Choice ch=to_choice(cat,d);
    notef("SABERGUI03 campaign globals module=%s marker_before=%d written=%d/%d marker_after=%d ok=%d type=%s hilt1=%s colour1=%d hilt2=%s colour2=%d",
        m,before,ok,values,after,int(after==2),type_text(d.type),ch.hilt1.c_str(),ch.colour1,ch.hilt2.empty()?"-":ch.hilt2.c_str(),ch.colour2);
}
// Every frame (cheap): save-load edge drops an unwritten design and asks for a re-read; a module change asks for a re-read.
inline void campaign_poll(const char* module){
    if(!campaign_installed||!thread||GetCurrentThreadId()!=thread)return;
    static SaveLoadWatch loads;
    bool now=true;if(save_loaded){__try{now=save_loaded();}__except(EXCEPTION_EXECUTE_HANDLER){now=true;}}else now=false;
    if(loads.step(now)){k1sb::loaded();g_cmp.refresh=true;g_cmp.verdict=CampaignVerdict::unknown;
        rebuild_provider_loaded();
        g_rebuild_route.invalidate(); // accepted/cancelled drafts cannot cross save-load boundaries
        if(g_cmp_apply.drop())note("SABERGUI03 campaign design dropped: a save was loaded before it was written (nothing written)");}
    char mod[17]{};if(module)for(int i=0;i<16&&module[i];++i)mod[i]=module[i];
    if(std::strcmp(mod,g_cmp.module)){std::memcpy(g_cmp.module,mod,17);g_cmp.refresh=true;
        rebuild_provider_loaded();k1sb::loaded();} // module precedence changed: invalidate effective resource cache and stale request owner
}

// SBR2 host API. Inert unless explicitly armed by a qualified quest adapter.
// The host must acknowledge ShowUpgradeScreen state1->2 and enter state3 BEFORE
// arming this panel, disarming both old watchdogs. Supply current schema/carrier/
// parts validation plus load generation. Failed construction can reopen state3.
// This API deliberately has no installation/config activation or item finalizer.
inline bool request_rebuild_preview(const kja_sbr2_route::Request& request){
    if(!on_thread()||!campaign_installed||faulted||g_panel||g_cmp_apply.pending()||g_apply.pending())return false;
    const bool ok=g_rebuild_route.arm(request);
    if(ok)notef("SBR2 quest preview armed ticket=%llu pc=%08x carrier=%08x state=%d",request.ticket,request.pc,request.carrier,request.state);
    return ok;
}
inline bool take_rebuild_preview(uint64_t load_generation,uint32_t pc,kja_sbr2_route::Result& result){
    if(!on_thread())return false;
    return g_rebuild_route.take(load_generation,pc,result);
}
inline bool campaign_wants_vm(){
    return campaign_installed&&!faulted&&(rebuild_provider_wants_vm()||g_cmp_apply.pending()||g_cmp.refresh||probe_wanted(g_cmp.stored,g_cmp.probe));
}
// Called by the bridge with the same gate SABERGUI02 uses (why == ok: world, no GUI/dialogue/pause/Classic, VM idle).
// One VM job per frame, in this order: a pending design, a re-read, the write probe.
inline void campaign_frame(kja_testkit::Refusal why,const tn::Vm& vm,const char* module,uint32_t controlled_pc=0,bool protagonist=false){
    if(!campaign_wants_vm()||!thread||GetCurrentThreadId()!=thread||why!=kja_testkit::Refusal::ok)return;
    if(rebuild_provider_frame(vm,controlled_pc,protagonist))return;
    if(g_cmp_apply.pending()){const Design d=g_cmp_apply.design();apply_campaign(vm,d,module);g_cmp_apply.globals_finished();
        g_cmp.refresh=true;return;}                                               // re-read next frame
    if(g_cmp.refresh){
        StoredDesign s;const bool ok=read_stored(vm,s);g_cmp.refresh=false;++g_cmp.reads;
        g_cmp.stored=ok?s:StoredDesign{};g_cmp.verdict=campaign_verdict(g_cmp.stored);
        if(g_cmp.reads<=64)notef("SABERGUI03 stored design read=%d module=%s type=%d hilt1=%s col1=%d marker=%d early=%d phase=%d epoch=%d "
            "pc_hilt=%d pc_colour=%d verdict=%s probe=%s",int(ok),module&&module[0]?module:"-",s.type,s.hilt1.empty()?"-":s.hilt1.c_str(),s.col1,
            s.marker,s.early,s.ats2_phase,s.ats2_epoch,s.pc_hilt,s.pc_colour,name(g_cmp.verdict),name(g_cmp.probe));
        return;}
    if(probe_wanted(g_cmp.stored,g_cmp.probe))run_probe(vm,module);
}

// ------------------------------------------------------------------------------------------------ install (three sites, all or none)
inline bool install_campaign(){
    if(campaign_installed)return true;
    if(!installed||faulted||!thread||GetCurrentThreadId()!=thread){note("SABERGUI03 not installed: SABERGUI02 is not installed on this thread");return false;}
    __try{if(at<uint32_t>(va(addr3::sel_vt))!=uint32_t(va(addr3::sel_deleting_dtor)))return false;}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
    Patch sites[3]={{va(addr3::su1),{0xe8,0x16,0x8b,0xb4,0xff},{},5},{va(addr3::su2),{0xe8,0xc9,0x77,0xb4,0xff},{},5},
        {va(addr3::su3),{0x90,0xec,0x40,0x00},{},4}};
    const uintptr_t targets[3]={reinterpret_cast<uintptr_t>(&sel_load),reinterpret_cast<uintptr_t>(&sel_destroy),
        reinterpret_cast<uintptr_t>(&sel_draw)};
    campaign_installed=install_patches(sites,targets);
    if(campaign_installed)note("SABERGUI03 v003 campaign hooks ready (0x8C6A85 0x8C7092 0x9A8700): workbench Lightsaber entry after the write "
        "probe (sentinel + restore); writes KJA_SBR_* + 003EBO_PC_* until the Atris scene begins (EARLY<2, ATS2_PHASE=0, ATS2_EPOCH=0)");
    else note("SABERGUI03 site bytes differ or protect failed; nothing installed (workbench stays native)");
    return campaign_installed;
}

} // namespace kja_sabergui_native

#include "saber_rebuild_provider_native_SBR2_v001.h"
#include "k1_saber_story_K1SABER02_v003.h"

// FPV08 v002 (Claude 2026-10-06, review fixes): SUPERSEDES first_person_bridge_FPV01_v004.inl (INT04), v003 and FPV08's own
// first_person_bridge_FPV08_v001.inl; include exactly one of them. Built from INT04's v004 (sha256 743d7597..., with review
// fix D4) by research/c010_gameplay_v001/REVIEWFIX_v001/gen_sources_v002.py. Changes against v004, nothing else:
//  - fpv01_live() is v004's boundary body without the FPV04 pause term (FPV07 pose bridge + stale debounce + INT04's lease
//    term). fpv01_boundary() = kja_fpv08::boundary(): a K2 GUI keep, then FPV04's FP pause, then the FPV08 keep, then
//    fpv01_live() (review M2: a pause pressed during an in-range interaction or the return window is a real FPV04 pause).
//  - INT04's lease term keeps v004's D4 predicate fpv01_lease_follows() (same name: INT04's lease camera block calls it) and
//    adds the card's approach rule: a lease whose K2 approach is longer than [kja] fpv08_approach_m is not first person.
//    INT04's Authority is detected on the type of `control` (kja_fpv08::has_lease_now/has_lease_frame), so this file also
//    compiles, with v003's terms, on a bridge without INT04 even when a header defines KJA_INTERACT_FLOW_INT04 (review H1).
//  - fpv01_overlay(): no crosshair while a K2 GUI is open over the FP view; fpv01_status() adds the FPV08 status line.
// Declarations of the FPV08 glue (defined in first_person_gui_native_FPV08_v002.inl, included after FPV04's .inl):

bool fpc_on=true,fpc_anchor_on=true,fpc_far=true,fpc_resume=true,fpc_prekeep_on=true,fpc_hide_weapons=true,fpc_trace=true;
unsigned fpc_grace_frames=2,fpc_blip_frames=2;
bool fpc_prekeep=false,fpc_previous_fp=false;
uint32_t fpc_prekeep_frame=0;
uintptr_t fpcont01_anchor_body(uintptr_t cc);
void fpcont01_anchor_note();void fpcont01_configure(const wchar_t* ini);
void fpcont01_sample_render();bool fpc_grace_follow(const kja_ja_block& j);
void fpc_prepare(kja_fpv08::Input& in,bool loading);
bool fpc_try_prekeep();void fpc_fail(const char* why,uintptr_t ret=0);
bool fpc_hide_k2_weapons();bool fpc_lease_read(kja_ja_block& j);

bool fpv08_keep_now();      // FPV08 keeps FP this frame
bool fpv08_gui_open();      // ... with a K2 GUI over the FP view
bool fpv08_fp_on();         // FP on for the logs: FPV01's on-edge state or an FPV08 keep
bool fpv08_far();           // the current interaction's K2 approach exceeds fpv08_approach_m
void fpv08_step(bool interacting,bool heal); // KjaFrame, right before fpv01_tick(); heal = C009-FIX B2 stuck-heal keep
bool fpv08_scripted_render(uintptr_t bp);   // KjaBeforeRender, scripted_barrier() branch, before fpv03_pause_render
bool fpv08_live_render(uintptr_t mod,uintptr_t camera); // KjaBeforeRender, ahead of the classic/INT04 lease/live paths
void fpv08_configure(const wchar_t* ini);   // initialize()
void fpv08_status();
// INT04 v004 (Claude 2026-10-06, c009 round 15): SUPERSEDES first_person_bridge_FPV01_v003.inl in the bridge (include exactly
// one; tests_FPV07_v002.cpp keeps v003). One change, in fpv01_boundary(): during an INT04 interaction LEASE
// (authority_INT04_v001.h: K2 runs the approach/native use with JA FOLLOWING the body, no script block) first person stays
// on: the lease's own terms (JA_FOLLOWING, owner K2, Live inactive) are not a first-person loss, so the body hide, the FP
// projection and the FP HUD are kept and the camera is JA's eye of the followed body (no K2-camera hand-off). Every other
// term (pause, GUI, scripts/dialogue, focus, death, stale/invalid JA block, Classic) releases exactly as v003.
// Review fix D4 (2026-10-06): only while JA really follows the leased body (KJA_JA_FOLLOWING, after the lease's first 2
// frames): otherwise the lease is a first-person loss as v003, and the bridge's lease camera releases too (same predicate).
// Included after HUD03, in the bridge namespace. Supersedes first_person_bridge_FPV01_v001.inl and v002 (include one).
// v003 (Claude integrator, C008A-FIX 2026-10-06, review director-items D1): the c007 blips were invalid-pose blips with a
// fresh block, so fpv01_boundary() now bridges an invalid pose for min(100 ms, hold_ms) with the last valid-pose block
// (kja_fpv07::PoseBridge in first_person_debounce_FPV07_v002.h, the Controller::tick rule) before the v001 freshness
// debounce. hold_ms 0 = c007 behaviour (no bridge, no hold). Edges: "FPV07 pose bridge begin/recovered/expired".
// FPV07 v001 (Claude 2026-10-06, c008 A4, defect D3): fpv01_boundary() debounces a JA-block stale blip through
// kja_fpv07::Debounce (first_person_debounce_FPV07_v001.h, included at file scope by the bridge). Every other FPV01
// term is unchanged and releases at once; a blip of under [kja] first_person_stale_hold_ms (default 250, max 250,
// 0 = the v001 behaviour) keeps the body hide, the HUD state and the FP projection; a longer one is a real loss and
// FPV01 restores exactly as before. The render path supplies the cached camera block for the same window
// (kja_handoff::Runtime::render_sample). Edges are logged from KjaFrame by fpv07_report(), never from render paths.
kja_fpv07::Debounce fpv07;
kja_fpv07::PoseBridge fpv07_pose; // v003: last valid-pose block (invalid-pose bridge, 100 ms)
kja_ja_block fpv07_block{};bool fpv07_have=false; // last whole JA block; a torn bounded read means "no new block"
// INT04 v004 review D4 predicate, same name and rule (the lease-frame term only where the Authority has a lease).
template<class A> bool fpv08_lease_follows_of(const A& a,const kja_ja_block& j){
    if constexpr(kja_fpv08::has_lease_frame<A>::value)return (j.flags&KJA_JA_FOLLOWING)!=0||output.frame-a.lease_frame<2u;
    else{(void)a;return (j.flags&KJA_JA_FOLLOWING)!=0;}
}
template<class A> bool fpv08_lease_now_of(const A& a){
    if constexpr(kja_fpv08::has_lease_now<A>::value)return a.lease_now();
    else{(void)a;return false;}
}
bool fpv01_lease_follows(const kja_ja_block& j){return fpv08_lease_follows_of(control,j);}
bool fpv08_lease_now(){return fpv08_lease_now_of(control);}
// INT04's lease term (v004 + D4), limited by FPV08 to an approach within fpv08_approach_m.
bool fpv08_lease_fp(const kja_ja_block& j){
    return fpv08_lease_now()&&control.combat_mode==KJA_COMBAT_ACTION&&fpv01_lease_follows(j)&&!fpv08_far();
}
// v004's boundary without the FP pause term: FPV01's own live first person (FPV08 uses it to see Live come back).
bool fpv01_live(){
    if(GetCurrentThreadId()!=game_thread)return false;
    if(!native_enabled||!shared){fpv07.reset();fpv07_pose.reset();return false;}
    __try{
        kja_ja_block j{};
        if(kja::read(shared->ja,j)){fpv07_block=j;fpv07_have=true;}
        else if(fpv07_have){j=fpv07_block;++fpv07.torn;}
        else return false;
        const auto s=kja_script::read();
        const auto srv=kja_cb_native::server();
        const auto pc=srv?kja_cb_native::creature(srv,s.player_id):0;
        const uint64_t clock=kja::now(),freq=kja::frequency();
        // INT04: a lease is not a first-person loss (see the header).
        const bool lease=fpv08_lease_fp(j); // INT04 lease (v004 + D4); FPV08: only for an approach within fpv08_approach_m
        if(lease||fpc_grace_follow(j))j.flags&=~uint32_t(KJA_JA_FOLLOWING);
        return kja_fpv07::boundary_bridged(fpv07,fpv07_pose,j,control.requested,control.active||lease,
            control.combat_mode==KJA_COMBAT_ACTION,output.player_owner==KJA_OWNER_JA||lease,host.foreground,host.paused,host.gui,
            kja_script_blocked(&output)||kja_script::reason(s,true)!=KJA_SCRIPT_NONE,
            pc&&kja_cb_native::hp(pc)>0,clock,freq);
    }__except(EXCEPTION_EXECUTE_HANDLER){fpv07.reset();fpv07_pose.reset();return false;}
}
// Review M2: a K2 GUI keep, then FPV04's FP pause, then the FPV08 keep, then FPV01's live boundary.
bool fpv01_boundary(){
    if(GetCurrentThreadId()!=game_thread)return false;
    if(!native_enabled||!shared){fpv07.reset();fpv07_pose.reset();return false;}
    return kja_fpv08::boundary((fpc_on&&fpc_prekeep&&fpc_prekeep_frame==frame)||fpv08_gui_open(),[]{return fpv03_paused();},fpv08_keep_now(),[]{return fpv01_live();})
        !=kja_fpv08::Source::none;
}
extern bool fpv01_render;
bool fpv01_hud_hidden(){return fpv01_render&&fpv01_boundary();}
// The bridge had no standalone aiming-reticle draw. Supply a small centre cross
// while suppressing the native target reticle with its containing HUD panel.
// External renderer overlays remain outside this draw transaction.
void fpv01_crosshair(){
    if(!wglGetCurrentContext())return;
    GLint viewport[4]{},mode=0;glGetIntegerv(GL_VIEWPORT,viewport);glGetIntegerv(GL_MATRIX_MODE,&mode);
    if(viewport[2]<=0||viewport[3]<=0)return;
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    using ActiveTex=void(APIENTRY*)(GLenum);
    const auto active=reinterpret_cast<ActiveTex>(wglGetProcAddress("glActiveTextureARB"));
    if(active){for(unsigned i=0;i<4;++i){active(0x84c0+i);glDisable(GL_TEXTURE_2D);}active(0x84c0);}
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,viewport[2],0,viewport[3],-1,1);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    glDisable(GL_DEPTH_TEST);glDisable(GL_LIGHTING);glDisable(GL_TEXTURE_2D);glDisable(GL_ALPHA_TEST);
    glDisable(GL_FOG);glDisable(GL_SCISSOR_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    const float x=viewport[2]*.5f,y=viewport[3]*.5f,s=std::clamp(viewport[3]/1080.f,.75f,1.5f);
    glLineWidth(1.5f);glColor4f(.8f,1.f,1.f,.9f*heat01_crosshair_alpha());glBegin(GL_LINES); // HEAT01 v001: 40 % while overheated
    glVertex2f(x-7*s,y);glVertex2f(x-3*s,y);glVertex2f(x+3*s,y);glVertex2f(x+7*s,y);
    glVertex2f(x,y-7*s);glVertex2f(x,y-3*s);glVertex2f(x,y+3*s);glVertex2f(x,y+7*s);glEnd();
    glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(mode);glPopAttrib();
}
#include "first_person_minimal_hud_FPV03_v001.inl"
void fpv01_overlay(uintptr_t mi,float dt){
    if(kja_fpv01::wants_hud()&&!fpv08_gui_open())fpv01_crosshair(); // FPV08: no crosshair over a K2 GUI
    if(!fpv08_gui_open())heat01_overlay(dt); // HEAT01 v001: heat arc right of the crosshair (first and third person; inert without heat01)
    // The director requires an always-present Force selector in first person.
    // Eligibility and cast execution remain owned by the existing Force adapter.
    hud03_overlay(mi,dt);
}
void fpv01_status(){
    fpv08_status();
    log("FPV01 hud_keep=%d hud_draws=%u hud_disabled=%d hud_faults=%u",
        int(kja_fpv01::hud.keep),kja_fpv01::hud.draws,int(kja_fpv01::hud.disabled),kja_fpv01::hud.faults);
    log("FPV07 hold_ms=%.0f on=%d holding=%d holds=%u recovered=%u expired=%u released=%u refused=%u torn=%u max_held_ms=%.1f",
        fpv07.hold_ms,int(fpv07.on),int(fpv07.holding),fpv07.holds,fpv07.recovered,fpv07.expired,fpv07.released,
        fpv07.refused,fpv07.torn,fpv07.max_held_ms);
    log("FPV07 pose_bridge episodes=%u recovered=%u expired=%u bridging=%d max_bridged_ms=%.1f last_errors=0x%x",
        fpv07_pose.episodes,fpv07_pose.recovered,fpv07_pose.refused,int(fpv07_pose.bridging),fpv07_pose.max_bridged_ms,
        fpv07_pose.last_errors);
}
// KjaFrame, right after fpv01_tick(): one line per FPV07 edge (blips are seconds apart; nothing logs per frame).
void fpv07_report(){
    static uint32_t holds=0,recovered=0,expired=0,released=0,pose_eps=0,pose_rec=0,pose_ref=0;
    if(fpv07_pose.episodes!=pose_eps){pose_eps=fpv07_pose.episodes;
        log("FPV07 pose bridge begin errors=0x%x episodes=%u (JA pose invalid on a fresh block; last valid pose held up to %.0f ms)",
            fpv07_pose.last_errors,fpv07_pose.episodes,std::min(kja_fpv07::pose_bridge_max_ms,fpv07.hold_ms));}
    if(fpv07_pose.recovered!=pose_rec){pose_rec=fpv07_pose.recovered;
        log("FPV07 pose bridge recovered bridged_ms=%.1f max_bridged_ms=%.1f (no FPV01 off/on)",fpv07_pose.last_bridged_ms,fpv07_pose.max_bridged_ms);}
    if(fpv07_pose.refused!=pose_ref){pose_ref=fpv07_pose.refused;
        log("FPV07 pose bridge expired bridged_ms=%.1f errors=0x%x -> FPV01 restores",fpv07_pose.last_bridged_ms,fpv07_pose.last_errors);}
    if(fpv07.holds!=holds){holds=fpv07.holds;
        log("FPV07 hold begin age=%.1fms hold_ms=%.0f (JA block stale; body hide, HUD and FP projection held)",fpv07.hold_age,fpv07.hold_ms);}
    if(fpv07.recovered!=recovered){recovered=fpv07.recovered;
        log("FPV07 hold recovered held_ms=%.1f max_held_ms=%.1f recovered=%u (no FPV01 off/on)",fpv07.last_held_ms,fpv07.max_held_ms,fpv07.recovered);}
    if(fpv07.expired!=expired){expired=fpv07.expired;
        log("FPV07 hold expired held_ms=%.1f age=%.1fms -> real loss, FPV01 restores",fpv07.last_held_ms,fpv07.last_age);}
    if(fpv07.released!=released){released=fpv07.released;
        log("FPV07 hold released held_ms=%.1f (a non-freshness FPV01 term or an invalid pose ended FP)",fpv07.last_held_ms);}
}

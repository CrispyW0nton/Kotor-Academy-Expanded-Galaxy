// GPL-2.0-only. Included by kja_game.cpp after its mapping/input state.
#include "../../../../protocol/kja_camera_core_CAM01_v001.h"
#include "kja_mesh_surface_game_MESHCOLL02_v001.h"
// CAM01 v002 = v001 + TOPSTAB13M v001 (Claude 2026-11-14). I (cvar kja_ridecam 1): while the player stands supported on a creature
// mesh in third person, the focus rises 0.4 m and the boom pitches 10 deg higher and 0.6 m longer, eased in and out over 0.4 s; the
// creature pull-out-of-mesh rule and every world check below run on the result unchanged. G: a stamped top-stab adds a 1.2 deg /
// 180 ms downward kick (third person only). First person is untouched.
// TOPSTAB13M v002 (review S1/S6): the 0.4 m focus lift is swept from the player focus (world + creature meshes, the same trace as the
// boom) and clamped to its free part, so a low ceiling never starts the eye in solid (no fov-0 export); camera_reframe logs on change.
#include "kja_topstab_core_TOPSTAB13M_v001.h"
int KJA_TopStabCgTime(){return cg.time;}
static float cameraRideCAM01=0.f;static bool cameraRideWasCAM01=false;static bool cameraLiftClampedCAM01=false,cameraReframeLoggedCAM01=false;
static bool CameraRideOnTS13(){static cvar_t* on=nullptr;if(!on){on=gi.cvar("kja_ridecam","1",0);
    gi.Printf("TOPSTAB13M ridecam config v001 enabled=%d focus_up_m=0.4 pitch_deg=10 extra_m=0.6 ease_s=0.4 kick_deg=1.2 kick_ms=180 third_person_only=1\n",on?on->integer:-1);}
    return on&&on->integer;}
static bool CameraStabCS13N(){static cvar_t* on=nullptr;static int logged=-2;if(!on)on=gi.cvar("kja_camstab","1",0);const int v=on?on->integer:0;if(v!=logged){logged=v;gi.Printf("CAMSTAB13N cam01 config v001 enabled=%d ack_reset=%d reframe=%s\n",v,v?0:1,v?"blend(2..10cm,8/s)":"switch(2cm)");}return v!=0;} /* CAMSTAB13N v001 (Claude 2026-11-14): kja_camstab 1 = a new K2 command alone no longer re-snaps the boom, and the mesh reframe blends in/out by the correction size instead of switching JA's aim at 2 cm (13m: 5-11 deg pitch/yaw steps on every walk/stop) */ static float cameraReframeWCS13N=0.f;static bool cameraReframeOnCS13N=false; static kja_cam::Boom cameraBoomCAM01;
static int cameraTimeCAM01=0;
static bool cameraThirdCAM01=false;
static uint32_t cameraCommandCAM01=0;
static kja_cam::V cameraEyeCAM01{};
// CLAUDEFIX12P v001 (Claude 2026-11-11): the 12o driven test had 111 Live drops in an hour. Each one: the eye point could not be pushed out of a creature mesh
// (MESHCOLL01 camera_eye_repair_refused / camera_eye_inside_mesh) -> CameraExportCAM01 returned false -> the packet carried fov 0 -> the bridge held the last
// pose 100 ms, then dropped Live for a frame (LIVEDROP) -> the host combat epoch changed twice -> every creature was released and re-seeded (+0.42 m each time),
// the mesh route retired (native_actor_retired) and standing support was lost. The rule of 2026-10-04 again: a creature may pull the camera in, it never
// invalidates the frame. Only world geometry may refuse the camera. Cvar kja_cam_mesh_strict 1 restores the 12o behaviour.
static bool CameraMeshStrictCF12P(){
    static cvar_t* strict=nullptr;
    if(!strict){strict=gi.cvar("kja_cam_mesh_strict","0",0);gi.Printf("CLAUDEFIX12P camera v001 strict=%d (0: a creature mesh may pull the camera in, it never invalidates the frame)\n",strict?strict->integer:-1);}
    return strict&&strict->integer&&!KJA_MeshCameraEscapeEnabled();
}
static float CameraTraceCAM01(kja_cam::V eye,kja_cam::V desired,float radius,bool& solid){
    const float scale=mapping.data->units_per_metre;
    vec3_t a={eye.x*scale,eye.y*scale,eye.z*scale},b={desired.x*scale,desired.y*scale,desired.z*scale};
    vec3_t lo={-radius*scale,-radius*scale,-radius*scale},hi={radius*scale,radius*scale,radius*scale};
    trace_t tr;
    // Claude 2026-10-04 (live): bodies made the camera export fail (fov=0) whenever an ENEMY01 NPC stood at saber
    // range, so K2 dropped Live control every other frame. Like JKA's own camera, collide with world geometry only.
    CG_CamFix13pTrace(&tr,a,lo,hi,b,cg.predicted_player_state.clientNum,MASK_SOLID|CONTENTS_PLAYERCLIP);
    // CLAUDEFIX12W (Claude 2026-11-11): standing on a rancor the creature's coarse body box enclosed the camera, the export failed 78 times in 10 s
    // (LIVEDROP fov=0) and K2 showed its own camera. A hit on a non-world, non-mover entity is re-traced against the world only; creatures are
    // handled by the mesh camera below.
    if(!KJA_CamFix13pWorldOnly()&&(tr.startsolid||tr.allsolid||tr.fraction<1)&&tr.entityNum>=0&&tr.entityNum<ENTITYNUM_WORLD&&cg_entities[tr.entityNum].currentState.eType!=ET_MOVER){
        trace_t world;cgi_CM_BoxTrace(&world,a,b,lo,hi,0,MASK_SOLID|CONTENTS_PLAYERCLIP);tr=world;}
    solid=tr.startsolid||tr.allsolid;float fraction=solid?0:tr.fraction;
    if(kja_duelcam13o::WorldOnly()){ // DUELCAM13O v001: duel exchange / ease-back: only world geometry clips the camera (actor meshes counted, not applied)
        float dcF=1;bool dcS=false;const float dcA[3]={eye.x,eye.y,eye.z},dcB[3]={desired.x,desired.y,desired.z};
        if(KJA_MeshCamera(0,dcA,dcB,radius,&dcF,&dcS)&&(dcS||dcF+.01f<fraction)){kja_duelcam13o::NoteSkip();if(KJA_CamFix13pWorldOnly())KJA_CamFix13pActorSkip();}
        return fraction;}
    // Query every admitted surface, including allies absent from K2 proxies.
    float allMeshFraction=1;bool allMeshSolid=false;
    const float allEye[3]={eye.x,eye.y,eye.z},allDesired[3]={desired.x,desired.y,desired.z};
    if(KJA_MeshCamera(0,allEye,allDesired,radius,&allMeshFraction,&allMeshSolid)){
        if(CameraMeshStrictCF12P())solid=solid||allMeshSolid; // CLAUDEFIX12P: a sweep that starts inside a mesh is ignored for this frame
        if(!allMeshSolid||CameraMeshStrictCF12P())fraction=std::min(fraction,allMeshFraction);
    }
    // Camera-only K2 proxies; never create damageable entities from these.
    for(uint32_t i=0;i<input.entity_count&&i<KJA_MAX_ENTITIES;++i){const auto& e=input.entities[i];
        if(e.kind!=KJA_ENT_CREATURE||!std::isfinite(e.radius_m)||!std::isfinite(e.height_m)||e.radius_m<=0||e.height_m<=0)continue;
        const kja_cam::V p={e.feet_k2.x,e.feet_k2.y,e.feet_k2.z};if(!kja_cam::finite(p))continue;
        float meshFraction=1;bool meshSolid=false;
        const float meshEye[3]={eye.x,eye.y,eye.z},meshDesired[3]={desired.x,desired.y,desired.z};
        if(KJA_MeshCamera(e.k2_object_id,meshEye,meshDesired,radius,&meshFraction,&meshSolid)){
            if(CameraMeshStrictCF12P())solid=solid||meshSolid; // CLAUDEFIX12P
            if(!meshSolid||CameraMeshStrictCF12P())fraction=std::min(fraction,meshFraction);
            continue;
        }
        if(kja_duelcam13o::ProxyPass())continue; // DUELCAM13O actors=2: K2 creature proxy boxes never pull the camera in during third-person combat
        bool inside=false;
        float pr=e.radius_m,ph=e.height_m;KJA_Cam02Proxy(pr,ph); // CAM02 v001: caps K2's 1 m x 3 m proxies while CAM02 acts
        const float f=kja_cam::sweep(eye,desired,{{p.x-pr,p.y-pr,p.z},{p.x+pr,p.y+pr,p.z+ph}},radius,inside);
        if(!inside){if(f<fraction)KJA_Cam02ProxyLimited();fraction=std::min(fraction,f);} // a creature may pull the camera in, never invalidate the frame
    }
    return fraction;
}
static bool CameraExportCAM01(kja_ja_block& out){
    if(!live||follow||input.combat_mode!=KJA_COMBAT_ACTION||kja_script_blocked(&input)){
        cameraBoomCAM01.reset();cameraTimeCAM01=0;return true;
    }
    if(input.entity_count>KJA_MAX_ENTITIES)return false;
    const float scale=mapping.data->units_per_metre;
    if(!std::isfinite(scale)||scale<=0)return false;
    // Render-interpolated origin, same as the feet in this packet. No second K2
    // interpolation or extrapolation can move the solved camera through a wall.
    kja_cam::V eye={cg_entities[0].lerpOrigin[0]/scale,cg_entities[0].lerpOrigin[1]/scale,
        (cg_entities[0].lerpOrigin[2]+cg.predicted_player_state.viewheight)/scale};
    kja_cam::V desired={out.cam_pos_k2.x,out.cam_pos_k2.y,out.cam_pos_k2.z};
    if(kja_droid_ja::active){
        const auto& d=kja_droid_ja::body;eye.z=out.feet_k2.z+d.eye;
        desired=eye;
        if(cg.renderingThirdPerson){desired.x-=out.cam_forward.x*d.back+out.cam_left.x*d.side;
            desired.y-=out.cam_forward.y*d.back+out.cam_left.y*d.side;
            desired.z-=out.cam_forward.z*d.back+out.cam_left.z*d.side;}
    }
    if(!kja_cam::finite(eye)||!kja_cam::finite(desired))return false;
    const bool third=cg.renderingThirdPerson!=0;
    const float dt=(cg.time-cameraTimeCAM01)*.001f;
    static unsigned freelookSerial02=0;const unsigned nextSerial02=KJA_FreeLook02Serial();
    const bool freelookReset02=nextSerial02!=freelookSerial02;freelookSerial02=nextSerial02;
    const bool reset=freelookReset02||cameraTimeCAM01==0||dt<0||dt>.25f||third!=cameraThirdCAM01
        ||(cameraCommandCAM01!=ack&&!CameraStabCS13N())||kja_cam::length(kja_cam::sub(eye,cameraEyeCAM01))>2; // CAMSTAB13N: an ack change alone keeps the boom (teleports reset through the 2 m eye jump)
    cameraTimeCAM01=cg.time;cameraThirdCAM01=third;cameraCommandCAM01=ack;cameraEyeCAM01=eye;
    // K2 uses 5 cm near plane. Cover its entire near-plane rectangle, including
    // very wide FOV, with a cube at least as large as JA's normal camera box.
    const float tx=std::tan(out.fov_x_deg*float(M_PI)/360),ty=std::tan(out.fov_y_deg*float(M_PI)/360);
    const float radius=std::max(4.f/scale,.05f*std::sqrt(1+tx*tx+ty*ty));
    { // TOPSTAB13M I: riding camera (third person, mesh support)
        const bool riding=third&&!kja_droid_ja::active&&CameraRideOnTS13()&&KJA_MeshRideView();
        cameraRideCAM01=reset&&!riding?0.f:kja_ts13::ride_weight(cameraRideCAM01,riding,dt>0&&dt<=.25f?dt:0.f,.4f);
        if(riding!=cameraRideWasCAM01){cameraRideWasCAM01=riding;gi.Printf("TOPSTAB13M ridecam riding=%d weight=%.2f\n",int(riding),cameraRideCAM01);}
        if(third&&cameraRideCAM01>0){const kja_ts13::V b0{desired.x-eye.x,desired.y-eye.y,desired.z-eye.z};
            const float want=.4f*kja_ts13::smooth(cameraRideCAM01);bool liftSolid=false; // v002 S1: sweep the lift, keep only its free part
            const float liftFraction=want>0?CameraTraceCAM01(eye,{eye.x,eye.y,eye.z+want},radius,liftSolid):1.f;
            const float lift=liftSolid?0.f:std::max(0.f,want*liftFraction-(liftFraction<1?.002f:0.f));const bool clamped=lift+.005f<want;
            if(clamped!=cameraLiftClampedCAM01){cameraLiftClampedCAM01=clamped;
                gi.Printf("TOPSTAB13M ridecam lift v002 clamped=%d want_m=%.3f kept_m=%.3f start_solid=%d\n",int(clamped),want,lift,int(liftSolid));}
            eye.z+=lift;const auto b1=kja_ts13::ride_boom(b0,cameraRideCAM01,10.f,.6f);
            desired={eye.x+b1.x,eye.y+b1.y,eye.z+b1.z};}
    }
    const kja_cam::V meshFocus=eye; // original player focus for a raised recovery camera
    float meshEye[3]={eye.x,eye.y,eye.z};
    if(!kja_duelcam13o::WorldOnly()&&!KJA_MeshCameraEye(meshEye,radius)&&CameraMeshStrictCF12P()){cameraBoomCAM01.reset();return false;} // CLAUDEFIX12P: a refused repair leaves the eye where it is
    eye={meshEye[0],meshEye[1],meshEye[2]};
    bool solid=false;const float fraction=CameraTraceCAM01(eye,desired,radius,solid);
    if(solid){cameraBoomCAM01.reset();return false;} // never accept an allsolid endpoint
    const auto delta=kja_cam::sub(desired,eye);const float distance=kja_cam::length(delta);
    const float safe=std::max(0.f,distance*fraction-(fraction<1?.002f:0));
    const float damped=third?cameraBoomCAM01.step(safe,dt,reset):safe;
    if(!third)cameraBoomCAM01.reset();
    auto final=kja_cam::add(eye,kja_cam::mul(delta,distance>1e-6f?damped/distance:0));
    if(KJA_MeshCameraEscapeEnabled()&&!kja_duelcam13o::WorldOnly()){ // DUELCAM13O: no actor-mesh endpoint resolve during a duel exchange
        const float focus[3]={eye.x,eye.y,eye.z};float endpoint[3]={final.x,final.y,final.z};
        if(KJA_MeshCameraResolve(focus,endpoint,radius)){
            final={endpoint[0],endpoint[1],endpoint[2]};
            // Retract immediately; the existing 8/s boom eases recovery outward.
            if(third)cameraBoomCAM01.distance=kja_cam::length(kja_cam::sub(final,eye));
        }
        // An unavailable mesh repair never cancels the exported frame.
    }
    // Revalidate the final cube, including changing creature bounds this frame.
    bool endpointSolid=false;CameraTraceCAM01(final,final,radius,endpointSolid);
    if(endpointSolid){cameraBoomCAM01.reset();return false;}
    bool reframed=false; // v002 S6
    if(third&&KJA_MeshRecoveryEnabled()){
        const auto original=kja_cam::sub(desired,meshFocus),actual=kja_cam::sub(final,meshFocus);
        const float square=original.x*original.x+original.y*original.y+original.z*original.z;
        const float along=square>1e-6f?(actual.x*original.x+actual.y*original.y+actual.z*original.z)/square:0;
        const auto off=kja_cam::sub(actual,kja_cam::mul(original,along));
        const float devCS13N=std::max(kja_cam::length(kja_cam::sub(eye,meshFocus)),kja_cam::length(off));float wantCS13N=std::min(1.f,std::max(0.f,(devCS13N-.02f)/.08f));if(cameraRideCAM01>0)wantCS13N=std::max(wantCS13N,kja_ts13::smooth(cameraRideCAM01));if(reset||!(dt>0&&dt<=.25f))cameraReframeWCS13N=wantCS13N;else cameraReframeWCS13N+=(wantCS13N-cameraReframeWCS13N)*(1.f-std::exp(-8.f*dt));if(cameraReframeWCS13N<.002f&&wantCS13N<=0.f)cameraReframeWCS13N=0.f;if(CameraStabCS13N()&&(cameraReframeWCS13N>0.f)!=cameraReframeOnCS13N){cameraReframeOnCS13N=cameraReframeWCS13N>0.f;gi.Printf("CAMSTAB13N reframe blend=%d dev_m=%.3f riding=%d\n",int(cameraReframeOnCS13N),devCS13N,int(cameraRideCAM01>0));} /* CAMSTAB13N: eased reframe weight */ if(CameraStabCS13N()?cameraReframeWCS13N>0.f:(kja_cam::length(kja_cam::sub(eye,meshFocus))>.02f||kja_cam::length(off)>.02f||cameraRideCAM01>0)){ // TOPSTAB13M I: aim at the raised focus; CAMSTAB13N: by weight
            auto forward=kja_cam::sub(meshFocus,final);const float length=kja_cam::length(forward);
            if(length>.02f){
                forward=kja_cam::mul(forward,1.f/length);kja_cam::V left={-forward.y,forward.x,0};
                if(kja_cam::length(left)<.001f)left={out.cam_left.x,out.cam_left.y,out.cam_left.z};
                const float dot=left.x*forward.x+left.y*forward.y+left.z*forward.z;left=kja_cam::sub(left,kja_cam::mul(forward,dot));
                const float width=kja_cam::length(left);
                if(width>.001f){left=kja_cam::mul(left,1.f/width);const kja_cam::V up={forward.y*left.z-forward.z*left.y,forward.z*left.x-forward.x*left.z,forward.x*left.y-forward.y*left.x};
                    kja_cam::V fCS13N=forward,lCS13N=left,uCS13N=up;if(CameraStabCS13N()&&cameraReframeWCS13N<1.f){const float w=cameraReframeWCS13N;kja_cam::V f={out.cam_forward.x+(forward.x-out.cam_forward.x)*w,out.cam_forward.y+(forward.y-out.cam_forward.y)*w,out.cam_forward.z+(forward.z-out.cam_forward.z)*w};const float fl=kja_cam::length(f);if(fl>.001f){f=kja_cam::mul(f,1.f/fl);kja_cam::V l={out.cam_left.x+(left.x-out.cam_left.x)*w,out.cam_left.y+(left.y-out.cam_left.y)*w,out.cam_left.z+(left.z-out.cam_left.z)*w};l=kja_cam::sub(l,kja_cam::mul(f,l.x*f.x+l.y*f.y+l.z*f.z));const float lw=kja_cam::length(l);if(lw>.001f){l=kja_cam::mul(l,1.f/lw);fCS13N=f;lCS13N=l;uCS13N={f.y*l.z-f.z*l.y,f.z*l.x-f.x*l.z,f.x*l.y-f.y*l.x};}}} /* CAMSTAB13N: JA aim -> reframe aim by weight */ out.cam_forward={fCS13N.x,fCS13N.y,fCS13N.z};out.cam_left={lCS13N.x,lCS13N.y,lCS13N.z};out.cam_up={uCS13N.x,uCS13N.y,uCS13N.z};
                    static int reframeNext=0;if(!cameraReframeLoggedCAM01&&cg.time>=reframeNext){cameraReframeLoggedCAM01=true;reframeNext=cg.time+1000;gi.Printf("MESHCOLLF camera_reframe v002 focus=player smoothing_hz=8 world_checked=1 riding=%d\n",int(cameraRideCAM01>0));} // v002 S6: on change
                    reframed=true;
                }
            }
        }
    }
    if(!reframed)cameraReframeLoggedCAM01=false; // the next reframe logs again
    if(third){const float kick=KJA_TopStabKickDeg(); // TOPSTAB13M G: pitch down about cam_left, orientation only
        if(kick>0){const float r=kick*float(M_PI)/180.f,c=std::cos(r),s=std::sin(r);const auto f0=out.cam_forward,u0=out.cam_up;
            out.cam_forward={f0.x*c-u0.x*s,f0.y*c-u0.y*s,f0.z*c-u0.z*s};out.cam_up={u0.x*c+f0.x*s,u0.y*c+f0.y*s,u0.z*c+f0.z*s};}}
    out.cam_pos_k2={final.x,final.y,final.z};return true;
}

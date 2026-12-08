//  GPL-2.0-only. FREELOOK02 game side: gi cvars are the existing engine/DLL import boundary.
namespace kja_freelook_game02 {
static bool loaded=false,enabled=true,valid=false,held=false,lastHeld=false,lastAllowed=false;
static uint32_t epoch=uint32_t(kja::now())|1u,identity=0,serial=0,lastPacket=0;
static int lastTime=-1;static float yaw=0,pitch=0;static vec3_t lastOrigin={0,0,0},aimAngles={0,0,0};
static void mix(uint32_t& h,uint32_t x){h=(h^x)*16777619u;}
}
void KJA_FreeLook02Frame(){
    using namespace kja_freelook_game02;
    static ULONGLONG next_profile=0;
    if(!loaded||kja_cam02_ja::profile_arrived(next_profile)){
        char ini[MAX_OSPATH]="";kja_cam02_ja::IniPath(ini,sizeof(ini));
        next_profile=kja_cam02_ja::readable_profile(ini)?0:GetTickCount64()+2000;
        enabled=kja_cam02_ja::Key(ini,"fp_polish_freelook",1,1)!=0;
        loaded=true;
        gi.Printf("FREELOOK02 config v001 enabled=%d ini=%s return_ms=120 pitch_deg=80 camera_collision=CAM01 aim=body\n",int(enabled),ini);
    }
    kja_loadout e{};kja_get_loadout(&input,&e);
    uint32_t id=2166136261u;mix(id,e.player_id);mix(id,e.revision);mix(id,uint32_t(cg.renderingThirdPerson));
    mix(id,uint32_t(g_entities[0].s.modelindex));mix(id,ack);mix(id,kja_get_script(&input).epoch);
    char mod[64]{};gi.Cvar_VariableStringBuffer("kja_modrt_epoch",mod,sizeof(mod));mix(id,uint32_t(strtoul(mod,nullptr,10)));
    const bool configured=enabled&&mdcam13s1_ja::freelook();
    static int published=-1;
    if(published!=int(configured)){published=int(configured);gi.cvar_set("kja_freelook02_enabled",configured?"1":"0");}
    const bool allowed=configured&&KJA_GameEnabled()&&live&&!follow&&!frozen&&kja::live(input)&&!kja_script_blocked(&input)
        &&input.combat_mode==KJA_COMBAT_ACTION&&g_entities[0].client&&g_entities[0].health>0
        &&!KJA_NpcHeld(&g_entities[0])&&!kja_handoff_ja::moving()&&!kja_droid_ja::active;
    vec3_t d;VectorSubtract(cg_entities[0].lerpOrigin,lastOrigin,d);
    const bool boundary=id!=identity||allowed!=lastAllowed||cg.time<lastTime||input.frame<lastPacket
        ||cg.thisFrameTeleport||(allowed&&mapping.data&&lastTime>=0&&VectorLength(d)>mapping.data->units_per_metre*2);
    if(boundary){++epoch;++serial;yaw=pitch=0;held=false;}
    identity=id;lastAllowed=allowed;lastTime=cg.time;lastPacket=input.frame;VectorCopy(cg_entities[0].lerpOrigin,lastOrigin);
    const uint64_t now=kja::now(),freq=kja::frequency();
    char gate[96];Com_sprintf(gate,sizeof(gate),"%d %u %llu",allowed?1:0,epoch,static_cast<unsigned long long>(now));
    gi.cvar_set("kja_freelook02_gate",gate);
    char sample[160]{};gi.Cvar_VariableStringBuffer("kja_freelook02_sample",sample,sizeof(sample));
    unsigned version=0,token=0,episode=0;unsigned long long qpc=0;int down=0;float y=0,p=0;
    valid=allowed&&sscanf(sample,"%u %u %llu %u %d %f %f",&version,&token,&qpc,&episode,&down,&y,&p)==7
        &&version==1&&token==epoch&&qpc&&qpc<=now&&now-qpc<=freq/4&&std::isfinite(y)&&std::isfinite(p)
        &&fabs(y)<=180.01f&&fabs(p)<=80.01f;
    if(valid){yaw=y;pitch=p;held=down!=0;}else{yaw=pitch=0;held=false;}
    static unsigned previousEpisode=0;
    if(episode!=previousEpisode){previousEpisode=episode;++serial;}
    if(held!=lastHeld){lastHeld=held;gi.Printf("FREELOOK02 %s v001 epoch=%u first=%d aim=preserved\n",held?"enter":"leave",epoch,int(!cg.renderingThirdPerson));}
}
bool KJA_FreeLook02Angles(vec3_t angles){
    using namespace kja_freelook_game02;if(!valid||(!held&&yaw==0&&pitch==0))return false;
    if(!cg.renderingThirdPerson)VectorCopy(angles,aimAngles);
    const float offset=cg.renderingThirdPerson?yaw:std::clamp(yaw,-55.f,55.f);
    angles[YAW]=AngleNormalize180(angles[YAW]+offset);
    angles[PITCH]=std::clamp(angles[PITCH]+pitch,cg.renderingThirdPerson?-80.f:-65.f,cg.renderingThirdPerson?80.f:35.f);return held||yaw!=0||pitch!=0;
}
bool KJA_FreeLook02Aim(vec3_t angles){
    using namespace kja_freelook_game02;
    if(!valid||cg.renderingThirdPerson||(!held&&yaw==0&&pitch==0))return false;
    VectorCopy(aimAngles,angles);return true;
}
unsigned KJA_FreeLook02Serial(){return kja_freelook_game02::serial;}

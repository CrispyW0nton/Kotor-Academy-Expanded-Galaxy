// GPL-2.0-only. MDCAM13S1 original JA fallback camera adapters.
#pragma once
namespace mdcam13s1_ja {
static bool loaded=false;static cvar_t *freeOn=nullptr,*presetOn=nullptr,*aimOn=nullptr,*duelOn=nullptr,*height=nullptr,*side=nullptr;
static int ini(const char* name,int def){
    char path[MAX_OSPATH]{},text[32]{};gi.Cvar_VariableStringBuffer("kja_modules_ini",path,sizeof(path));
    char* a=strrchr(path,'\\');char* b=strrchr(path,'/');if(b&&(!a||b>a))a=b;if(!a)return def;
    Q_strncpyz(a+1,"kja_bridge.ini",int(sizeof(path)-(a+1-path)));
    GetPrivateProfileStringA("kja",name,"",text,sizeof(text),path);return text[0]?atoi(text):def;
}
static ULONGLONG retry_profile=0;
static cvar_t* flag(const char* key){char name[96],value[16];Com_sprintf(name,sizeof(name),"kja_%s",key);const int fallback=ini(key,-1);
    value[0]=0;if(fallback!=-1)Com_sprintf(value,sizeof(value),"%d",fallback);
    auto v=gi.cvar(name,value,0);
    if(!v->string[0] && value[0])gi.cvar_set(name,value);
    if(!v->string[0])retry_profile=GetTickCount64()+2000;
    return v;}
static void load(){
    if(loaded&&(!retry_profile||GetTickCount64()<retry_profile))return;
    const bool first=!loaded;
    loaded=true;retry_profile=0;
    freeOn=flag("md13s1_freelook");presetOn=flag("md13s1_camera_presets");aimOn=flag("md13s1_shoulder_aim");duelOn=flag("md13s1_duelcam");
    height=gi.cvar("kja_mdcam13s1_height_cm","0",0);side=gi.cvar("kja_mdcam13s1_shoulder_cm","0",0);
    if(first)gi.Printf("MDCAM13S1 JA config freelook=%d presets=%d aim=%d duel=%d FP_yaw=55 FP_pitch=-65..35 neck=bridge_full_body_hide\n",freeOn->integer,presetOn->integer,aimOn->integer,duelOn->integer);
}
static bool mdcam13s1_key(const uint32_t (&k)[8],unsigned d){return d<256&&(k[d>>5]&(1u<<(d&31)))!=0;}  // Claude 13u fix #4: kja::bit was never defined
static bool freelook(){load();return freeOn->integer!=0;}
static bool duel(){load();return duelOn->integer!=0;}
static bool aiming(){load();return aimOn->integer&&mdcam13s1_key(input.keys_down,0x57)&&!mdcam13s1_key(input.keys_down,0x38)&&!mdcam13s1_key(input.keys_down,0xb8);}
static void profile(float& range,float& vert,float& shoulder){load();
    if(aiming()){range=1.65f*36.f;vert+=.10f*36.f;shoulder=.45f*36.f;}
    else if(presetOn->integer){vert+=std::clamp(std::isfinite(height->value)?height->value:0.f,-20.f,60.f)*.36f;
        shoulder=std::clamp(std::isfinite(side->value)?side->value:0.f,-45.f,45.f)*.36f;}
}
}

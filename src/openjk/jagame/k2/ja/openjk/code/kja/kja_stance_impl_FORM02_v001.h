//  GPL-2.0-only. Local-player native PMove stance selection, no animation pins.
#include "kja_stance_FORM01_v001.h"
#include <cstdio>
static cvar_t* stanceEnabled=nullptr;
static int stanceAsset=-1,stanceFrames=0;
static unsigned stanceMasks[7]{};
static int stancePhase=0,stanceUntil=0,stanceTarget=-1,stancePrevious=-1;
static unsigned FORM01Crc(const unsigned char* p,long n){unsigned c=~0u;while(n--){c^=*p++;for(int k=0;k<8;++k)c=(c>>1)^(0xedb88320u&(0u-(c&1)));}return ~c;}
static bool FORM01Available(gentity_t* ent,unsigned form,int style,bool rightSingle) {
    if(style!=SS_STAFF&&style!=SS_DUAL&&!rightSingle)return false; // Right-handed clips only
    if(!stanceEnabled)stanceEnabled=gi.cvar("kja_stances","1",0);
    if(!stanceEnabled->integer||form<258||form>264)return false;
    if(stanceAsset<0) {
        stanceAsset=0;void* meta=nullptr;long bytes=gi.FS_ReadFile("kja_form_asset.txt",&meta);
        unsigned schema=0,crc=0;int count=0;
        if(meta&&bytes>0&&bytes<256) {
            char s[256]{};memcpy(s,meta,bytes);
            count=sscanf(s,"FORM01 %u %u %d %u %u %u %u %u %u %u",&schema,&crc,&stanceFrames,
                &stanceMasks[0],&stanceMasks[1],&stanceMasks[2],&stanceMasks[3],&stanceMasks[4],&stanceMasks[5],&stanceMasks[6]);
        }
        if(meta)gi.FS_FreeFile(meta);
        void* gla=nullptr;long n=gi.FS_ReadFile("models/players/_humanoid/_humanoid.gla",&gla);
        if(count==10&&schema==0x5ad5fe9fu&&stanceFrames>=21376&&gla&&n>100) {
            const unsigned char* b=(const unsigned char*)gla;
            int actualFrames=0,bones=0;memcpy(&actualFrames,b+76,4);memcpy(&bones,b+84,4);
            stanceAsset=actualFrames==stanceFrames&&bones==53&&FORM01Crc(b,n)==crc;
        }
        if(gla)gi.FS_FreeFile(gla);
        gi.Printf("KJA FORM01 asset=%d crc=%08x frames=%d\n",stanceAsset,crc,stanceFrames);
    }
    const unsigned bit=style==SS_STAFF?2:style==SS_DUAL?4:1;
    if(!stanceAsset||!(stanceMasks[form-258]&bit))return false;
    int ix=ent->client->clientInfo.animFileIndex;
    if(ix<0||ix>=level.numKnownAnimFileSets)return false;
    const animation_t* a=level.knownAnimFileSets[ix].animations;
    const int loop=FORM01Loop(form,style);
    for(int p=-1;p<=1;++p) {
        const animation_t& v=a[loop+p];
        if(v.firstFrame<0||(p==0?(v.numFrames!=72&&v.numFrames!=1):(v.numFrames!=1&&(v.numFrames<6||v.numFrames>51)))||v.firstFrame>stanceFrames-v.numFrames
            ||v.loopFrames!=(p==0?0:-1)||v.frameLerp!=(p==0?42:40))return false;
    }
    return true;
}
// Validated CFG controls entry/exit duration; ordinary 6-frame clips remain 200 ms.
static int STANCE01Duration(gentity_t* ent,int animation) {
    const int ix=ent->client->clientInfo.animFileIndex;
    if(ix<0||ix>=level.numKnownAnimFileSets||animation<0)return 200;
    const animation_t& a=level.knownAnimFileSets[ix].animations[animation];
    if(a.numFrames<6||a.numFrames>51||a.frameLerp!=40||a.loopFrames!=-1)return 200;
    return (a.numFrames-1)*a.frameLerp;
}
static int FORM01Ready(gentity_t* ent,int fallback,unsigned form,int style,bool changed,bool,bool safe,bool rightSingle) {
    playerState_t& ps=ent->client->ps;
    bool available=FORM01Available(ent,form,style,rightSingle);int target=available?FORM01Loop(form,style):-1;
    // Selection diagnostics only; no form, balance or playback changes.
    static unsigned loggedForm=~0u;static int loggedTarget=-2,loggedStyle=-1;
    if(loggedForm!=form||loggedTarget!=target||loggedStyle!=style) {
        gi.Printf("KJA FORM02 requested=%u stance=%u style=%d loop=%d custom=%d\n",
            form,target>=0?form:0u,style,target,int(available));
        loggedForm=form;loggedTarget=target;loggedStyle=style;
    }
    bool stationary=safe&&ps.groundEntityNum!=ENTITYNUM_NONE&&!(ps.pm_flags&PMF_DUCKED)
        &&VectorLengthSquared(ps.velocity)<1&&ps.SaberActive();
    if(!available||changed||!stationary){stancePhase=0;stanceTarget=target;stancePrevious=target;return target>=0?target:fallback;}
    // During OUT coalesce the destination; never restart the source OUT.
    // During IN finish that entry before beginning another form change.
    if(stancePhase==1)stanceTarget=target;
    if(target!=stanceTarget && stancePhase!=2) {
        int old=stanceTarget;stanceTarget=target;
        if(old>=0){stancePrevious=old;stancePhase=1;stanceUntil=level.time+STANCE01Duration(ent,old+1);}
        else if(target>=0){stancePhase=2;stanceUntil=level.time+STANCE01Duration(ent,target-1);}
        else stancePhase=0;
        gi.Printf("KJA FORM01 slot form=%u style=%d loop=%d phase=%d\n",form,style,target,stancePhase);
    }
    if(stancePhase&&level.time>=stanceUntil){if(stancePhase==1&&stanceTarget>=0){stancePhase=2;stanceUntil=level.time+STANCE01Duration(ent,stanceTarget-1);}else stancePhase=0;}
    if(stancePhase==1)return stancePrevious+1;
    if(stancePhase==2)return stanceTarget-1;
    return stanceTarget>=0?stanceTarget:fallback;
}

//  GPL-2.0-only. Include after g_local.h and kja_fcast_FCAST01_v001.h.
#pragma once
namespace kja_cast_guard {
// Directional successful defense only. Broken parry / attack bounce never qualify.
inline bool incidental(int blocked) {
    switch(blocked){case BLOCKED_UPPER_RIGHT:case BLOCKED_UPPER_LEFT:case BLOCKED_LOWER_RIGHT:
    case BLOCKED_LOWER_LEFT:case BLOCKED_TOP:case BLOCKED_UPPER_RIGHT_PROJ:case BLOCKED_UPPER_LEFT_PROJ:
    case BLOCKED_LOWER_RIGHT_PROJ:case BLOCKED_LOWER_LEFT_PROJ:case BLOCKED_TOP_PROJ:return true;
    default:return false;}
}
// Matches PM_SaberBlocking's pending melee promotion before that function runs.
// A stored nonprojectile override is also an explicit stock move, not incidental presentation.
template<class PS> inline bool pending_melee(const PS& ps){
    const int blocked=ps.saberBlocked;
    if(blocked==BLOCKED_PARRY_BROKEN||blocked==BLOCKED_ATK_BOUNCE)return true;
    if(!blocked||(blocked>=BLOCKED_UPPER_RIGHT_PROJ&&blocked<=BLOCKED_TOP_PROJ))return false;
    return (ps.saberMove>LS_PUTAWAY&&ps.saberMove<=LS_A_BL2TR&&blocked!=BLOCKED_PARRY_BROKEN)
        ||(incidental(blocked)&&ps.saberBounceMove!=LS_NONE);
}
struct State {
    bool active=false,interrupted=false,waitingClear=false;int gesture=kja_fcast::G_PUSH;
    uint32_t actor=0,spell=0xfffu,episode=0,epoch=0;unsigned logged=0;
    // Local presentation episode/epoch, NOT a native Force token or the saber-throw sequence.
    void revoke(){if(active)++epoch;active=false;interrupted=true;waitingClear=true;}
    // Read-side validation never starts an episode or consumes the normal falling-edge release.
    bool observe(bool window,bool eligible,uint32_t who,uint32_t row){
        if(!eligible){revoke();return false;}
        if(!window){waitingClear=false;return false;}
        if(active&&(actor!=who||spell!=row)){revoke();return false;}
        return active&&!waitingClear&&!interrupted;
    }
    bool update(bool window,bool eligible,bool hard,uint32_t who,uint32_t row,int kind) {
        observe(window,eligible,who,row);
        if(!eligible)return false;
        if(!window){active=false;interrupted=false;return false;}
        if(waitingClear)return false;
        const bool begin=!active;
        if(begin){if(actor!=who)++epoch;actor=who;spell=row;gesture=kind;++episode;logged=0;interrupted=false;}
        active=true;if(hard)interrupted=true;return begin&&!interrupted;
    }
    template<class PS> bool protects(const PS& ps,bool eligible,bool hard) {
        if(!eligible||hard||pending_melee(ps))interrupted=true;
        if(!active||interrupted)return false;
        const int hold=kja_fcast::hold_anim(gesture);
        // One-shot push/self protect their actual gesture duration, not the whole effect duration.
        return (ps.torsoAnim==kja_fcast::start_anim(gesture)|| (hold&&ps.torsoAnim==hold))
            &&(ps.torsoAnimTimer>0||hold!=0);
    }
    template<class PS> bool consume(PS& ps,bool eligible,bool hard) {
        if(pending_melee(ps)){interrupted=true;return false;}
        if(!incidental(ps.saberBlocked)||!protects(ps,eligible,hard))return false;
        ps.saberBlocked=BLOCKED_NONE;ps.saberBounceMove=LS_NONE;return true;
    }
};
}

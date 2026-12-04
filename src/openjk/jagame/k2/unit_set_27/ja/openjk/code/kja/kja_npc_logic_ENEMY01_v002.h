// GPL-2.0-only. ENEMY01 v002, JA side: pure decision logic (no game headers, no Windows).
// Consumed by kja_npc_ENEMY01_v002.cpp and kja_combat_impl_CB01_v001.cpp. Design: research/claude_wf_v007/
// ENEMY01_DESIGN_v002.md sections 3.2 (follower), 4.4 (combat v4 conventions), 6.4 (presentation), 6.5 (kicks),
// 6.7 (effects) and 6.8 (Force leases).
//
// Authority model (PROGRAM.md "Combat authority", director 2026-10-04): JKA's natural saber defence is real for
// owned NPCs and the player. A swing JA blocks never becomes a contact and is never rolled. Every contact that gets
// through is rolled once by K2's d20 in both directions; JA only presents the verdict.
#pragma once
#include <cstdint>
#include <cstring>
#include "kja_npc_shared_ENEMY01_v002.h"
#include "kja_stun_STUN01_v001.h"
#include "kja_verdict_CB02_v001.h"

namespace kja_npc_logic {

// ---- Verdict transport --------------------------------------------------------------------------------------
// CB02's VerdictCursor skips KJA_CB_VF_INCOMING (old JA behaviour). This cursor returns every verdict of this
// producer session, in ring order, both directions. sync() is CB02's rule unchanged.
struct VerdictCursorAll {
    uint32_t epoch=0,seen=0,lost=0;
    bool sync(const kja_cb_k2& k){
        if(epoch!=k.host_epoch){epoch=k.host_epoch;seen=k.verdict_head;lost=0;return true;}
        const uint32_t n=k.verdict_head-seen;
        if(n>=0x80000000u){seen=k.verdict_head;return true;}
        if(n>KJA_CB_VERDICTS){lost+=n-KJA_CB_VERDICTS;seen=k.verdict_head-KJA_CB_VERDICTS;}
        return false;
    }
    bool next(const kja_cb_k2& k,uint32_t session,kja_cb_verdict& v){
        while(seen!=k.verdict_head){
            v=k.verdicts[seen%KJA_CB_VERDICTS];++seen;
            if(v.ordinal==seen&&v.host_epoch==epoch&&v.producer_session==session)return true;
        }
        return false;
    }
};
// Routing (design 4.4): IN when K2 flagged it, or when the attacker is not the player. A REJECTED verdict carries
// no flags (build_verdict copies flags only for ROLLED), so the attacker test is what routes an old K2's rejections.
inline bool incoming(const kja_cb_verdict& v,uint32_t player){return (v.flags&KJA_CB_VF_INCOMING)!=0||v.attacker!=player;}
inline bool kick(const kja_cb_verdict& v){return v.hand==KJA_NPC_HAND_KICK;}
inline bool rolled(const kja_cb_verdict& v){return v.status==KJA_CB_VS_ROLLED;}
inline bool hit(const kja_cb_verdict& v){return rolled(v)&&v.result>=KJA_CB_HIT&&v.result<=KJA_CB_AUTO;}
inline bool miss(const kja_cb_verdict& v){return rolled(v)&&v.result==KJA_CB_MISS;}
// Natural 1, or a miss by at least the knock margin, presents as a knockaway (CB02 rule, same numbers).
inline bool knock(const kja_cb_verdict& v,int margin){
    return miss(v)&&(v.natural==1||int(v.defense)-(int(v.natural)+int(v.bonus))>=margin);
}

// ---- Presentation plans (design 6.4 table) ---------------------------------------------------------------------
// IN: an owned NPC's contact on the player was rolled by K2.
enum InPlan { InNone=0, InPain01, InParry, InBounce, InGlance };
struct In { InPlan plan=InNone; bool knock=false; };
inline In plan_in(const kja_cb_verdict& v,bool inParry,bool playerFree,bool playerLit,int margin){
    In r;
    if(!rolled(v))return r;                       // REJECTED/DRY/NATIVE_REJECT/FAULT: a harmless whiff
    if(hit(v)){r.plan=InPain01;return r;}         // no forced clip: K2 HP loss -> reaction_sequence -> PAIN01
    if(!miss(v))return r;
    if(!playerLit){r.plan=InGlance;return r;}     // JA lit state decides, not K2's BLADE_DEFENDER
    r.knock=knock(v,margin);
    r.plan=inParry&&playerFree?InParry:InBounce;  // busy player: NPC bounce + block sound only, input never eaten
    return r;
}
inline const char* in_name(InPlan p){
    switch(p){case InPain01:return "pain01";case InParry:return "parry";case InBounce:return "bounce";
    case InGlance:return "glance";default:return "none";}
}
// OUT: the player's contact on an owned NPC was rolled by K2.
enum OutPlan { OutNone=0, OutPain, OutParry, OutBounce, OutGlance };
struct Out { OutPlan plan=OutNone; bool knock=false; };
inline Out plan_out(const kja_cb_verdict& v,bool defenderFree,bool defenderLit,int margin){
    Out r;
    if(!rolled(v))return r;
    if(hit(v)){r.plan=OutPain;return r;}          // GEntity_PainFunc: NPC_Jedi_Pain picks the JKA reaction
    if(!miss(v))return r;
    if(!defenderLit){r.plan=OutGlance;return r;}
    r.knock=knock(v,margin);
    r.plan=defenderFree?OutParry:OutBounce;
    return r;
}
inline const char* out_name(OutPlan p){
    switch(p){case OutPain:return "pain";case OutParry:return "parry";case OutBounce:return "bounce";
    case OutGlance:return "glance";default:return "none";}
}

// ---- Kicks (design 6.5) -----------------------------------------------------------------------------------------
enum KickBranch { KickPlain=0, KickHilt=1, KickGetup=2 };
enum KickPlan { KickNone=0, KickApply, KickStagger };
inline KickPlan plan_kick(const kja_cb_verdict& v,bool staggerOnMiss){
    if(hit(v))return KickApply;                  // the stored stock branch, exactly once
    if(miss(v))return staggerOnMiss?KickStagger:KickNone;
    return KickNone;                             // REJECTED (old K2 rejects hand>1) / FAULT: no knockdown
}

// ---- Follower (design 3.2) --------------------------------------------------------------------------------------
inline bool wants(uint32_t state){return state==KJA_NPC_GRANTING||state==KJA_NPC_OWNED||state==KJA_NPC_HOLD;}
enum Follow { FollowRelease=0, FollowSpawn, FollowKeep };
// A grant is acted on when its {id, generation, epoch} differs from what the slot acts on (any epoch change).
inline Follow follow(const kja_npc_grant& g,uint32_t id,uint32_t generation,uint32_t epoch){
    if(!wants(g.state))return FollowRelease;
    if(g.owner_epoch!=epoch||g.object_id!=id||g.generation!=generation)return FollowSpawn;
    return FollowKeep;
}
// JKA templates allowed for owned NPCs. No "kyle": the CLASS_KYLE Force Pull disarm (wp_saber.cpp ~9479) ignores
// SFL_NOT_DISARMABLE. The name must be NUL-terminated inside the 16-byte field.
inline bool template_ok(const char* t){
    if(!t||!memchr(t,0,KJA_NPC_TYPE_LEN)||!t[0])return false;
    static const char* const troopers[]={"stormtrooper","imperial","rodian","weequay","assassin_droid"};
    for(const char* name:troopers){size_t i=0;while(name[i]&&t[i]){char c=t[i];if(c>='A'&&c<='Z')c+=32;if(c!=name[i])break;++i;}
        if(!name[i]&&!t[i])return true;}
    static const char* const prefixes[]={"reborn","jedi","tavion","desann","alora","rosh"};
    for(const char* p:prefixes){
        size_t i=0;
        for(;p[i];++i){char c=t[i];if(c>='A'&&c<='Z')c=char(c-'A'+'a');if(c!=p[i])break;}
        if(!p[i]){
            for(size_t j=0;t[j];++j){const char c=t[j];
                if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'))return false;}
            return true;
        }
    }
    return false;
}

// ---- Effects follower (design 6.7) ------------------------------------------------------------------------------
inline uint32_t rose(uint32_t now,uint32_t before){return now&~before;}
inline bool held(uint32_t effects){return kja_stun::held(effects);}

// ---- Force (design 6.8) -----------------------------------------------------------------------------------------
// JA FP_* indices (q_shared.h:736-762). Kept here so the pure header needs no game include.
enum { FpHeal=0, FpLevitation, FpSpeed, FpPush, FpPull, FpTelepathy, FpGrip, FpLightning, FpSaberThrow,
       FpSaberDefense, FpSaberOffense, FpRage, FpProtect, FpAbsorb, FpDrain, FpSee, FpCount };
static_assert(FpCount==KJA_NPC_FORCE_POWERS,"grant force_level[] indexes JA FP_*");
inline bool self_power(int p){return p==FpHeal||p==FpSpeed||p==FpRage||p==FpProtect||p==FpAbsorb||p==FpSee;}
inline bool terminal_status(uint16_t s){
    return s==KJA_NPC_C_REFUSED_UNKNOWN||s==KJA_NPC_C_REFUSED_FP||s==KJA_NPC_C_REFUSED_RANGE
        ||s==KJA_NPC_C_REFUSED_STATE||s==KJA_NPC_C_TIMEOUT||s==KJA_NPC_C_FAULT||s==KJA_NPC_C_CANCELLED
        ||s==KJA_NPC_C_DONE;
}
inline bool refused_status(uint16_t s){return terminal_status(s)&&s!=KJA_NPC_C_DONE;}
// One outstanding request per slot; a refused power waits out its cooldown; a STARTED lease lets exactly that
// power through WP_ForcePowerUsable until it is consumed by WP_ForcePowerStart or expires.
struct ForceGate {
    uint32_t sequence=0;          // outstanding request (0 = none)
    int power=-1;                 // its FP_*
    int requestedAt=0;            // level.time
    bool started=false;
    uint32_t spell=0xffffffffu;   // K2 spell chosen (from STARTED)
    int leasePower=-1,leaseUntil=0;
    int cooldownUntil[FpCount]={};
    bool may_request(int p,int now) const {return !sequence&&p>=0&&p<FpCount&&now>=cooldownUntil[p];}
    bool leased(int p,int now) const {return leasePower==p&&now<=leaseUntil;}
    void lease(int p,int now,int ms){leasePower=p;leaseUntil=now+ms;}
    void consume(int p){if(leasePower==p){leasePower=-1;leaseUntil=0;}}
    void close(int now,int cooldownMs){if(power>=0&&power<FpCount)cooldownUntil[power]=now+cooldownMs;
        sequence=0;power=-1;started=false;spell=0xffffffffu;}
};
}

//  GPL-2.0-only. Include after g_local.h/wp_saber.h and the combat wire header.
#pragma once
extern qboolean PM_SaberInAttack(int);
extern saberMoveName_t PM_SaberBounceForAttack(int);
extern saberMoveName_t PM_BrokenParryForAttack(int);
extern saberMoveName_t PM_KnockawayForParry(int);
namespace kja_cb02 {
// Same 125-cell point classification as SP G_GetHitLocation (g_combat.cpp).
// That native helper leaves its angle vector uninitialized for non-client boxes.
// use explicit unit-vector dot products here. This is coarse proxy anatomy only.
inline int box_location(float up,float forward,float right){
    const int vertical=up>.8f?4:up>.4f?3:up>-.333f?2:up>-.666f?1:0;
    const int front=forward>.666f?4:forward>.333f?3:forward>-.333f?2:forward>-.666f?1:0;
    const int lateral=right>.666f?4:right>.333f?3:right>-.333f?2:right>-.666f?1:0;
    const int cell=vertical*25+front*5+lateral;
    if(cell<=50)return KJA_CB_LEG;
    if(cell==56||cell==60||cell==61||cell==65||cell==66||cell==70
        ||cell==83||cell==87||cell==88||cell==92||cell==93||cell==97)return KJA_CB_ARM;
    if((cell>=107&&cell<=109)||(cell>=112&&cell<=114)||(cell>=117&&cell<=119))return KJA_CB_HEAD;
    return KJA_CB_TORSO;
}
enum Sound { Silent, Hit, Block };
struct Presentation { int blocked=BLOCKED_NONE,move=LS_NONE;bool parry=false,knock=false,flinch=false;Sound sound=Silent; };
inline Presentation present(const kja_cb_verdict& v,int kind,int location,int move,int power,
        bool sameSwing,int age,int grace,int knockMargin,bool glance){
    Presentation p;
    if(v.status!=KJA_CB_VS_ROLLED)return p;
    const bool blade=(v.flags&KJA_CB_VF_BLADE_DEFENDER)!=0;
    const bool saber=kind==KJA_CB_SABER;
    const bool melee=saber||kind==KJA_CB_MELEE;
    if(v.result>=1&&v.result<=3){p.flinch=true;p.sound=saber?Hit:Silent;return p;}
    if(v.result!=KJA_CB_MISS||!melee)return p; // CB05 owns bolt presentation.
    p.parry=blade;p.knock=blade&&(v.natural==1||int(v.defense)-(int(v.natural)+int(v.bonus))>=knockMargin);
    p.sound=blade&&saber?Block:Silent; // solid-blade audio belongs to K2.
    if(!sameSwing||age<0||age>grace||power>FORCE_LEVEL_2||move<0||move>=LS_T1_BR__R||!PM_SaberInAttack(move))return p;
    if(blade){p.blocked=p.knock?BLOCKED_PARRY_BROKEN:BLOCKED_ATK_BOUNCE;
        p.move=p.knock?PM_BrokenParryForAttack(move):PM_SaberBounceForAttack(move);}
    else if(glance&&(location==KJA_CB_HEAD||location==KJA_CB_TORSO)){
        const int quad=saberMoveData[move].startQuad;
        if(quad>=Q_BR&&quad<=Q_B){p.move=LS_D1_BR+(quad-Q_BR);p.blocked=BLOCKED_ATK_BOUNCE;}
    }
    return p;
}
// Runs only in an explicitly suffixed CB02 selftest. Uses the game's linked
// saberMoveData and native helpers, not a second test-only move table.
inline bool table_test(){
    if(box_location(0,1,0)!=KJA_CB_TORSO||box_location(1,0,0)!=KJA_CB_HEAD
        ||box_location(-1,0,0)!=KJA_CB_LEG||box_location(0,0,1)!=KJA_CB_TORSO)return false;
    kja_cb_verdict v{};v.result=4;v.natural=8;v.defense=9;v.flags=KJA_CB_VF_BLADE_DEFENDER;
    auto plan=[&](int kind,int loc,int move,int power,bool same,int age){return present(v,kind,loc,move,power,same,age,150,10,true);};
    auto p=plan(KJA_CB_SABER,KJA_CB_TORSO,LS_A_T2B,2,true,0);
    if(p.move!=LS_B1_T_||p.blocked!=BLOCKED_ATK_BOUNCE||!p.parry||p.sound!=Block||saberMoveData[p.move].animToUse!=BOTH_B1_T____)return false;
    v.natural=1;p=plan(KJA_CB_SABER,KJA_CB_TORSO,LS_A_T2B,2,true,0);
    if(p.move!=LS_V1_T_||p.blocked!=BLOCKED_PARRY_BROKEN||!p.knock||saberMoveData[p.move].animToUse!=BOTH_V1_T__S1)return false;
    v.natural=8;v.defense=30;if(!plan(KJA_CB_SABER,KJA_CB_TORSO,LS_A_T2B,2,true,0).knock)return false;
    v.defense=9;
    for(int move:{LS_READY,LS_T1_BR__R})if(plan(KJA_CB_SABER,KJA_CB_TORSO,move,2,true,0).blocked!=BLOCKED_NONE)return false;
    if(plan(KJA_CB_SABER,KJA_CB_TORSO,LS_A_T2B,3,true,0).blocked!=BLOCKED_NONE
        ||plan(KJA_CB_SABER,KJA_CB_TORSO,LS_A_T2B,2,true,151).blocked!=BLOCKED_NONE
        ||plan(KJA_CB_SABER,KJA_CB_TORSO,LS_A_T2B,2,false,0).blocked!=BLOCKED_NONE)return false;
    v.flags=0;p=plan(KJA_CB_SABER,KJA_CB_TORSO,LS_A_BR2TL,2,true,0);
    if(p.move!=LS_D1_BR||p.sound!=Silent||saberMoveData[p.move].animToUse!=BOTH_D1_BR___)return false;
    if(plan(KJA_CB_SABER,KJA_CB_ARM,LS_A_T2B,2,true,0).blocked!=BLOCKED_NONE)return false;
    for(int result:{1,2,3}){v.result=uint8_t(result);p=plan(KJA_CB_SABER,KJA_CB_TORSO,LS_A_T2B,2,true,0);
        if(p.blocked!=BLOCKED_NONE||!p.flinch||p.sound!=Hit)return false;
        if(plan(KJA_CB_MELEE,KJA_CB_TORSO,LS_A_T2B,2,true,0).sound!=Silent
            ||plan(KJA_CB_BLASTER,KJA_CB_TORSO,LS_A_T2B,2,true,0).sound!=Silent)return false;}
    for(int result:{8,9,10}){v.result=uint8_t(result);p=plan(KJA_CB_BLASTER,KJA_CB_TORSO,LS_A_T2B,2,true,0);
        if(p.blocked!=BLOCKED_NONE||p.sound!=Silent)return false;}
    for(int status:{1,2,3,4}){v.status=uint16_t(status);v.result=1;if(plan(KJA_CB_SABER,KJA_CB_TORSO,LS_A_T2B,2,true,0).sound!=Silent)return false;}
    return true;
}
}

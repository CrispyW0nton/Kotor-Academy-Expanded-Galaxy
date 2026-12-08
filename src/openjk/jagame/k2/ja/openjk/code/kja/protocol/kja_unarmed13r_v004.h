#pragma once
// Original policy; no native damage, Force powers or wire-layout changes.
// Hostile ENEMY03-only profile_id extension. Low 16 bits retain the diagnostic profile; speed words stay untouched.
#include <cstdint>
namespace kja_unarmed13r {
constexpr uint32_t Marker=0x13a00000u, MarkerMask=0xfffc0000u;
constexpr uint32_t Trained294 = 0x13a40000u;
template<class Grant> inline bool trained294(const Grant& g) {
    return (g.profile_id & MarkerMask) == Trained294;
}
template<class Grant> inline int tier(const Grant& g) {
    const unsigned t=(g.profile_id>>16)&3u;
    return ((g.profile_id&MarkerMask)==Marker||trained294(g))&&t<=2?int(t):-1;
}
template<class Grant> inline void stamp(Grant& g,unsigned t) {
    g.profile_id=(g.profile_id&65535u)|Marker|((t<=2?t:0)<<16);
}
struct Facts { const uint16_t* feats=nullptr;int nfeats=0;const uint32_t* classes=nullptr;int nclasses=0;
    const char* tag="";unsigned level=1; };
struct Rule { char field;unsigned value,min_level,tier;const char* text;const char* reason; };
// First matching row wins. Feat IDs verified in the installed K2 Override/feat.2da.
constexpr Rule Rules[]={
    {'f',219,0,2,"","unarmed_specialist_viii"}, {'f',218,0,2,"","unarmed_specialist_vii"},
    {'f',217,0,2,"","unarmed_specialist_vi"}, {'f',216,0,2,"","unarmed_specialist_v"},
    {'f',215,0,2,"","unarmed_specialist_iv"}, {'f',211,0,2,"","echani_strike_iii"},
    {'f',246,0,2,"","kja_unarmed_grapples"}, {'f',265,0,2,"","racial_echani"},
    {'t',0,0,2,"echani","tag_echani"}, {'t',0,0,2,"handmaiden","tag_handmaiden"},
    {'t',0,0,2,"bounty","tag_bounty_hunter"}, {'t',0,0,2,"elite","tag_elite"},
    {'c',11,12,2,"","weaponmaster_level12"}, {'c',14,12,2,"","marauder_level12"},
    {'c',13,12,2,"","watchman_level12"}, {'c',16,12,2,"","assassin_level12"},
    {'f',214,0,1,"","unarmed_specialist_iii"}, {'f',213,0,1,"","unarmed_specialist_ii"},
    {'f',212,0,1,"","unarmed_specialist_i"}, {'f',210,0,1,"","echani_strike_ii"},
    {'f',209,0,1,"","echani_strike_i"}, {'f',207,0,1,"","complex_unarmed_anims"},
    {'f',245,0,1,"","kja_unarmed_kicks"},
    {'t',0,0,0,"thug","tag_thug"}, {'t',0,0,0,"civilian","tag_civilian"},
    {'c',0,6,1,"","soldier_level6"}, {'c',3,6,1,"","guardian_level6"},
    {'c',4,6,1,"","consular_level6"}, {'c',5,6,1,"","sentinel_level6"},
    {'a',0,0,0,"","default_brawler"}
};
constexpr uint16_t Feats[]={207,209,210,211,212,213,214,215,216,217,218,219,245,246,265};
inline char lower(char c){return c>='A'&&c<='Z'?char(c+'a'-'A'):c;}
inline bool contains(const char* s,const char* needle){
    if(!s||!needle||!*needle)return false;
    for(;*s;++s){const char* a=s;const char* b=needle;
        while(*a&&*b&&lower(*a)==lower(*b)){++a;++b;}if(!*b)return true;}
    return false;
}
inline const Rule& select(const Facts& f){
    for(const auto& r:Rules){if(f.level<r.min_level)continue;bool hit=r.field=='a';
        if(r.field=='f')for(int n=0;n<f.nfeats;++n)if(f.feats[n]==r.value)hit=true;
        if(r.field=='c')for(int n=0;n<f.nclasses;++n)if(f.classes[n]==r.value)hit=true;
        if(r.field=='t')hit=contains(f.tag,r.text);if(hit)return r;
    }return Rules[sizeof(Rules)/sizeof(Rules[0])-1];
}
// Use the existing feat rows, independently of class, level or tag ordering.
inline const Rule& trainedRule294(const Facts& f) {
    return select({f.feats,f.nfeats,nullptr,0,"",0});
}
// Ordinary trained actors. All times use JA simulation milliseconds.
enum Strike294 { Jab294, Kick294, Grab294 };
struct Plan294 {
    unsigned beat=0, grips=0;
    int gripDirection=0;
    bool spent=false;
    int tellAt=-1, sentAt=-1, next=0;
    uint32_t player=0, epoch=0, revision=0, drop=0;
    int hp=0;
    Strike294 strike=Jab294;
};
constexpr int grip294(unsigned count) {
    return count%3==0?1:count%3==1?0:-1;
}
inline Strike294 beat294(int tier,unsigned beat) {
    if (tier>=2 && (beat%4)==3) return Grab294;
    return tier>=1 && (beat%4)==1 ? Kick294 : Jab294;
}
constexpr int tell294(Strike294 s) { return s==Grab294?650:s==Kick294?450:320; }
constexpr int contact294(Strike294 s) { return s==Grab294?1700:s==Kick294?1200:850; }
constexpr int pair294=480, immune294=2000, verdict294=350;
inline bool same294(const Plan294& p,uint32_t player,uint32_t epoch,uint32_t rev,uint32_t drop,int hp) {
    return p.player==player && p.epoch==epoch && p.revision==rev && p.drop==drop && hp>=p.hp;
}
inline bool release294(const Plan294& p,int now) {
    return p.tellAt>=0 && now-p.tellAt>=tell294(p.strike) && now-p.tellAt<=tell294(p.strike)+180;
}
inline bool live294(const Plan294& p,int now) {
    return p.sentAt>=0 && now>=p.sentAt && now-p.sentAt<=contact294(p.strike);
}
// Presentation cadence in JA simulation milliseconds. K2 TEMPO still gates rolls.
struct Style { int gap;unsigned combo;bool kicks,aerial,counter; };
constexpr Style Styles[]={{900,1,false,false,false},{550,3,true,false,false},{400,4,true,true,true}};
enum Move { Wait, Punch, Kick, MultiKick, AirKick, Counter };
struct Motion { int next=0;unsigned strike=0;int target=-1; };
inline Move choose(Motion& m,int tier_,int now,bool ready,bool blocked,bool in_range,int target,bool incoming,bool airborne){
    if(tier_<0||tier_>2)return Wait;
    if(blocked||!in_range){m.target=target;m.strike=0;return Wait;}
    if(m.target!=target){m.target=target;m.strike=0;}
    if(!ready||now<m.next)return Wait;
    const auto& st=Styles[tier_];const unsigned n=m.strike++%st.combo;m.next=now+st.gap;
    if(st.counter&&incoming&&n==3)return Counter;
    if(st.aerial&&airborne)return AirKick;
    if(st.kicks&&n==2)return tier_==2?MultiKick:Kick;
    return Punch;
}
} // namespace kja_unarmed13r

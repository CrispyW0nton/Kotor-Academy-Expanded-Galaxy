#pragma once
// HK50AI01 policy over the existing DROIDAI13S and AIDROID02 controllers.
namespace kja_hk50ai {
using kja_d13::HkStage;
enum class Role { Solo, Suppressor, Reposition, Support };
inline const char* name(Role role){
    switch(role){
        case Role::Suppressor:return "suppress";
        case Role::Reposition:return "reposition";
        case Role::Support:return "support";
        default:return "solo";
    }
}

struct Settings {
    float range, band, saber_bonus, spacing;
    int hp_retreat, role_ms, cover_hold_ms, retreat_gap_ms;
};
inline Settings settings(HkStage stage){
    switch(stage){
        case HkStage::peragus:return {8.f,3.f,1.f,2.f,25,4200,450,9000};
        case HkStage::polar:return {10.f,3.f,1.5f,2.5f,35,3900,650,7500};
        default:return {11.f,3.f,2.f,2.75f,40,3600,850,6500};
    }
}
inline bool hurt(int hp,int max_hp,const Settings& cfg){
    return hp>0&&max_hp>0&&int64_t(hp)*100<=int64_t(max_hp)*cfg.hp_retreat;
}
inline Role role(unsigned count,unsigned rank,unsigned turn){
    if(count<2||rank>=count)return Role::Solo;
    const unsigned lead=turn%count;
    if(rank==lead)return Role::Suppressor;
    return rank==(lead+1u)%count?Role::Reposition:Role::Support;
}

struct Retreat {
    int next_at=0, hold_until=0;
    uint64_t push=0;
    bool pending=false, leg=false;
    void observe(int now,int hp,int max_hp,uint64_t applied,const Settings& cfg){
        if(applied&&applied!=push){
            push=applied;
            if(now>=next_at)pending=true;
        }
        if(now>=next_at&&hurt(hp,max_hp,cfg))pending=true;
    }
    void planned(int now,const Settings& cfg,bool found){
        pending=false;
        leg=found;
        next_at=now+(found?cfg.retreat_gap_ms:1800);
    }
    void arrived(int now,const Settings& cfg,bool sheltered){
        leg=false;
        if(sheltered)hold_until=now+cfg.cover_hold_ms;
    }
    void disengage(){
        pending=false;leg=false;hold_until=0;
    }
};
struct Order {
    bool squad=false, voluntary=true, retreat=false, shelter=false;
    bool close_fire=false, close_step=false, advanced=false;
    int side=0;
};
inline bool voluntary(Role role){return role==Role::Solo||role==Role::Reposition;}

// Start with the authoritative walkable/spacing score. A living blocker provides no cover.
inline float goal_bonus(int why,bool retreat,bool solid_cover,const kja_aid02::Cand& c,
                        const kja_aid02::In& in){
    if(why==kja_aid02::W_CLOSE&&retreat&&solid_cover)return 12.f;
    if(why!=kja_aid02::W_LANE&&why!=kja_aid02::W_CROWD)return 0.f;
    const float dist=std::sqrt(in.tx*in.tx+in.ty*in.ty);
    if(dist<1e-3f)return 0.f;
    const float side=std::fabs(c.x*in.ty-c.y*in.tx)/dist;
    return c.visible?std::min(side,3.f)*1.5f:0.f;
}
} // namespace kja_hk50ai

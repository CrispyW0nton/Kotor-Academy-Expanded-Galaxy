#pragma once
#include <map>
// Units are thousandths of a stamina point. Dt is active simulation milliseconds.
namespace mdcombat01 {
enum Cost { Swing=6, GuardBolt=5, AimedBolt=10, GroundDash=18, AirDash=22 };
inline int bound(int n,int lo,int hi){return n<lo?lo:n>hi?hi:n;}
inline int modifier(int score){return (score-10-(score<10?1:0))/2;}
struct Pool {
    int value=0,maximum=0,rate=0,delay=0;
    void scale(int con,int dex){
        int cap=1000*bound(100+4*modifier(con),60,160);
        if(!maximum)value=cap;
        else if(value>cap)value=cap;
        maximum=cap; rate=bound(16+modifier(dex),8,28);
    }
    bool spend(int cost){
        if(cost<=0 || value<cost)return false;
        value-=cost;delay=900;return true;
    }
    bool startDash(bool air,bool actionable,bool guardHeld){
        return actionable && !guardHeld && spend(1000*(air?AirDash:GroundDash));
    }
    void tick(int dt,bool guarding){
        if(dt<=0 || dt>250)return;
        if(guarding){int drain=dt*4;value=value>drain?value-drain:0;delay=900;return;}
        int blocked=dt<delay?dt:delay;delay-=blocked;
        value=bound(value+(dt-blocked)*rate,0,maximum);
    }
};

// Only the active actor advances simulation time. The party can swap leaders within an encounter.
struct PartyReserve {
    std::map<unsigned,Pool> resting;
    void select(Pool& active,unsigned previous,unsigned next,bool sameEncounter){
        if(!sameEncounter){resting.clear();active={};return;}
        if(previous==next)return;
        resting[previous]=active;
        const auto found=resting.find(next);
        if(found==resting.end()){active={};return;}
        active=found->second;
        resting.erase(found);
    }
};
}

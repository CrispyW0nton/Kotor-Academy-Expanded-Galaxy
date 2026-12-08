#pragma once
// KLOR01 source only. Pure encounter state; no damage or engine authority.
// Slug00 HeadButt report 8452fd2bfc38e9bd0a3e, event4: active .738871..1.088345.
// end2s. Close-in duration is its .911655s recovery tail. Retreat/turn timeout
// use its 2s full sequence as DESIGN adaptations, not recovered pack-AI timers.
namespace kja_klor {
constexpr int Slots=7;
constexpr double CloseSeconds=2.0-1.088344693183899;
constexpr double RetreatSeconds=2.0, TurnSeconds=2.0;
struct Member {
    unsigned id=0,generation=0,epoch=0,damage=0;
    bool present=false,dead=false,ready=false;
    float dx=1,dy=0;
};
struct Pack {
    Member m[Slots]{};
    double now=0,close_until=-1,retreat_until=-1,turn_until=-1;
    int initial=0,turn=-1,busy=-1,last=-1;
    float last_dx=0,last_dy=0;
    bool retreated=false;
    unsigned pressure_edges=0,retreat_edges=0,turn_edges=0;
    constexpr void begin(double dt,bool paused) {
        if(!paused&&dt>0)now+=dt>.25?.25:dt;
        for(int i=0;i<Slots;++i){m[i].present=false;m[i].ready=false;}
    }
    constexpr void observe(int i,unsigned id,unsigned gen,unsigned epoch,unsigned damage,
                           bool ready,float dx,float dy) {
        Member& a=m[i];
        if(a.id!=id||a.generation!=gen||a.epoch!=epoch){
            a=Member{};a.id=id;a.generation=gen;a.epoch=epoch;a.damage=damage;
        } else if(a.damage!=damage){a.damage=damage;close_until=now+CloseSeconds;++pressure_edges;}
        a.present=true;a.ready=ready&&!a.dead;a.dx=dx;a.dy=dy;
    }
    // Host keeps an epoch-scoped death ACK after releasing the native brain.
    // Missing/free/suspended grants alone are never counted as kills.
    constexpr void death(int i,unsigned epoch) {
        if(m[i].id&&m[i].epoch==epoch){m[i].dead=true;m[i].ready=false;}
    }
    constexpr bool retreating()const{return now<retreat_until;}
    constexpr bool closing()const{return now<close_until;}
    constexpr bool can(int i)const {
        return initial>=4&&!retreating()&&turn==i&&m[i].present&&m[i].ready&&(busy<0||busy==i);
    }
    constexpr void end() {
        int present=0,n=0,dead=0;
        for(int i=0;i<Slots;++i){present+=m[i].present;n+=m[i].id!=0;dead+=m[i].dead;}
        if(!present){*this=Pack{};return;}
        if(n>initial)initial=n;
        if(initial>=4&&!retreated&&dead*2>=initial){
            retreated=true;retreat_until=now+RetreatSeconds;busy=turn=-1;++retreat_edges;
        }
        if(retreating()){turn=-1;return;}
        if(busy>=0&&m[busy].present&&!m[busy].dead){turn=busy;return;}
        busy=-1;
        if(turn>=0&&m[turn].ready&&now<turn_until)return;
        const int stalled=turn;turn=-1;int ready=0;
        for(int i=0;i<Slots;++i)ready+=m[i].present&&m[i].ready&&!m[i].dead;
        float best=-100;
        for(int k=1;k<=Slots;++k){const int i=(last+k+Slots)%Slots;const Member& a=m[i];
            if(!a.present||!a.ready||a.dead)continue;
            if(ready>1&&(i==last||i==stalled))continue;
            const float score=-(a.dx*last_dx+a.dy*last_dy);
            if(turn<0||score>best){best=score;turn=i;}
        }
        // If both exclusions consumed the only alternatives, keep progress possible.
        if(turn<0)for(int k=1;k<=Slots;++k){const int i=(last+k+Slots)%Slots;
            if(m[i].present&&m[i].ready&&!m[i].dead){turn=i;break;}}
        if(turn>=0){turn_until=now+TurnSeconds;++turn_edges;}
    }
    constexpr void take(int i){if(can(i))busy=i;}
    constexpr void release(int i){if(busy==i){last=i;last_dx=m[i].dx;last_dy=m[i].dy;busy=turn=-1;}}
    constexpr int ordinal(int i)const{int n=0;for(int k=0;k<i;++k)n+=m[k].id!=0;return n;}
};
}

#pragma once

#include <cstdint>
#include <cmath>

namespace kja_forcefix02 {
enum class Mode { inactive, jka, classic };
enum class WardPhase { begin, end, absorb };

struct WardEvent {
    WardPhase phase;
    Mode mode;
    uint32_t actor;
    uint32_t area;
    int rank;
    int absorbed=0;
    int fp_before=0;
    int fp_after=0;
};
using WardSink=void(*)(const WardEvent&);

class Ward {
    bool key_down=false;
    bool new_press=false;
    bool live=false;
    uint32_t actor=0;
    uint32_t area=0;
    int held_rank=0;
    uint64_t expires=0;
    static constexpr uint64_t duration(int rank) { return rank == 2 ? 5000 : 3500; }

public:
    WardSink sink=nullptr;

    void stop() {
        if(held_rank&&sink) sink({WardPhase::end,Mode::jka,actor,area,held_rank});
        held_rank=0;
        expires=0;
    }

    void sample(uint32_t next_actor,uint32_t next_area,bool ready,bool down,uint64_t now=0) {
        const bool same_actor=next_actor==actor&&next_area==area;
        if(!same_actor||!ready||(expires ? now>=expires : !down)) stop();
        new_press=live&&ready&&same_actor&&down&&!key_down;
        key_down=down;
        live=ready;
        actor=next_actor;
        area=next_area;
    }

    void select(int owned_rank) {
        if(held_rank!=owned_rank) stop();
        if(live&&new_press&&owned_rank>=1&&owned_rank<=2) {
            held_rank=owned_rank;
            if(sink) sink({WardPhase::begin,Mode::jka,actor,area,held_rank});
        }
        new_press=false;
    }

    bool press(int owned_rank, uint64_t now, bool castable) {
        const bool edge=new_press;
        new_press=false;
        if(!live||!edge||!castable||held_rank||owned_rank<1||owned_rank>2) return false;
        held_rank=owned_rank;
        expires=now+duration(owned_rank);
        if(sink) sink({WardPhase::begin,Mode::jka,actor,area,held_rank});
        return true;
    }

    int rank(Mode mode,uint32_t target,uint32_t target_area,int learned_rank) const {
        if(target!=actor||target_area!=area||learned_rank<1||learned_rank>2) return 0;
        if(mode==Mode::classic) return learned_rank;
        return mode==Mode::jka&&live&&(expires||key_down)&&learned_rank>=held_rank ? held_rank : 0;
    }
};

inline bool front(float dx,float dy,float fx,float fy) {
    const float dot=dx*fx+dy*fy;
    const float squared=(dx*dx+dy*dy)*(fx*fx+fy*fy);
    return std::isfinite(dot)&&std::isfinite(squared)&&squared>.0001f&&dot>0&&4.f*dot*dot>=squared;
}

constexpr int min_int(int a,int b) { return a<b?a:b; }
struct Absorption {
    int energy;
    int electrical;
    int absorbed;
    int force_gain;
};

// Only a qualified, resolved direct hostile energy hit enters this function.
// The host supplies separate, nonnegative energy and electrical components.
constexpr Absorption absorb(int rank,int energy,int electrical,int total,int room) {
    if(rank<1||rank>2||total<=0) return {energy,electrical,0,0};
    const int consumed_energy=energy>0?min_int(energy,total):0;
    const int remaining=total-consumed_energy;
    const int consumed_electric=electrical>0?min_int(electrical,remaining):0;
    const int consumed=consumed_energy+consumed_electric;
    const int gain=room>0?min_int(room,min_int(rank==1?3:5,consumed)):0;
    return {energy-consumed_energy,electrical-consumed_electric,consumed,gain};
}

enum class Ordnance { grenade, rocket };
enum class CatchPhase { idle, held, returned };

struct ProjectileKey {
    uint32_t launch;
    uint32_t encounter;
    uint32_t thrower;
    uint32_t thrower_generation;
    uint32_t catcher;
    uint32_t catcher_generation;
    Ordnance kind;
    bool valid() const {
        return launch&&encounter&&thrower&&thrower_generation&&catcher&&catcher_generation&&
               thrower!=catcher&&(kind==Ordnance::grenade||kind==Ordnance::rocket);
    }
};

inline bool same_projectile(const ProjectileKey& a,const ProjectileKey& b) {
    return a.launch==b.launch&&a.encounter==b.encounter&&a.kind==b.kind&&
           a.thrower==b.thrower&&a.thrower_generation==b.thrower_generation&&
           a.catcher==b.catcher&&a.catcher_generation==b.catcher_generation;
}

constexpr int catch_cooldown_ms=3000;
constexpr int catch_hold_ms=180;
constexpr int return_timeout_ms=1200;
constexpr bool catch_roll(Ordnance kind,int d20,int wisdom_modifier,int jedi_levels) {
    if(d20<1||d20>20||jedi_levels<0||
       (kind!=Ordnance::rocket&&kind!=Ordnance::grenade)) return false;
    if(d20==1||d20==20) return d20==20;
    const int difficulty=kind==Ordnance::rocket?20:17;
    return int64_t(d20)+wisdom_modifier+jedi_levels/2>=difficulty;
}

class Catch {
    ProjectileKey active{};
    ProjectileKey last_attempt{};
    CatchPhase phase=CatchPhase::idle;
    uint64_t attempted_ms=0;
    uint64_t phase_ms=0;

public:
    CatchPhase state() const { return phase; }
    void clear() { phase=CatchPhase::idle; }

    bool try_catch(const ProjectileKey& key,uint64_t now,int d20,int wisdom,int levels,
                   bool has_feat,bool direct,bool return_path_ready,int fuse_ms) {
        if(!key.valid()||phase!=CatchPhase::idle||same_projectile(last_attempt,key)||
           !has_feat||!direct||!return_path_ready||fuse_ms<=catch_hold_ms) return false;
        if(last_attempt.valid()&&last_attempt.encounter==key.encounter&&now>=attempted_ms&&
           now-attempted_ms<catch_cooldown_ms) return false;
        last_attempt=key;
        attempted_ms=now;
        if(!catch_roll(key.kind,d20,wisdom,levels)) return false;
        phase_ms=now;
        active=key;
        phase=CatchPhase::held;
        return true;
    }

    bool release(const ProjectileKey& key,uint64_t now) {
        if(phase!=CatchPhase::held||!same_projectile(key,active)||now<phase_ms||
           now-phase_ms<catch_hold_ms) return false;
        phase=CatchPhase::returned;
        phase_ms=now;
        return true;
    }

    bool arrived(const ProjectileKey& key,uint64_t now,bool contact_with_thrower,bool safe_payload) {
        if(phase!=CatchPhase::returned||!same_projectile(key,active)) return false;
        clear();
        return now>=phase_ms&&now-phase_ms<=return_timeout_ms&&contact_with_thrower&&safe_payload;
    }
};
}

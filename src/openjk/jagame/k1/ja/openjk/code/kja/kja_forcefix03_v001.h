#pragma once

#include <cmath>
#include <cstdint>
#include "kja_forcefix02_v001.h"

namespace kja_forcefix03 {
using kja_forcefix02::Ordnance;
using kja_forcefix02::Mode;
using kja_forcefix02::ProjectileKey;
using kja_forcefix02::same_projectile;

struct Point { float x, y, z; };
inline bool finite(Point v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
struct WardPose {
    Point origin{}, forward{};
    bool valid=false;
};
// KOTOR world metres. Origin is at chest height, offset in gameplay facing.
inline WardPose ward_pose(Point feet, Point heading) {
    if(!finite(feet) || !finite(heading)) return {};
    const float length=std::hypot(heading.x,heading.y);
    if(!std::isfinite(length) || length<0.01f) return {};
    Point forward{heading.x/length,heading.y/length,0.f};
    Point origin{feet.x+0.65f*forward.x,feet.y+0.65f*forward.y,feet.z+1.15f};
    return {origin,forward,finite(origin)};
}
enum class Phase : uint8_t { begin, sustain, absorb, end };
struct WardEvent {
    Phase phase;
    Mode mode;
    uint32_t actor,area;
    int rank;
    WardPose pose;
    int absorbed=0,fp_before=0,fp_after=0;
};
using WardSink=void(*)(const WardEvent&);

// Immutable paid identity is moved through the physical projectile's lifetime.
// Keep one object per already-paid launch until the native owner retires it.
enum class Flight : uint8_t { incoming, held, returning, retired };
struct CatchCooldown {
    uint32_t encounter=0, catcher=0, generation=0;
    uint64_t last_attempt=0;
    bool start(const ProjectileKey& key,uint64_t now) {
        if(encounter==key.encounter && catcher==key.catcher && generation==key.catcher_generation &&
           (now<last_attempt || now-last_attempt<kja_forcefix02::catch_cooldown_ms)) return false;
        encounter=key.encounter;catcher=key.catcher;generation=key.catcher_generation;last_attempt=now;
        return true;
    }
};
struct CatchOffer {
    bool has_feat=false,hostile=false,approaching=false,can_hold_and_return=false;
    int d20=0,wisdom=0,jedi_levels=0,fuse_ms=0;
};
struct ReturnImpact {
    uint32_t token=0, damage_owner=0, victim=0;
    Ordnance kind=Ordnance::grenade;
    explicit operator bool() const { return token!=0; }
};
class CatchReceiver {
    const ProjectileKey key;
    Flight phase=Flight::incoming;
    bool attempted=false;
    uint64_t phase_started=0;
    int fuse_at_catch=0;

public:
    explicit CatchReceiver(ProjectileKey paid) : key(paid) {}
    Flight state() const { return phase; }
    bool rolled() const { return attempted; }

    // freeze must attach the real projectile and start the catch clip atomically.
    // False leaves the existing missile and its original settlement untouched.
    template<class Freeze>
    bool offer(const ProjectileKey& current,const CatchOffer& facts,CatchCooldown& cooldown,
               uint64_t now,Freeze freeze,int (*draw_roll)()=nullptr,int* drawn=nullptr) {
        if(phase!=Flight::incoming || attempted || !key.valid() || !same_projectile(current,key) ||
           !facts.has_feat || !facts.hostile || !facts.approaching || !facts.can_hold_and_return ||
           (!draw_roll && (facts.d20<1 || facts.d20>20)) || facts.jedi_levels<0 ||
           facts.fuse_ms<=kja_forcefix02::catch_hold_ms || !cooldown.start(key,now)) return false;
        attempted=true;
        const int d20=draw_roll ? draw_roll() : facts.d20;
        if(drawn) *drawn=d20;
        if(!kja_forcefix02::catch_roll(key.kind,d20,facts.wisdom,facts.jedi_levels) || !freeze(key)) return false;
        phase=Flight::held;phase_started=now;fuse_at_catch=facts.fuse_ms;
        return true;
    }

    // launch revalidates the live thrower and the traced feature. Preserve the paid
    // payload and launch from the current hand sample while playing release.
    template<class Launch>
    bool release(const ProjectileKey& current,uint64_t now,Launch launch) {
        if(phase!=Flight::held || !same_projectile(current,key) || now<phase_started ||
           now-phase_started<kja_forcefix02::catch_hold_ms) return false;
        const uint64_t elapsed=now-phase_started;
        if(elapsed>=uint64_t(fuse_at_catch) || !launch(key,fuse_at_catch-int(elapsed))) {
            phase=Flight::retired;
            return false;
        }
        fuse_at_catch-=int(elapsed);
        phase=Flight::returning;phase_started=now;
        return true;
    }

    bool return_expired(uint64_t now) const {
        return now<phase_started || now-phase_started>=uint64_t(fuse_at_catch) ||
               now-phase_started>kja_forcefix02::return_timeout_ms;
    }
    ReturnImpact arrive(const ProjectileKey& current,uint64_t now,bool hit_original_thrower,bool admitted) {
        if(phase!=Flight::returning || !same_projectile(current,key)) return {};
        phase=Flight::retired;
        if(!hit_original_thrower || !admitted || return_expired(now)) return {};
        return {key.launch,key.catcher,key.thrower,key.kind};
    }
    void cancel() { if(phase!=Flight::incoming) phase=Flight::retired; }
};
}

#pragma once
#include "aj308_state_v001.h"

namespace aj308 {
// Simulation milliseconds from a pause-aware native clock, sampled on its
// owning thread. Save data contains no native addresses or JA ownership.
struct SavedLife {
    uint32_t schema{}, caster{}, actor{}, area{}, cast{}, remaining{};
    uint64_t casterBirth{}, actorBirth{};
};
struct Life {
    SavedLife key{};
    uint64_t boundary{}, deadline{}, last{};
    bool open(SavedLife identity,uint64_t world,uint64_t now,bool restored) {
        if(key.schema || identity.schema!=1 || !object(identity.caster) || !object(identity.actor) ||
           identity.actor==identity.caster || !object(identity.area) || !identity.cast ||
           !identity.casterBirth || !identity.actorBirth || !world ||
           !identity.remaining || identity.remaining>60000 || (!restored && identity.remaining!=60000) ||
           now>UINT64_MAX-identity.remaining) return false;
        key=identity; boundary=world; last=now; deadline=now+identity.remaining;
        return true;
    }
    bool read(uint64_t world,uint64_t now,SavedLife& out) {
        out={};
        if(!key.schema || boundary!=world || now<last || now>=deadline) { *this={}; return false; }
        last=now; out=key; out.remaining=uint32_t(deadline-now); return true;
    }
    bool restore(const SavedLife& saved,const SavedLife& resolved,uint64_t world,uint64_t now) {
        if(saved.caster!=resolved.caster || saved.actor!=resolved.actor || saved.area!=resolved.area ||
           saved.cast!=resolved.cast || saved.casterBirth!=resolved.casterBirth || saved.actorBirth!=resolved.actorBirth)
            return false;
        return open(saved,world,now,true);
    }
};

struct Drain {
    uint64_t barrier{};
    bool scriptBlocked{}, roundsBlocked{}, roundRolled{}, hitPending{}, effectPending{};
};
struct FenceDriver {
    // close returns a unique nonzero barrier only after closing both sources
    // of new native attacks. Read acknowledges all earlier work for that barrier.
    uint64_t (*close)(const Witness&){};
    bool (*read)(const Witness&,uint64_t,Drain&){};
    void (*release)(const Witness&,uint64_t){};
};
struct Seat {
    Life life{};
    Swing swings{};
    FenceDriver driver{};
    uint64_t barrier{};
    bool committed{}, closing{}, broken{};
    bool live(const Witness& w) {
        SavedLife saved{};
        return life.read(w.worldSerial,w.simNow,saved) && life.deadline==w.deadline &&
            saved.caster==w.caster.id && saved.area==w.caster.area && saved.cast==w.cast &&
            saved.actor==w.actor && saved.actorBirth==w.incarnation && saved.casterBirth==w.casterIncarnation;
    }
    bool drained(const Witness& w) const {
        Drain d{};
        const auto expected=barrier;
        return expected && driver.read && driver.read(w,expected,d) && expected==barrier && d.barrier==expected &&
            d.scriptBlocked && d.roundsBlocked && !d.roundRolled && !d.hitPending && !d.effectPending;
    }
    bool quiesce(const Witness& w,FenceDriver ops) {
        if(committed) return quiet(w);
        if(closing || broken || !ops.close || !ops.read || !ops.release || !w.action || !w.activeEcho || !live(w)) return false;
        if(!barrier) {
            driver=ops; swings.committed=w; closing=true;
            const auto closed=ops.close(w);
            if(!closing || !swings.committed.sameLease(w)) {
                if(closed) ops.release(w,closed);
                return false;
            }
            closing=false; barrier=closed;
            if(!barrier) { driver={}; swings={}; return false; }
        }
        if(!swings.committed.sameLease(w) || !drained(w)) return false;
        committed=true; return true;
    }
    bool quiet(const Witness& w) {
        if(!committed || broken || !swings.committed.sameLease(w)) return false;
        if(live(w) && drained(w)) return true;
        // A committed fence which loses its drain cannot resume in the same
        // seat. Retain the barrier for the exact owner's subsequent release.
        broken=true; committed=false;
        return false;
    }
    // Call synchronously on death, replacement or before leaving/destroying
    // the old world. No stale presentation or settlement may survive release.
    void release() {
        const auto old=swings.committed; const auto token=barrier; const auto ops=driver;
        *this={};
        if(token && ops.release) ops.release(old,token);
    }
};
}

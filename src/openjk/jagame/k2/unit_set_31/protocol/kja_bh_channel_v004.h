/* Cooperative in-source exchange for the two KJA modules. Fixed-width Windows ABI.
   This feature never locates or modifies another process's memory. */
#pragma once
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "kja_flame_channel273.h"
namespace bhwire {
enum { Magic=0x42484738, GateCount=8 };
struct Pools { float fuel,delay,recovery; LONG rockets,exhausted; };
inline Pools initial(){Pools p={100.f,0.f,0.f,3,0};return p;}
inline bool valid(const Pools& p){return p.fuel>=0 && p.fuel<=100 && p.delay>=0 && p.delay<=1.01f &&
    p.recovery>=0 && p.recovery<=3.01f && p.rockets>=0 && p.rockets<=3 && (p.exhausted==0 || p.exhausted==1);}
struct Gate { unsigned __int64 qpc; DWORD pid,actor; };
// The host publishes the last admitted G edge and its terminal state under Link.
enum FlameStage : DWORD { FlameInactive, FlameHeld, FlameReleased };
struct FlameInput {
    DWORD serial=0, item=0, stamp=0, stage=FlameInactive;
    void press(DWORD id,DWORD now) {
        if (!++serial) ++serial;
        item=id; stamp=now; stage=FlameHeld;
    }
    void release() { if (stage==FlameHeld) stage=FlameReleased; }
    void cancel() { item=stamp=0; stage=FlameInactive; }
    bool matches(DWORD edge,DWORD id) const { return edge && serial==edge && item && item==id; }
    bool freshPress(DWORD now) const { return stage==FlameHeld && item && serial && now-stamp<250; }
    flamelive273::Stop stop(DWORD edge,DWORD id,bool physicalDown) const {
        using flamelive273::Stop;
        if (!matches(edge,id)) return Stop::Authority;
        if (stage==FlameReleased) return Stop::Release;
        return stage==FlameHeld && physicalDown ? Stop::None : Stop::Authority;
    }
};
struct Ledger {
    DWORD magic,pid,actor,area,epoch,stamp,profile,selected,mask,left,right,belt,flameItem,flameRejected;
    Pools pools;
    FlameInput flameInput;
    DWORD flameContext,flameFallback;
};
}
#include "bh_exchange.h"
namespace bhwire {
struct Hook361 { DWORD item,command,hit,generation,when,consumed,pull,modifiers,thrust,cableStamp; float start[3],end[3]; };
struct Shared { Ledger books[4]; Gate gates[GateCount]; Exchange encounters[4]; Hook361 hooks[4]; };
static_assert(sizeof(FlameInput)==16 && sizeof(Ledger)==100 && sizeof(Exchange)==644 &&
              sizeof(Shared)==3360,"BHGear294 paired layout");
inline Exchange& exchange(Shared& s,Ledger* b){return s.encounters[b-s.books];}
inline Ledger* ledger(Shared& s,DWORD pid,bool create){
    Ledger* empty=0;
    for(int i=0;i<4;++i){if(s.books[i].pid==pid)return &s.books[i];if(!s.books[i].pid && !empty)empty=&s.books[i];}
    return create?empty:0;
}
class Link {
    HANDLE lock_,mapping_; Shared* data_;
    Link(const Link&);Link& operator=(const Link&);
public:
    Link():lock_(0),mapping_(0),data_(0){}
    ~Link(){close();}
    void close(){if(data_)UnmapViewOfFile(data_);if(mapping_)CloseHandle(mapping_);if(lock_)CloseHandle(lock_);lock_=0;mapping_=0;data_=0;}
    Shared* acquire(bool create,DWORD wait=0){
        if(!data_){
            char suffix[72]={0},name[160]={0},mutex[168]={0};
            if(GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX",suffix,sizeof suffix)>=sizeof suffix)return 0;
            _snprintf(name,sizeof(name)-1,"Local\\EGTEST01_v002.KotorJABridge.BHGear361.v1.%s",suffix);
            _snprintf(mutex,sizeof(mutex)-1,"%s.lock",name);
            lock_=create?CreateMutexA(0,FALSE,mutex):OpenMutexA(SYNCHRONIZE|MUTEX_MODIFY_STATE,FALSE,mutex);
            if(!lock_)return 0;
            mapping_=create?CreateFileMappingA(INVALID_HANDLE_VALUE,0,PAGE_READWRITE,0,sizeof(Shared),name):OpenFileMappingA(FILE_MAP_WRITE,FALSE,name);
            if(!mapping_){close();return 0;}
            data_=(Shared*)MapViewOfFile(mapping_,FILE_MAP_WRITE,0,0,sizeof(Shared));
            if(!data_){close();return 0;}
        }
        DWORD r=WaitForSingleObject(lock_,wait);
        if(r==WAIT_ABANDONED){memset(data_,0,sizeof(*data_));ReleaseMutex(lock_);return 0;}
        return r==WAIT_OBJECT_0?data_:0;
    }
    void release(){ReleaseMutex(lock_);}
};
inline Link& link(){static Link obj;return obj;}
inline void publishGate(unsigned __int64 qpc,DWORD frame,DWORD actor){
    Shared* s=link().acquire(true);
    if(!s)return;
    Gate& g=s->gates[frame%GateCount];g.qpc=qpc;g.pid=GetCurrentProcessId();g.actor=actor;
    link().release();
}
inline Ledger* accepted(Shared& s,unsigned __int64 qpc,DWORD frame,DWORD actor){
    const Gate& g=s.gates[frame%GateCount];Ledger* target=ledger(s,g.pid,false);if(!target || !g.pid)return 0;const Ledger& b=*target;
    return qpc && g.qpc==qpc && g.actor==actor && b.actor==actor && g.pid==b.pid && b.magic==Magic &&
        b.epoch && b.profile && GetTickCount()-b.stamp<750 && valid(b.pools)?target:0;
}
}

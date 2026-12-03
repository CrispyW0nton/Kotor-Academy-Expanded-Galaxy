// Original BHGEAR01 candidate. JA units, seconds of unpaused simulation.
// One Runtime per (campaign, epoch, actor generation). Call step before SP Pmove.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "playerjet148_motion.h"
#include "jettravel243_policy_v001.h"

void KJA_WRIST355_TRACE(int gear,int eligible,int fresh,float recovery,float left,float aim);
namespace bhgear {
enum class Cue { jet, latch, cable, flame, bolt, rocketLaunch, rocketTrail, rocketImpact };
enum class Gear : int { none, jet, hook, flame, bolt, rocket };
struct Vec { float x=0, y=0, z=0; };
inline Vec operator+(Vec a, Vec b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Vec operator-(Vec a, Vec b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Vec operator*(Vec a, float k){return {a.x*k,a.y*k,a.z*k};}
inline float dot(Vec a, Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline float length(Vec a){return std::sqrt(dot(a,a));}
inline Vec unit(Vec a){float n=length(a); return n>0.001f?a*(1.0f/n):Vec{};}
inline float down(float value, float dt){return std::max(0.0f,value-dt);}
struct Target { int entity=-1; unsigned generation=0,native=0; };
inline bool operator==(Target a,Target b){return a.entity==b.entity && a.generation==b.generation && a.native==b.native;}
struct Trace { Vec end; Target target; bool hit=false, staticWorld=false, sky=false, solidStart=false; Vec normal; int support=-1; };
struct Contact { Gear kind; std::uint64_t action; Target target; Vec point; };
struct World {
    virtual ~World() = default;
    virtual Trace trace(Vec from, Vec to)=0; // Ignores shooter; first collidable surface.
    virtual std::vector<Target> nearby(Vec origin,float radius)=0;
    virtual Vec center(Target t)=0;
    virtual bool hostile(Target t)=0;
    virtual bool latchActor(Target) { return false; }
    virtual bool visible(Vec from,Target t)=0;
    virtual void effect(Cue cue,Vec from,Vec to)=0; // presentation only
    virtual bool pickerHit(Target) {return false;}
    virtual bool ledge(Vec,Vec,Vec,float,Vec&,Vec&) {return false;}
    virtual bool tetherStep(Vec,Vec) {return true;}
    virtual Trace tetherTrace(Vec a,Vec b) { return trace(a,b); }
};
struct Host {
    virtual ~Host() = default;
    // Recheck actor identity, learned feat and exact slot/item in effective bindings.
    virtual bool equippedAndTrained(Gear gear)=0;
    // Atomically reserve ONE native offensive action. Replays return zero.
    // Unique token covers misses too. No second action when submitting a contact.
    virtual std::uint64_t reserve(Gear gear,std::uint64_t pressSerial)=0;
    virtual void contact(const Contact& hit)=0;
    virtual bool transferRocket(std::uint64_t,Target,Vec,float,float){return false;}
};
#ifdef KJA_BRIDGE
bool prepareNativePlayerRocket(const Host&,Vec);
void launchNativePlayerRocket(Host&,std::uint64_t,Vec,Vec);
bool nativePlayerRocketLaunched(const Host&,std::uint64_t);
#else
inline bool prepareNativePlayerRocket(const Host&,Vec){return true;}
inline void launchNativePlayerRocket(Host&,std::uint64_t,Vec,Vec){}
inline bool nativePlayerRocketLaunched(const Host&,std::uint64_t){return false;}
#endif
struct Input {
    Gear selected=Gear::none;
    std::uint64_t pressSerial=0; // monotonic per authority epoch; only a gear press changes it
    bool held=false,reel=false,grounded=false,allowed=false,paused=false;
    bool separateMotor=false, ascend=false, descend=false;
    bool boost=false, pickerHook=false;
    float units=40.f;
    float gravity=800.f;
    Vec position,eye,aim,wish; // horizontal wish scaled to [-1,1]
    Vec selectedRocketAim{};
    bool aimedRocket=false;
};
struct Resources {
    float fuel=100, regenDelay=0, recovery=0;
    int rockets=3; // starting allocation; host saves per actor and refills at an approved supply point
    bool exhausted=false;
};
struct Runtime {
    jettravel243::Motor motor;
    float hookRecovery=0.f;
    Resources resources; // persist independently of input selection or mode
    unsigned long long lastPress=0, fireToken=0, rocketToken=0;
    bool line=false,jetActive=false;
    float ropeLength=0,fireLeft=0,rocketLeft=0;
    float jetCueDelay=0,trailRemainder=0;
    int anchorSupport=-1,ledgeStage=0; float ledgeTime=0; Vec anchorNormal,ledgeUp,ledgeOver;
    Vec anchor,rocketPosition,rocketDir;
    std::vector<Target> caught;
    void interruptFlight(){motor={};jetActive=false;jetCueDelay=0.f;}
    void interrupt(){
        interruptFlight(); hookRecovery=0.f;
        line=false; jetActive=false; jetCueDelay=0; trailRemainder=0; fireLeft=0; rocketLeft=0; caught.clear();
    }
    void drain(float amount){
        resources.fuel=std::max(0.0f,resources.fuel-amount);
        resources.regenDelay=1.0f;
        if(resources.fuel<=0.001f){resources.fuel=0;resources.exhausted=true;}
    }
    void victims(World& w,Host& host,Gear kind,std::uint64_t token,Vec origin,
                 Vec aim,float radius,std::vector<Target>& seen){
        for(Target t:w.nearby(origin,radius)){
            if(t.entity<0 || !w.hostile(t) || std::find(seen.begin(),seen.end(),t)!=seen.end()) continue;
            const Vec delta=w.center(t)-origin;
            if(length(delta)>radius || (kind==Gear::flame && dot(unit(delta),aim)<0.8660254f)) continue;
            if(!w.visible(origin,t)) continue;
            seen.push_back(t);
            host.contact({kind,token,t,origin});
        }
    }
    void step(float dt,const Input& in,Vec& velocity,World& w,Host& host){
        if(in.paused) { interrupt(); return; }
        const bool fresh=in.pressSerial && in.pressSerial>lastPress;
        if(fresh) lastPress=in.pressSerial;
        if(!in.allowed){interrupt();return;}
        if(!(dt>0 && dt<=0.1001f)) return; // caller splits larger simulation intervals
        const Vec aim=unit(in.aim);
        const bool eligible=in.selected!=Gear::none && host.equippedAndTrained(in.selected);
        resources.recovery=down(resources.recovery,dt);
        const bool fueled=!resources.exhausted && resources.fuel>0.f;
        // JETFLIGHT50: the hosted motor runs independently of the wrist fuel pool.
        const bool thrust=in.separateMotor ? motor.running :
            fueled && eligible && in.selected==Gear::jet && in.held;
        jetActive=thrust;
        if(thrust){
            constexpr float wristFuelRate=20.f;
            const float seconds=in.separateMotor ? dt : std::min(dt,resources.fuel/wristFuelRate);
            Vec wish={in.wish.x,in.wish.y,0};
            if(length(wish)>1) wish=unit(wish);
            // Retail Pmove integrates a swept velocity. Only the hosted jet branch owns gravity here.
            const float speed=in.separateMotor ? (in.boost ? 24.f : jettravel243::planarSpeed)*in.units /* ROUND34: boost was 11 */ : 340.f;
            velocity.z=in.separateMotor ? motor.vertical(velocity.z,seconds,in.units,in.ascend,in.descend)
                                        : std::min(420.0f,velocity.z+1500.0f*seconds);
            velocity.x+=(wish.x*speed-velocity.x)*std::min(1.0f,(in.separateMotor ? 9.f : 5.f)*seconds);
            velocity.y+=(wish.y*speed-velocity.y)*std::min(1.0f,(in.separateMotor ? 9.f : 5.f)*seconds);
            if (!in.separateMotor) {
                drain(seconds*wristFuelRate);
                jetCueDelay-=seconds;
                while(jetCueDelay < -0.000001f){
                    w.effect(Cue::jet,in.position,in.position);
                    jetCueDelay+=.100f;
                }
            }
        }else{
            jetCueDelay=0;
            const float rechargeTime=std::max(0.0f,dt-resources.regenDelay);
            resources.regenDelay=down(resources.regenDelay,dt);
            if (in.separateMotor && host.equippedAndTrained(Gear::jet)) {
                if (in.grounded) resources.fuel=std::min(100.f,resources.fuel+dt*(100.f/6.f));
                else if (in.ascend && velocity.z<0.f) {
                    velocity.z=std::max(velocity.z,-2.f*in.units);
                    resources.fuel=std::min(100.f,resources.fuel+dt);
                }
            } else if(in.grounded) resources.fuel=std::min(100.0f,resources.fuel+12.0f*rechargeTime);
            if(resources.fuel>=25) resources.exhausted=false;
        }

        hookRecovery=down(hookRecovery,dt);
        if(!eligible || in.selected!=Gear::hook || !in.held) line=false;
        if(eligible && fresh && in.selected==Gear::hook && in.held && length(aim)>0 &&
           (!in.separateMotor || hookRecovery<=0.f)){
            if(in.separateMotor) hookRecovery=.35f;
            const Vec to=in.eye+aim*(in.separateMotor ? 40.f*in.units : 768.f);
            const Trace hit=in.pickerHook ? w.tetherTrace(in.eye,to) : w.trace(in.eye,to);
            if(hit.hit && hit.staticWorld && !hit.sky && !hit.solidStart){
                anchor=hit.end; anchorNormal=hit.normal; anchorSupport=hit.support; ledgeStage=0; ropeLength=length(anchor-in.position);
                line=ropeLength>36.0f && (!in.separateMotor || ropeLength<=40.f*in.units+36.f);
                if(line) w.effect(Cue::latch,anchor,anchor+hit.normal);
            } else if (hit.hit && !hit.sky && !hit.solidStart && hit.target.entity > 0 && (in.pickerHook ? w.pickerHit(hit.target) : w.latchActor(hit.target))) {
                line = false;
                w.effect(Cue::cable,in.eye,hit.end);
                w.effect(Cue::latch, hit.end, hit.end + hit.normal);
            }
        }
        if (!line) ledgeStage=0;
        if (line && in.pickerHook && !ledgeStage && length(anchor-in.position)<1.55f*in.units &&
            w.ledge(in.position,anchor,anchorNormal,in.units,ledgeUp,ledgeOver)) {
            ledgeStage=1;ledgeTime=.5f;
        }
        if (line && ledgeStage) {
            ledgeTime-=dt;
            const Vec goal=ledgeStage==1 ? ledgeUp : ledgeOver;
            const Vec delta=goal-in.position;
            const float gap=length(delta);
            if (ledgeTime<=0.f || !w.tetherStep(in.position,goal)) {line=false;ledgeStage=0;}
            else if (gap<.1f*in.units) {
                if (++ledgeStage>2) {line=false;ledgeStage=0;velocity={};}
            } else velocity=unit(delta)*std::min(5.f*in.units,gap/dt);
            if (line) w.effect(Cue::cable,in.eye,anchor);
        } else if(line){
            Vec radial=anchor-in.position;
            float distance=length(radial);
            const Trace segment=in.pickerHook ? w.tetherTrace(in.eye,anchor+unit(anchor-in.eye)*2.f) : w.trace(in.eye,anchor);
            if (in.pickerHook && (!segment.hit || segment.sky || !segment.staticWorld || segment.support!=anchorSupport)) {
                line=false; return;
            }
            if(distance<=36 || (in.separateMotor && !(distance<=40.f*in.units+36.f)) || segment.solidStart ||
               (segment.hit && length(segment.end-anchor)>4)){
                line=false;
            }else{
                const Vec unassisted=velocity;
                radial=unit(radial);
                if(in.reel) ropeLength=std::max(32.0f,ropeLength-(in.pickerHook ? 13.f*in.units : 320.f)*dt);
                // Remove outward radial speed when taut; preserve tangent for swinging.
                const float constraint=std::min(600.0f,(distance-ropeLength)/dt);
                if(distance>=ropeLength-0.1f && dot(velocity,radial)<constraint){
                    const float speed=dot(velocity,radial);
                    const float impulse=in.separateMotor ?
                        playerjet148::tetherImpulse(speed,distance-ropeLength,dt) : constraint-speed;
                    velocity=velocity+radial*impulse;
                }
                if (in.pickerHook && !w.tetherStep(in.position,in.position+velocity*dt)) {
                    line=false;velocity=unassisted;
                } else w.effect(Cue::cable,in.eye,anchor);
            }
        }
        if(in.pressSerial && in.selected!=Gear::none) KJA_WRIST355_TRACE(int(in.selected),int(eligible),int(fresh),float(resources.recovery),float(rocketLeft),float(length(aim)));
        if(eligible && fresh && resources.recovery<=0 && length(aim)>0){
            const Gear k=in.selected;
            const bool flame=k==Gear::flame && !resources.exhausted && resources.fuel>=20;
            // WRIST355: the launcher's own charges (KOTOR side) are the ammunition; the old JA pool no longer blocks a paid shot.
            const bool rocket=k==Gear::rocket && rocketLeft<=0 && prepareNativePlayerRocket(host,in.eye);
            if(flame || rocket || k==Gear::bolt){
                const std::uint64_t token=host.reserve(k,in.pressSerial);
                if(token){
                    resources.recovery=3.0f; // one campaign round; native queue can impose longer recovery
                    if(flame){
                        drain(20);fireLeft=0.45f;fireToken=token;caught.clear();
                        w.effect(Cue::flame,in.eye,in.eye+aim*160);
                    }else if(rocket){
                        if(resources.rockets>0)--resources.rockets;
                        rocketLeft=2.0f;rocketPosition=in.eye;
                        rocketDir=aim;rocketToken=token;trailRemainder=0;
                        launchNativePlayerRocket(host,token,in.eye,aim);
                        w.effect(Cue::rocketLaunch,in.eye,in.eye+aim);
                    }else{
                        const Trace hit=w.trace(in.eye,in.eye+aim*1200.0f);
                        w.effect(Cue::bolt,in.eye,hit.end);
                        if(hit.hit && !hit.solidStart && hit.target.entity>=0 && w.hostile(hit.target))
                            host.contact({k,token,hit.target,hit.end});
                    }
                }
            }
        }
        if (fireLeft>0 && !eligible && !in.separateMotor) { fireLeft=0; caught.clear(); }
        if(fireLeft>0){
            if(!host.equippedAndTrained(Gear::flame)){fireLeft=0;caught.clear();}
            else{
                victims(w,host,Gear::flame,fireToken,in.eye,aim,160,caught);
                fireLeft=down(fireLeft,dt);
            }
        }
        if(rocketLeft>0 && nativePlayerRocketLaunched(host,rocketToken)) rocketLeft=down(rocketLeft,dt);
        else if(rocketLeft>0){
            const Trace hit=w.trace(rocketPosition,rocketPosition+rocketDir*(800*std::min(dt,rocketLeft)));
            const float distance=length(hit.end-rocketPosition);
            float next=48.0f-trailRemainder;
            while(next<=distance){
                Vec point=rocketPosition+rocketDir*next;
                w.effect(Cue::rocketTrail,point,point-rocketDir);
                next+=48.0f;
            }
            trailRemainder=48.0f-(next-distance);
            rocketPosition=hit.end;
            rocketLeft=down(rocketLeft,dt);
            if(hit.hit || hit.solidStart){
                const float remaining=rocketLeft;
                rocketLeft=0;
                if(hit.hit && !hit.sky && !hit.solidStart && hit.target.entity>=0 &&
                   host.transferRocket(rocketToken,hit.target,hit.end,remaining,dt)) return;
                if(!hit.sky && !hit.solidStart){
                    w.effect(Cue::rocketImpact,hit.end,hit.end+hit.normal);
                    // Bias toward open space so the contact wall cannot occlude its own blast.
                    std::vector<Target> seen;
                    victims(w,host,Gear::rocket,rocketToken,hit.end+hit.normal*1.0f,{},128,seen);
                }
            }
        }
    }
};
} // namespace bhgear

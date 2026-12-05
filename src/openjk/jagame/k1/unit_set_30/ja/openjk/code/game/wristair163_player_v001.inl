// Included inside bhgear in the original player movement implementation.
namespace playerWrist {
namespace wa=::wristair163;
inline wa::Channel bus;
struct Use {
    wa::Key key{};
    wa::Ability kind=wa::Invalid;
    float units=0.f;
    bool mounted=false, drawn=false;
};
inline Use use;
struct HookPress {
    wa::Key key{};
    uint32_t item=0;
    uint64_t edge=0;
    bool released=false;
};
inline HookPress hook;
struct Burst {
    wa::Key key{};
    int due=0;
    unsigned pulse=0;
    Target target{};
};
inline Burst burst;

inline uint64_t clock() {
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    return uint64_t(now.QuadPart);
}

inline uint64_t frequency() {
    LARGE_INTEGER freq{};
    QueryPerformanceFrequency(&freq);
    return uint64_t(freq.QuadPart);
}

inline void observe(wa::Key key,wa::Ability kind,float units) {
    const bool previous=key.matches(use.key) && use.kind==kind && use.mounted;
    wa::Sample sample{};
    const bool required=key.cue && bus.open(false) && bus.data->pid==key.host &&
        bus.read(wa::playerSlot,sample) && key.matches(sample.key) && sample.item;
    use={key,kind,units,required||previous,false};
}

inline void adapt(Input& in,Runtime& state) {
    if (!use.mounted) return;
    wa::Sample sample{};
    LARGE_INTEGER now{}, frequency{};
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&frequency);
    const auto aim=unit(in.aim);
    const bool fresh=std::isfinite(use.units) && use.units>0.f && bus.read(wa::playerSlot,sample) &&
        wa::freshPose(sample,use.key,use.kind,uint64_t(now.QuadPart),uint64_t(frequency.QuadPart));
    if (use.kind!=wa::Grapple && length(aim)>.5f) {
        // WRIST355: the fitted arm clip does not point at the crosshair, so every paid rocket and bolt was dropped. The shot
        // leaves the fitted muzzle (or the raised forearm) and flies where the player aims.
        in.eye=fresh ? xyz(sample.origin)*use.units : in.eye+aim*14.f;
        in.aim=aim;
        use.drawn=true;
        return;
    }
    if (fresh) {
        const Vec axis=xyz(sample.axis);
        if (dot(aim,axis)>=.9781476f) {
            in.eye=xyz(sample.origin)*use.units;
            in.aim=axis;
            use.drawn=true;
            return;
        }
    }
    // A granted native use can miss. Never migrate that cue back to an eye trace.
    in.pressSerial=0;
    if (use.kind==wa::Flame) { state.fireLeft=0.f; state.caught.clear(); }
    if (use.kind==wa::Grapple) state.line=false;
}

inline bool hookInput(Input& in,wa::Key identity,float units) {
    if (in.selected!=Gear::hook || !in.held) {
        if (hook.key.cue) bus.publish(wa::hookRequest,{},false);
        hook={};
        return false;
    }
    wa::Sample offer{};
    const auto now=clock();
    identity.cue=1;
    const bool ready=bus.open(false) && bus.data->pid==identity.host &&
        bus.read(wa::hookReady,offer) && identity.matches(offer.key) && offer.item &&
        offer.stamp && offer.stamp<=now && now-offer.stamp<=frequency()/8;
    if (!ready && !hook.key.cue) return false;
    const auto edge=in.pressSerial;
    in.pressSerial=0;
    if (ready && edge && edge!=hook.edge) {
        identity.cue=0x80000000u | (uint32_t(edge)&0x7fffffffu);
        hook={identity,offer.item,edge,false};
    }
    identity.cue=hook.key.cue;
    if (!identity.matches(hook.key)) { hook={}; return true; }
    if (ready && hook.item==offer.item) {
        wa::Sample request{};
        request.key=hook.key; request.item=hook.item; request.kind=wa::Grapple; request.stamp=now;
        bus.publish(wa::hookRequest,request,false);
    }
    use={hook.key,wa::Grapple,units,true,false};
    wa::Sample sample{};
    if (!hook.released && ready && bus.read(wa::playerSlot,sample) &&
        sample.item==hook.item && sample.elapsed>=480 &&
        wa::freshPose(sample,hook.key,wa::Grapple,now,frequency())) {
        in.pressSerial=hook.edge;
        hook.released=true;
    }
    return true;
}

inline bool arm(uint32_t cue) {
    if (!use.drawn || use.kind!=wa::Bolt || use.key.cue!=cue) return false;
    burst={use.key,level.time+88,1};
    return true;
}

inline bool submitBolt(uint32_t cue,unsigned pulse,Target target) {
    if (!use.drawn || use.kind!=wa::Bolt || cue!=use.key.cue || pulse<1 || pulse>wa::pulseCount ||
        !use.key.matches(burst.key)) return false;
    if (pulse==1) burst.target=target;
    else if (!(burst.target==target)) return true;
    wa::Sample sample{};
    if (!bus.read(wa::playerSlot,sample) ||
        !wa::freshPose(sample,use.key,wa::Bolt,clock(),frequency())) return true;
    sample.frame=pulse;
    sample.target=target.native; sample.targetGen=target.generation;
    sample.stamp=clock();
    bus.publish(wa::firstPulse+pulse-1,sample,false);
    return true;
}

inline void extraPulse(gentity_t* ent,SpPort& port,World& world,const Input& in) {
    if (!burst.pulse) return;
    if (!use.drawn || in.selected!=Gear::bolt || !burst.key.matches(use.key) ||
        level.time-burst.due>95) { burst={}; return; }
    if (level.time<burst.due) return;
    const unsigned pulse=++burst.pulse;
    const auto hit=world.trace(in.eye,in.eye+unit(in.aim)*1200.f);
    if (!hit.solidStart && !hit.sky) {
        port.present(ent,Cue::bolt,in.eye,hit.end);
        if (hit.hit && hit.target.entity>=0 && world.hostile(hit.target)) {
            const uint64_t token=uint64_t(use.key.cue)|(uint64_t(pulse)<<32);
            port.hostFor(ent).contact({Gear::bolt,token,hit.target,hit.end});
        }
    }
    if (pulse>=wa::pulseCount) burst={};
    else burst.due+=88;
}
}

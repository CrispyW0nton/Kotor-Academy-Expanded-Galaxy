// Included inside kja_calo_host, immediately before the hunter pose implementation.
namespace mountedWrist {
namespace wa = ::wristair163;
namespace wp = kja_pose;
struct Rotation { float q[4]; };
struct Motion {
    const char* name;
    unsigned release;
    float duration;
    unsigned intervals;
    const Rotation (*frames)[12];
};
struct Fit {
    const char* model;
    float p[3], q[4], forearm;
    bool playerOnly;
    Motion clips[5];
};
#include "wristair163_tracks_v001.inl"
struct RightFit {
    const char* model;
    float p[3],q[4],forearm;
    Motion clips[5];
};
#include "wristair_right_v001.inl"
#include "wristair_right61_v001.inl" // Right sleeve launcher wa163r_* + its rows

struct Seat {
    hn::IO io;
    hc::Registry<hn::IO> gear{io};
    wa::Key key{};
    wa::Sample shot{}, recentShots[8]{};
    unsigned nextShot=0;
    kja_fpv01::Root root{};
    wp::T bodyWorld{}, stunAim{};
    const Fit* fit=nullptr;
    const RightFit* right=nullptr;
    const Motion* motion=nullptr;
    uintptr_t body=0;
    uint64_t start=0, hookBeat=0, paidAt=0;
    uint32_t target=0, targetGen=0, item=0, serial=0, revision=0;
    uint32_t stagedFrame=~0u, committedFrame=~0u;
    wa::Ability kind=wa::Invalid;
    const char* captureRefusal=nullptr;
    bool reported=false;
    bool paid=false, liveFlame273=false, stunBeam=false, flameOutlet=false;
    bool rgear61=false; // The mounted gear is the right sleeve's own wa163r_* model
    unsigned pulses=0, available=0;
    uint32_t boltTarget=0, boltGeneration=0;
};
const char* forearm(const Seat& a) { return a.right?"rforearm_g":"lforearm_g"; }
const char* handHook(const Seat& a) { return a.right?"rhand_g":"lhand_g"; }
unsigned forearmIndex(const Seat& a) { return a.right?10:5; }
hc::TRS mountLocal(const Seat& a) {
    const auto* p=a.right?a.right->p:a.fit->p;
    const auto* q=a.right?a.right->q:a.fit->q;
    return {{p[0],p[1],p[2]},{q[3],q[0],q[1],q[2]}};
}
static_assert(kja_calo::Slots==wa::npcCount,"Wrist slot ownership");
Seat seats[wa::slots];
wa::Channel bus;
wa::Key lastHook;
bool enabled=false, trace=false;
constexpr const char* gearNames[]={"wa163_flame","wa163_rocket","wa163_bolt","wa163_hook","wa163_rocket"};
constexpr wp::V ports[]={{.108,.019,.074},{.1,0,.08},{.118,0,.083},{.0985,0,.075},{.1,0,.08}};

bool worldHook(uintptr_t gob,const char* node,wp::T& result);
bool readHook(uintptr_t gob,const char* node,wp::T& result) {
    return worldHook(gob,node,result);
}

wa::Ability ability(uint32_t move,bool air=false) {
    switch (move) {
    case kja_calo::Flame: return wa::Flame;
    case kja_calo::Rocket: return air?wa::AirMissile:wa::Missile;
    case kja_calo::Stun: // Reuse only the fitted beam pose and exit.
    case kja_calo::Bolt: return wa::Bolt;
    case kja_calo::Grapnel: return wa::Grapple;
    default: return wa::Invalid;
    }
}

bool current(const Seat& a) {
    return a.body && mdjet13s1::body_now(a.key.actor)==a.body && hn::root(a.body).same(a.root);
}

void retire(unsigned index,bool world) {
    auto& a=seats[index];
    if (a.gear.size()) {
        if (world && hn::guard() && current(a)) a.gear.release_all(a.body);
        else a.gear.forget_all();
    }
    if (a.shot.stamp || (index==wa::playerSlot && a.motion)) {
        wa::Sample invalid{};
        if (index==wa::playerSlot) {
            invalid.key=a.key;
            invalid.key.cue=a.serial;
            invalid.kind=a.kind;
            invalid.item=a.item;
        }
        bus.publish(index,invalid);
    }
    a.shot={};
    a.liveFlame273=false;
    a.stunBeam=false;
    a.flameOutlet=false;
    for (auto& sample:a.recentShots) sample={};
    a.nextShot=0; a.motion=nullptr; a.right=nullptr; a.stagedFrame=a.committedFrame=~0u;
}

bool poseAllowed(const kja_enemy::Runtime& rt,unsigned i) {
    const auto& s=rt.slot[i];
    const auto& p=s.pose;
    return rt.in.action && rt.in.requested && rt.in.pose && rt.in.focus && !rt.in.scripted &&
        !rt.in.loading && !rt.in.paused && !rt.in.gui && rt.peer_fresh &&
        rt.owner.slot[i].state==KJA_NPC_OWNED && p.lease.owned && p.ready && !p.held_dead &&
        !s.transform_only && s.active_echo && !kja_stun::held(s.effects.mask) &&
        !(s.status.flags&(KJA_NPC_S_HELD|KJA_NPC_S_KNOCKDOWN)) &&
        p.rendered_actor(s.grant);
}

bool exactMotion(uintptr_t gob,const char* name) {
    __try {
        using Find=uintptr_t(__cdecl*)(uintptr_t,const char*);
        auto find=reinterpret_cast<Find>(0x4dcf50);
        for (auto offset:{0x90u,0x84u}) {
            const auto model=kja_droid_native::at<uintptr_t>(gob,offset);
            const auto clip=model?find(model,name):0;
            if (clip && !_stricmp(reinterpret_cast<const char*>(clip+8),name)) return true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return false;
}

const Fit* fitFor(uintptr_t body,bool player=false) {
    char name[33]{};
    if (!body || !hn::model_name(body,name)) return nullptr;
    for (const auto& fit:fits) if ((!fit.playerOnly || player) && !_stricmp(name,fit.model)) return &fit;
    if (player) for (const auto& fit:additionalPlayerFits) if (!_stricmp(name,fit.model)) return &fit;
    if (player) {
        wp::T elbow{},hand{};
        if (readHook(body,"lforearm_g",elbow) && readHook(body,"lhand_g",hand)) {
            const double span=wp::length(hand.p-elbow.p);
            if (span>=.14 && span<=.42) return &additionalPlayerFits[0];
        }
    }
    return nullptr;
}

bool enroll(kja_enemy::Runtime& rt,unsigned i,bool candidate) {
    auto& a=seats[i];
    const auto& s=rt.slot[i];
    const auto& g=s.grant;
    const auto body=s.gob;
    const auto* known=enabled && candidate && hn::guard() && body &&
        body==mdjet13s1::body_now(g.object_id) ? fitFor(body) : nullptr;
    const auto* fit=known && body==s.pose.gob && poseAllowed(rt,i) ? known : nullptr;
    const wa::Key identity{rt.out.host_epoch,g.object_id,g.generation,g.owner_epoch,rt.area,1};
    const auto root=fit?hn::root(body):kja_fpv01::Root{};
    if (fit!=a.fit || (fit && body!=a.body) || !identity.matches(a.key) || a.revision!=g.loadout_revision ||
        (fit && !root.same(a.root))) {
        retire(i,!rt.in.loading);
        a.serial=0;
        a.body=fit?body:0;
        a.fit=fit;
        a.root=root;
        a.key=identity;
        a.revision=g.loadout_revision;
        a.available=0;
        if (fit && root.part && a.io.hook_exists(body,"lforearm_g")) {
            for (unsigned k=0;k<wa::Invalid;++k)
                if (packModelAvailable(gearNames[k]) && exactMotion(body,fit->clips[k].name))
                    a.available|=1u<<k;
        }
    }
    return known!=nullptr;
}

bool offered(unsigned i,uint32_t attack,bool airborne) {
    const auto kind=ability(attack,airborne);
    return kind!=wa::Invalid && (seats[i].available&(1u<<kind))!=0;
}

// The right sleeve's own launcher only on the rows fitted for it, and only when every wa163r model ships.
bool right61Ready() {
    if (!rightport61) return false;
    for (const auto* name:gearNamesRight) if (!packModelAvailable(name)) return false;
    return true;
}
bool right61Row(const RightFit* r) { return r && r>=rightFits61 && r<rightFits61+sizeof(rightFits61)/sizeof(rightFits61[0]); }
const wp::V& gearPort(const Seat& a,unsigned k) { return a.rgear61?portsRight[k]:ports[k]; }

bool mounted(Seat& a,wa::Ability kind) {
    if (!current(a) || !a.fit || kind>=wa::Invalid) return false;
    wp::T elbow{}, hand{};
    const float length=a.right?a.right->forearm:a.fit->forearm;
    if (!readHook(a.body,forearm(a),elbow) || !readHook(a.body,handHook(a),hand) ||
        std::fabs(wp::length(hand.p-elbow.p)-length)>.025f) return false;
    const unsigned gearKind=a.flameOutlet ? wa::Flame : kind;
    a.rgear61=right61Row(a.right) && right61Ready();
    const auto* model=a.rgear61?gearNamesRight[gearKind]:gearNames[gearKind];
    if (!packModelAvailable(model)) return false;
    const hc::Socket socket{forearm(a),mountLocal(a),true};
    const auto result=a.gear.ensure(0,a.key.actor,a.body,hc::Stow::back,model,socket,a.key.epoch);
    const auto child=a.gear.rec[0].child;
    return (result==hc::Result::ok || result==hc::Result::kept) && a.gear.mine(a.body,child) &&
        packScene(a.body,child) && a.io.hook_exists(child,"wa163_exit");
}

bool begin(unsigned i,const kja_calo::Status& peer,const BetaDevice& device,bool airborne) {
    auto& a=seats[i];
    const auto kind=ability(peer.kitAttack,airborne);
    if (!a.fit || !device.id || !device.uses || kind==wa::Invalid) return false;
    if (a.serial!=peer.kitTell) {
        if (!wa::advances(a.serial,peer.kitTell)) return false;
        retire(i,true);
        a.serial=peer.kitTell;
        a.kind=kind;
        a.stunBeam=peer.kitAttack==kja_calo::Stun && device.spell==116;
        a.flameOutlet=a.stunBeam && device.slot==0;
        if (a.stunBeam && !readHook(mdjet13s1::body_now(peer.action),"torsoUpr_g",a.stunAim)) return false;
        a.item=device.id;
        a.target=peer.action;
        a.targetGen=peer.caloJetThrust;
        a.start=0;
        a.paidAt=0;
        a.captureRefusal=nullptr;
        a.reported=false;
        const auto& clip=a.fit->clips[kind];
        const bool exact=exactMotion(a.body,clip.name);
        const bool attached=exact && mounted(a,kind);
        if (trace) log("WRISTAIR163 grant host=%u actor=%08x gen=%u epoch=%u area=%08x cue=%u target=%08x tgen=%u item=%08x slot=%x spell=%u uses=%u body=%s attached=%d",
            a.key.host,a.key.actor,a.key.generation,a.key.epoch,a.key.area,a.serial,a.target,a.targetGen,
            device.id,device.slot,device.spell,unsigned(device.uses),a.fit->model,int(attached));
        if (trace) log("WRISTAIR163 clip actor=%08x gen=%u epoch=%u cue=%u clip=%s release_ms=%u airborne=%d exact=%d",
            a.key.actor,a.key.generation,a.key.epoch,a.serial,clip.name,clip.release,int(airborne),int(exact));
        if (!attached) { retire(i,true); return false; }
        a.start=GetTickCount64();
        a.motion=&clip;
    }
    return a.motion && a.item==device.id && a.target==peer.action && a.targetGen==peer.caloJetThrust;
}

uint64_t age(const Seat& a) {
    return GetTickCount64()-a.start;
}

void paid(unsigned i) {
    seats[i].paidAt=GetTickCount64();
}

bool needsSupport(const Seat& a) {
    return a.target && (a.kind==wa::Missile || a.kind==wa::AirMissile || a.kind==wa::Bolt);
}

unsigned playhead(const Seat& a) {
    const auto elapsed=unsigned(age(a));
    if (a.liveFlame273)
        return std::min(elapsed,a.motion->release);
    if (!a.target || &a==&seats[wa::playerSlot]) return elapsed;
    if (!a.paidAt) return std::min(elapsed,a.motion->release);
    return a.motion->release+unsigned(GetTickCount64()-a.paidAt);
}

void monitor(kja_enemy::Runtime& rt,unsigned i) {
    auto& a=seats[i];
    if (!a.motion) return;
    const auto maxAge=a.kind==wa::Grapple ? 1850u : unsigned(a.motion->duration*1000.f)+100u;
    const auto creature=nat::creature(a.target);
    const auto* rule=a.kind==wa::Flame ? kja_bhkitbeta::find(kja_calo::Flame) :
        (a.kind==wa::Missile || a.kind==wa::AirMissile) ? kja_bhkitbeta::find(kja_calo::Rocket) : nullptr;
    const bool targetSafe=a.stunBeam ? !beam294SceneIssue(rt,a.key.actor,a.target,a.targetGen) :
        rule ? !betaTargetSceneIssue(rt,a.key.actor,a.target,a.targetGen,rule) : betaActorSafe(rt,a.target,creature);
    if ((!a.paidAt && age(a)>kja_bhkitbeta::tellExpiryMs) || playhead(a)>maxAge || !current(a) || !poseAllowed(rt,i) ||
        !targetSafe ||
        !kja_bhkitbeta::targetMatches(rt.player,a.target,a.targetGen,rt.generation(a.target)) ||
        !nat::is_enemy(a.key.actor,a.target)) retire(i,!rt.in.loading);
}

bool live(Seat& a) {
    return a.motion && current(a) && a.gear.mine(a.body,a.gear.rec[0].child) &&
        packScene(a.body,a.gear.rec[0].child);
}

wp::T fitTransform(const Seat& a) {
    const auto* p=a.right?a.right->p:a.fit->p;
    const auto* q=a.right?a.right->q:a.fit->q;
    auto pose=wp::quaternion(q[0],q[1],q[2],q[3]);
    pose.p={p[0],p[1],p[2]};
    return pose;
}

bool release(unsigned i,const BetaDevice& device,uint64_t stamp,uint64_t frequency) {
    auto& a=seats[i];
    auto key=a.key;
    key.cue=a.serial;
    if (!live(a) || a.shot.elapsed<a.motion->release || a.item!=device.id ||
        !wa::qualified(a.shot,key,a.target,a.targetGen,a.kind,stamp,frequency)) return false;
    wp::T chest{};
    if (!readHook(mdjet13s1::body_now(a.target),"torsoUpr_g",chest)) return false;
    const float point[]={float(chest.p.x),float(chest.p.y),float(chest.p.z)};
    return wa::pointsAt(a.shot,point);
}

bool preparedRocket(unsigned i,const BetaDevice& device,const kja_calo::HitWindow& proof,
                    uint64_t stamp,uint64_t frequency) {
    auto& a=seats[i];
    auto key=a.key;
    key.cue=a.serial;
    if (!live(a) || device.id!=a.item ||
        (a.kind!=wa::Missile && a.kind!=wa::AirMissile) ||
        proof.count!=kja_bhkitbeta::mountedRocketPreparedFields ||
        proof.targets[0].id!=a.target || proof.targets[0].generation!=a.targetGen ||
        proof.targets[1].id!=a.serial || proof.targets[1].generation!=a.item ||
        !proof.targets[3].generation) return false;
    const uint64_t sampleStamp=proof.targets[2].generation|(uint64_t(proof.targets[3].id)<<32);
    for (const auto& measured:a.recentShots) {
        if (measured.frame!=proof.targets[2].id || measured.stamp!=sampleStamp) continue;
        wp::T chest{};
        if (measured.elapsed<a.motion->release ||
            !wa::qualified(measured,key,a.target,a.targetGen,a.kind,stamp,frequency) ||
            !readHook(mdjet13s1::body_now(a.target),"torsoUpr_g",chest)) return false;
        const float point[]={float(chest.p.x),float(chest.p.y),float(chest.p.z)};
        return wa::pointsAt(measured,point);
    }
    return false;
}

void capture(unsigned i,uintptr_t body,uint32_t frame);

void place(uintptr_t child) {
    for (auto& a:seats) {
        if (!a.motion || !a.fit || !a.gear.owned(child) || !live(a)) continue;
        const bool placed=a.io.place(child,mountLocal(a));
        const auto i=unsigned(&a-seats);
        if (placed && i<wa::npcCount && poseAllowed(kja_enemy::runtime,i)) {
            const auto frame=kja_enemy::runtime.slot[i].pose.render_frame;
            if (a.committedFrame==frame) capture(i,a.body,frame);
        }
        return;
    }
}

void apply(Seat& a,wp::Cache& cache,wp::PartTRS* next,uint32_t frame,bool freeRight) {
    a.stagedFrame=~0u;
    if (!a.motion || cache.gob!=a.body) return;
    const float seconds=float(playhead(a))*.001f;
    const auto& clip=*a.motion;
    if (seconds>clip.duration) {
        if (a.kind==wa::Grapple) a.stagedFrame=frame; // follow the committed arm while the cable retracts
        return;
    }
    const auto& map=*cache.map;
    int indices[12];
    std::fill_n(indices,12,-1);
    for (int j=0;j<map.count;++j) for (unsigned k=0;k<12;++k)
        if (!_stricmp(map.entries[j].name,jointNames[k])) {
            if (indices[k]>=0) return;
            indices[k]=j;
        }
    const float cursor=seconds/clip.duration*clip.intervals;
    const unsigned lo=std::min(unsigned(cursor),clip.intervals-1);
    const float blend=std::clamp(std::min(seconds,clip.duration-seconds)/.045f,0.f,1.f);
    if (a.target && needsSupport(a))
        for (unsigned k=7;k<12;++k)
            if (indices[k]<0 || !wp::unit_trs(next[indices[k]])) return;
    const unsigned required[]={1,a.right?8u:3u,forearmIndex(a),forearmIndex(a)+1};
    for (auto k:required) if (indices[k]<0 || !wp::unit_trs(next[indices[k]])) return;
    // The two-arm donor supplies the stabilizer. A separately owned pistol has
    // its own right chain and is solved after the torso and sleeve tracks.
    for (unsigned k=0;k<(freeRight && !needsSupport(a) && !a.right?7u:12u);++k) {
        if (indices[k]<0) continue;
        auto& part=next[indices[k]];
        const auto& x=clip.frames[lo][k].q;
        const auto& y=clip.frames[lo+1][k].q;
        if (!wp::unit_trs(part) || (x[0]==0.f && x[1]==0.f && x[2]==0.f && x[3]==0.f)) continue;
        auto from=part, to=part;
        for (unsigned c=0;c<4;++c) {
            from.q[c]=x[(c+3)%4];
            to.q[c]=y[(c+3)%4];
        }
        part=wp::mix(part,wp::mix(from,to,std::clamp(cursor-lo,0.f,1.f)),blend);
    }
    wp::T chest{}, local[wp::max_nodes]{}, global[wp::max_nodes]{};
    if (a.stunBeam) chest=a.stunAim;
    if (a.target && (a.stunBeam || readHook(mdjet13s1::body_now(a.target),"torsoUpr_g",chest))) {
        for (int j=0;j<map.count;++j) local[j]=wp::from_native(next[j]);
        if (kja_hunteraim::transforms(map,local,global)) {
            const int forearm=indices[forearmIndex(a)];
            const auto sleeve=wp::mul(global[forearm],fitTransform(a));
            const auto target=wp::rotate(wp::inverse(a.bodyWorld),chest.p-a.bodyWorld.p);
            const auto exit=sleeve.p+wp::rotate(sleeve,gearPort(a,a.flameOutlet ? wa::Flame : a.kind));
            kja_hunteraim::turn_joint(map,local,global,forearm,
                kja_hunteraim::swing(wp::rotate(sleeve,wp::V{1,0,0}),target-exit,25.*blend));
            next[forearm]=wp::native(local[forearm],&next[forearm]);
        }
    }
    if (a.right && !a.target) {
        // The stock Mira pose supplies the anticipation and hold. Align its
        // fitted barrel to the same aim the peer samples before paying a shot.
        const auto& view=pose_stream.paired;
        const double pitch=view.view_pitch_deg*.0174532925199433;
        const double yaw=view.view_yaw_k2;
        if (std::isfinite(pitch) && std::isfinite(yaw) && readHook(a.body,a.fit->model,chest)) {
            for (int j=0;j<map.count;++j) local[j]=wp::from_native(next[j]);
            if (kja_hunteraim::transforms(map,local,global)) {
                const int bone=indices[forearmIndex(a)];
                const auto sleeve=wp::mul(global[bone],fitTransform(a));
                const auto aim=wp::rotate(wp::inverse(chest),wp::V{
                    std::cos(pitch)*std::cos(yaw),std::cos(pitch)*std::sin(yaw),-std::sin(pitch)});
                kja_hunteraim::turn_joint(map,local,global,bone,
                    kja_hunteraim::swing(wp::rotate(sleeve,wp::V{1,0,0}),aim,28.*blend));
                next[bone]=wp::native(local[bone],&next[bone]);
            }
        }
    }
    a.stagedFrame=frame;
}

void capture(unsigned i,uintptr_t body,uint32_t frame) {
    auto& a=seats[i];
    if (a.stagedFrame!=frame || !a.motion || body!=a.body || !live(a) ||
        (a.shot.stamp && a.shot.frame==frame)) return;
    wp::T exit{}, elbow{};
    const auto child=a.gear.rec[0].child;
    auto refuse=[&](const char* reason, double pointError=0., double boreError=0.) {
        if (trace && a.target && !a.captureRefusal && playhead(a)>=a.motion->release) {
            a.captureRefusal=reason;
            log("BHCOMBAT174 wrist render_wait host=%u actor=%08x gen=%u epoch=%u cue=%u frame=%u reason=%s"
                " WRISTNOZZLE236 child=%p point_error_m=%.4f bore_error=%.4f",
                a.key.host,a.key.actor,a.key.generation,a.key.epoch,a.serial,frame,reason,
                reinterpret_cast<void*>(child),pointError,boreError);
        }
    };
    // The body callback follows the engine's dependent-position update. That
    // sets the sleeve Gob's world anchor, while the independent child draw
    // normally applies its fitted root Part. Those callbacks need not be
    // ordered. At release, require both layers on this exact owned sleeve.
    if (i<wa::npcCount) {
        const auto fit=mountLocal(a);
        if (a.committedFrame!=frame ||
            (!a.io.placed(child,fit) && !a.io.place(child,fit)) ||
            !a.io.placed(child,fit)) { refuse("mount_commit"); return; }
    }
    if (!readHook(child,"wa163_exit",exit) || !readHook(body,forearm(a),elbow) ||
        wp::length(exit.p-elbow.p)>.48) { refuse("exit_or_forearm"); return; }
    const auto expected=wp::mul(elbow,fitTransform(a));
    const auto bore=wp::rotate(exit,wp::V{1,0,0});
    const double pointError=wp::length(exit.p-expected.p-wp::rotate(expected,gearPort(a,a.flameOutlet ? wa::Flame : a.kind)));
    const double boreError=wp::length(bore-wp::rotate(expected,wp::V{1,0,0}));
    if (!std::isfinite(pointError) || !wp::finite(bore) || pointError>.02 || boreError>.05) {
        refuse("mount_transform",pointError,boreError); return;
    }
    wa::Sample sample{};
    sample.key=a.key;
    sample.key.cue=a.serial;
    sample.frame=frame;
    sample.stamp=kja::now();
    sample.kind=a.kind;
    sample.item=a.item;
    sample.target=a.target;
    sample.targetGen=a.targetGen;
    sample.elapsed=playhead(a);
    sample.origin[0]=float(exit.p.x);sample.origin[1]=float(exit.p.y);sample.origin[2]=float(exit.p.z);
    sample.axis[0]=float(bore.x);sample.axis[1]=float(bore.y);sample.axis[2]=float(bore.z);
    a.shot=sample;
    if (i<wa::npcCount && (a.kind==wa::Missile || a.kind==wa::AirMissile || a.stunBeam) &&
        sample.elapsed>=a.motion->release)
        a.recentShots[a.nextShot++%8]=sample;
    bus.publish(i,sample);
    if (trace && !a.reported && sample.elapsed>=a.motion->release) {
        a.reported=true;
        log("WRISTAIR163 muzzle actor=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u item=%08x frame=%u ms=%u exit=%.4f,%.4f,%.4f axis=%.4f,%.4f,%.4f",
            a.key.actor,a.key.generation,a.key.epoch,a.serial,a.target,a.targetGen,a.item,frame,sample.elapsed,
            sample.origin[0],sample.origin[1],sample.origin[2],sample.axis[0],sample.axis[1],sample.axis[2]);
    }
}

const RightFit* rightFit(const Fit& fit) {
    for (const auto& right:rightFits)
        if (!_stricmp(fit.model,right.model)) return &right;
    return nullptr;
}

// A body with its own right row first (pmbis / pfbil); the span fallback fit on another body takes the generic
// row; otherwise the old lookup. Only while the right sleeve's models ship, so a missing pack keeps the old rows.
const RightFit* rightFit(uintptr_t body,const Fit& fit) {
    char name[33]{};
    if (body && right61Ready() && hn::model_name(body,name)) {
        for (const auto& right:rightFits61) if (!_stricmp(name,right.model)) return &right;
        if (&fit==&additionalPlayerFits[0] && _stricmp(name,fit.model)) return &rightFits61[rightGeneric61];
    }
    return rightFit(fit);
}

// Reopen the actual item slot for this cue. The same item may move between
// forearms, so the item ID alone cannot safely keep the rendered lease.
int playerSide(uint32_t actor,uint32_t item,wa::Ability kind) {
    __try {
        const auto owner=nat::creature(actor);
        if (!owner || !item) return 0;
        for (unsigned slot : {128u,256u}) {
            const auto worn=kja_enemy::runtime.hk47_slot(owner,slot);
            if (!worn || nat::field<uint32_t>(worn,0x14)!=item) continue;
            const bool right=slot==256u;
            if (right && kind==wa::Flame) {
                const bool all=bhgear02_host::allInOne355(worn);
                if (right61Ready()) return all?3:4; // playerGate keeps it on the right sleeve when the row has a flame clip
                if (all) return 1; // The flame keeps its arm pose
            }
            const bool expected=kind==wa::Grapple || (kind==wa::Flame && !right) ||
                ((kind==wa::Missile || kind==wa::Bolt) && right);
            return expected?(right?2:1):0;
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {}
    return 0;
}

int playerGate(uint32_t actor,uint32_t area,uint32_t epoch,uint32_t cue,uint32_t item,
               wa::Ability kind,bool airborne,bool liveFlame=false) {
    if (!enabled || kind>=wa::Invalid) return 2; // incumbent native owner
    auto& a=seats[wa::playerSlot];
    const auto body=mdjet13s1::body_now(actor);
    const auto* fit=fitFor(body,true);
    if (!fit) return 2;
    auto side=playerSide(actor,item,kind);
    if (side>=3) { // The right flame comes from the cuff only on a right-launcher row with a flame clip
        const auto* r=rightFit(body,*fit);
        side=right61Row(r) && r->clips[wa::Flame].name ? 2 : (side==3 ? 1 : 0);
    }
    if (!side) return -1;
    const auto* right=side==2?rightFit(body,*fit):nullptr;
    if (side==2 && !right) return 2;
    const wa::Key key{GetCurrentProcessId(),actor,0,epoch,area,cue};
    if (key.matches(a.key) && (a.body!=body || a.right!=right || !current(a))) {
        retire(wa::playerSlot,true);
        return -1;
    }
    if (!key.matches(a.key)) {
        retire(wa::playerSlot,true);
        a.key=key; a.serial=cue; a.body=body; a.root=hn::root(body);
        a.fit=fit; a.right=right; a.item=item; a.target=0; a.targetGen=0;
        a.kind=kind==wa::Missile && airborne ? wa::AirMissile : kind;
        a.start=GetTickCount64(); a.reported=false; a.paid=false; a.pulses=0;
        a.liveFlame273=liveFlame;
        a.boltTarget=a.boltGeneration=0;
        const auto& clip=right?right->clips[a.kind]:fit->clips[a.kind];
        const bool exact=hn::guard() && exactMotion(a.body,clip.name);
        const bool attached=exact && mounted(a,a.kind);
        if (trace) log("WRISTAIR163 player_grant actor=%08x epoch=%u area=%08x cue=%u item=%08x body=%s forearm=%s attached=%d",
            actor,epoch,area,cue,item,fit->model,forearm(a),int(attached));
        if (trace && a.right) log("WRISTAIR163 RIGHTPORT61 actor=%08x cue=%u row=%s fit=%s gear=%s kind=%d",
            actor,cue,a.right->model,fit->model,(a.rgear61?gearNamesRight:gearNames)[a.flameOutlet ? wa::Flame : a.kind],int(a.kind));
        if (trace) log("WRISTAIR163 player_clip actor=%08x epoch=%u cue=%u clip=%s release_ms=%u airborne=%d exact=%d",
            actor,epoch,cue,clip.name,clip.release,int(airborne),int(exact));
        if (!attached) { retire(wa::playerSlot,true); return 2; }
        a.motion=&clip;
    }
    if (a.item!=item) return -1;
    // In first person the own body is not drawn, so its arm pose never comes: fire without it.
    if (!live(a) || ((!a.liveFlame273 || !a.paid) && (age(a)>750 || (age(a)>320 && !a.shot.stamp)))) {
        log("WRISTFP355 actor=%08x item=%08x kind=%u age=%llu pose=%d",actor,item,unsigned(kind),age(a),int(a.shot.stamp!=0));
        retire(wa::playerSlot,true);
        return 2;
    }
    return a.shot.elapsed>=a.motion->release &&
        wa::freshPose(a.shot,key,kind,kja::now(),kja::frequency()) ? 1 : 0;
}

void playerWatch(bool allowed,uint32_t actor,uint32_t area,uint32_t epoch,uint32_t item) {
    auto& a=seats[wa::playerSlot];
    if (!a.motion) return;
    if (!allowed || a.key.actor!=actor || a.key.area!=area || a.key.epoch!=epoch ||
        !item || item!=a.item || !current(a) ||
        (a.kind==wa::Grapple ? GetTickCount64()-a.hookBeat>180 :
                             !a.liveFlame273 && age(a)>uint64_t(a.motion->duration*1000.f)+100))
        retire(wa::playerSlot,allowed);
}
}

int playerWristReady(uint32_t actor,uint32_t area,uint32_t epoch,uint32_t cue,uint32_t item,unsigned kind) {
    using namespace wristair163;
    const auto ability=kind==bhwire::Flame ? Flame : kind==bhwire::Bolt ? Bolt :
                       kind==bhwire::Rocket ? Missile : Invalid;
    return mountedWrist::playerGate(actor,area,epoch,cue,item,ability,(pose_stream.paired.flags&KJA_JA_ON_GROUND)==0);
}

int playerLiveFlameReady(uint32_t actor,uint32_t area,uint32_t epoch,uint32_t pose,uint32_t item) {
    return mountedWrist::playerGate(actor,area,epoch,pose,item,wristair163::Flame,false,true);
}

// The whipcord start point = wa163_exit of the gear mounted on the player sleeve during a
// Grapple cue (right sleeve: wa163r_hook), K2 world metres, from the shot-origin capture. False = no fresh sample (1/8 s).
bool playerCordExit62(float out[3], bool* rightSleeve) {
    const auto& a=mountedWrist::seats[wristair163::playerSlot];
    if (!out || !a.motion || a.kind!=wristair163::Grapple || !a.shot.stamp ||
        kja::now()-a.shot.stamp>=kja::frequency()/8) return false;
    for (unsigned k=0;k<3;++k) out[k]=a.shot.origin[k];
    if (rightSleeve) *rightSleeve=a.right!=nullptr; // the seat forearm names: rforearm_g when set
    return true;
}
// From the fitted nozzle toward the point the player aims at.
void flameDraw355(const kja_ja_block& j) {
    auto& a=mountedWrist::seats[wristair163::playerSlot];
    static uint64_t next=0, voice=0;
    static uint32_t seed=0x355u;
    const auto now=GetTickCount64();
    if (now<next) return;
    next=now+33;
    const kja_vec3 f=j.cam_forward, c=j.cam_pos_k2, l=j.cam_left;
    float o[3]={j.feet_k2.x+f.x*.45f+l.x*.25f,j.feet_k2.y+f.y*.45f+l.y*.25f,j.feet_k2.z+1.32f+f.z*.3f};
    if (a.liveFlame273 && a.motion && kja::now()-a.shot.stamp<kja::frequency()/8)
        for (unsigned k=0;k<3;++k) o[k]=a.shot.origin[k];
    const float depth=std::max(0.f,(o[0]-c.x)*f.x+(o[1]-c.y)*f.y+(o[2]-c.z)*f.z)+3.4f;
    float d[3]={c.x+f.x*depth-o[0],c.y+f.y*depth-o[1],c.z+f.z*depth-o[2]};
    const float n=std::sqrt(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);
    if (!(n>.2f) || (d[0]*f.x+d[1]*f.y+d[2]*f.z)/n<.35f) { d[0]=f.x;d[1]=f.y;d[2]=f.z; }
    blaster13n::flame_spray355(o,d,++seed*2654435761u);
    if (now-voice>900) { voice=now; kja_vfx_native::sound("v_bem_flamespray",{o[0],o[1],o[2]},22); }
}

void playerLiveFlameStop(bool world) {
    if (mountedWrist::seats[wristair163::playerSlot].liveFlame273)
        mountedWrist::retire(wristair163::playerSlot,world);
}

void playerWristWorn(bool allowed,uint32_t actor,uint32_t area,uint32_t epoch,uint32_t item) {
    mountedWrist::playerWatch(allowed,actor,area,epoch,item);
}

unsigned playerWristKind() {
    const auto& a=mountedWrist::seats[wristair163::playerSlot];
    if (!a.motion) return 0;
    return a.kind==wristair163::Flame?bhwire::Flame : a.kind==wristair163::Bolt?bhwire::Bolt :
           a.kind==wristair163::Grapple?2u:bhwire::Rocket;
}

bool playerWristReview() { return mountedWrist::enabled; }

void playerWristStop(bool world) {
    mountedWrist::retire(wristair163::playerSlot,world);
}

bool playerWristTrace() { return mountedWrist::trace; }

// (whipcord). Cue ids 0x40000000|n never meet a JA exchange seq or a hook request (bit 31). A busy seat returns -1, else
// playerGate's answer (0 / 1 = mounted, 2 / -1 = refused: the caller keeps its own clip).

int playerOwnCue62(uint32_t actor,uint32_t area,uint32_t epoch,uint32_t item,unsigned kind) {
    auto& a=mountedWrist::seats[wristair163::playerSlot];
    if (a.motion || kind>1) return -1;
    static uint32_t serial=0;
    serial=(serial+1)&0x3fffffffu; if (!serial) serial=1;
    const int r=mountedWrist::playerGate(actor,area,epoch,0x40000000u|serial,item,kind ? wristair163::Grapple : wristair163::Bolt,
        (pose_stream.paired.flags&KJA_JA_ON_GROUND)==0);
    if (a.motion) a.hookBeat=GetTickCount64();
    return r;
}
// The seat's item while a bridge-owned pose runs (0 otherwise); a Grapple pose gets its hookBeat for max(1 s, its clip).
uint32_t playerOwnItem62() {
    auto& a=mountedWrist::seats[wristair163::playerSlot];
    if (!a.motion || (a.key.cue&0xc0000000u)!=0x40000000u) return 0;
    if (a.kind==wristair163::Grapple && GetTickCount64()-a.start<std::max<uint64_t>(1000u,uint64_t(a.motion->duration*1000.f))) a.hookBeat=GetTickCount64();
    return a.item;
}
void playerWristPaid(uint32_t actor,uint32_t area,uint32_t epoch,uint32_t cue,uint32_t item) {
    auto& a=mountedWrist::seats[wristair163::playerSlot];
    if (a.key.matches({GetCurrentProcessId(),actor,0,epoch,area,cue}) && a.item==item) a.paid=true;
}

void playerWristPulses(uint32_t actor,uint32_t area,uint32_t epoch,uint32_t cue) {
    using namespace wristair163;
    auto& a=mountedWrist::seats[playerSlot];
    auto& rt=kja_enemy::runtime;
    if (!a.paid || a.kind!=Bolt || !a.key.matches({GetCurrentProcessId(),actor,0,epoch,area,cue}) ||
        !mountedWrist::live(a) || !rt.live() || rt.area!=area || rt.player!=actor ||
        !rt.in.action || rt.in.scripted || rt.in.paused || rt.in.loading) return;
    const auto stamp=kja::now();
    const auto frequency=kja::frequency();
    for (unsigned i=0;i<pulseCount;++i) {
        if (a.pulses&(1u<<i)) continue;
        Sample pulse{};
        if (!mountedWrist::bus.read(firstPulse+i,pulse) || !a.key.matches(pulse.key) ||
            pulse.item!=a.item || pulse.kind!=Bolt || pulse.frame!=i+1 ||
            !pulse.stamp || pulse.stamp>stamp || stamp-pulse.stamp>frequency/4) continue;
        a.pulses|=1u<<i;
        if (!pulse.target || !pulse.targetGen || rt.generation(pulse.target)!=pulse.targetGen ||
            !betaActorSafe(rt,pulse.target,nat::creature(pulse.target))) continue;
        if (i==0) { a.boltTarget=pulse.target; a.boltGeneration=pulse.targetGen; }
        else if (a.boltTarget!=pulse.target || a.boltGeneration!=pulse.targetGen) continue;
        calokit01_native::nativeImpact(actor,pulse.target,area,calokit01_native::Bolt,false,nullptr,cue,false,i+1);
    }
}

void playerWristHook(uint32_t actor,uint32_t area,uint32_t epoch,uint32_t item) {
    using namespace wristair163;
    using namespace mountedWrist;
    if (!enabled || !item || !fitFor(mdjet13s1::body_now(actor),true) || !bus.open(true)) return;
    Sample offer{};
    offer.key={GetCurrentProcessId(),actor,0,epoch,area,1};
    offer.kind=Grapple; offer.item=item; offer.stamp=kja::now();
    bus.publish(hookReady,offer);
    Sample request{};
    if (!bus.read(hookRequest,request) || !(request.key.cue&0x80000000u)) return;
    offer.key.cue=request.key.cue;
    if (!offer.key.matches(request.key) || request.item!=item || request.kind!=Grapple ||
        !request.stamp || request.stamp>offer.stamp || offer.stamp-request.stamp>kja::frequency()*3/4) return;
    auto& a=seats[playerSlot];
    if (a.motion && a.key.matches(request.key)) {
        const auto side=playerSide(actor,item,Grapple);
        if (!side || ((side==2)!=(a.right!=nullptr))) retire(playerSlot,true);
        else a.hookBeat=GetTickCount64();
        return;
    }
    auto prior=lastHook;
    prior.cue=request.key.cue;
    if (prior.matches(request.key) && !advances(lastHook.cue,request.key.cue)) return;
    lastHook=request.key;
    playerGate(actor,area,epoch,request.key.cue,item,Grapple,false);
    if (a.motion && a.key.matches(request.key)) a.hookBeat=GetTickCount64();
}

void playerWristLayer(kja_pose::Cache& cache,kja_pose::PartTRS* next,void* raw) {
    const auto frame=*static_cast<const uint32_t*>(raw);
    auto& seat=mountedWrist::seats[wristair163::playerSlot];
    if (seat.body!=cache.gob || !control.active || output.player_owner!=KJA_OWNER_JA ||
        kja_script_blocked(&output) || !mountedWrist::live(seat)) return;
    mountedWrist::apply(seat,cache,next,frame,polled_equipment.right.weapon_class==KJA_W_PISTOL);
}

void playerWristCapture(uintptr_t gob,uint32_t frame) {
    mountedWrist::capture(wristair163::playerSlot,gob,frame);
}

// A view-only clock over FORCEPOW01's 39 authored frames. Simulation owns the underlying torso.
namespace slam349 {
struct ArmClock {
    unsigned cast = 0;
    int begin = 0, release = -1;
    bool active = false;
    float atRelease = 0.f;

    void start(unsigned id, int now) {
        *this = {};
        cast = id; begin = now; active = true;
    }
    float raised(int now) const { return std::clamp((now-begin)*.030f, 0.f, 17.f); }
    void drop(int now) {
        if (!active || release >= 0) return;
        atRelease = raised(now);
        release = now;
    }
    bool sample(int now, float& frame, float& weight) const {
        if (!active || now < begin) return false;
        weight = std::min(1.f, (now-begin)/100.f);
        frame = raised(now);
        if (release >= 0) {
            const int dt = now-release;
            if (dt < 0 || dt >= 700) return false;
            // Early taps accelerate the unfinished reach into the same reversal.
            frame = atRelease + (38.f-atRelease)*(dt/700.f);
            weight = std::min(weight, (700-dt)/100.f);
        }
        return weight > 0.f;
    }
};
static ArmClock arm;
static unsigned sourceStamp, sourceEpoch, sourcePlayer;
static void reset() { arm = {}; sourceStamp = sourceEpoch = sourcePlayer = 0; }

static void observe(const kjfp::State& s, gentity_t* player, bool heldVictim) {
    const auto t = kja_get_throw(&input);
    const bool tell = t.tag == KJA_THROW_TAG && (t.flags & KJA_THROW_FORCE_CAST) &&
                      kja_throw_force_spell(&t) == s.castrow;
    const unsigned epoch = KJA_CombatHostEpoch();
    kja_loadout load{}; kja_get_loadout(&input,&load);
    const bool eligible = epoch && kja_valid_loadout(&load) && load.player_id == s.player &&
                          CastGuardEligible(player) && !CastGuardInterrupted(player);
    if (!slamheld242::row(s.castrow) || !s.cast || !eligible) {
        arm.cast = s.cast; arm.active = false; return;
    }
    if (sourceEpoch != epoch || sourcePlayer != s.player) arm = {};
    sourceStamp = s.stamp; sourceEpoch = epoch; sourcePlayer = s.player;
    if (arm.cast != s.cast && (tell || heldVictim)) {
        arm.start(s.cast, level.time);
        gi.Printf("EGTEST01_v002 SLAM349 caster cast=%u row=%u actor=%08x phase=raise\n",
                  unsigned(s.cast),unsigned(s.castrow),unsigned(s.player));
    }
    // A saved/denied cast can show its ordinary tell, but cannot acquire a held victim.
    if (arm.cast == s.cast && arm.release < 0 && !heldVictim && !tell &&
        (!s.held || level.time-arm.begin > 2400)) arm.active = false;
}

// Only these channel values are changed by G2API_SetBoneAnimIndex. Keep independently
// updated angle, physics and attachment fields on the same bone.
struct Channel {
    int flags, first, end, start, pause, blendLerp, blendTime, blendStart;
    float speed, blendFrame;
    explicit Channel(const boneInfo_t& b) : flags(b.flags & BONE_ANIM_TOTAL), first(b.startFrame),
        end(b.endFrame), start(b.startTime), pause(b.pauseTime), blendLerp(b.blendLerpFrame),
        blendTime(b.blendTime), blendStart(b.blendStart), speed(b.animSpeed), blendFrame(b.blendFrame) {}
    void put(boneInfo_t& b) const {
        b.flags = (b.flags & ~BONE_ANIM_TOTAL) | flags;
        b.startFrame=first; b.endFrame=end; b.startTime=start; b.pauseTime=pause; b.animSpeed=speed;
        b.blendFrame=blendFrame; b.blendLerpFrame=blendLerp; b.blendTime=blendTime; b.blendStart=blendStart;
    }
};
struct BoneLease { int index=-1, bone=-1; Channel before{boneInfo_t{}}, after{boneInfo_t{}}; };
static struct { CGhoul2Info* model=nullptr; const void* header=nullptr; BoneLease bones[2]; } view;

static void restore() {
    if (!view.model) return;
    auto& e=g_entities[0];
    if (e.playerModel>=0 && e.playerModel<e.ghoul2.size()) {
        auto& model=e.ghoul2[e.playerModel];
        if (&model==view.model && model.aHeader==view.header) {
            for (const auto& l:view.bones) {
                if (l.index<0 || l.index>=int(model.mBlist.size())) continue;
                auto& b=model.mBlist[l.index];
                if (b.boneNumber!=l.bone || b.startFrame!=l.after.first || b.endFrame!=l.after.end ||
                    b.startTime!=l.after.start || b.animSpeed!=l.after.speed ||
                    (b.flags&BONE_ANIM_TOTAL)!=l.after.flags || b.pauseTime!=l.after.pause) continue;
                l.before.put(b);
                model.mSkelFrameNum=0;
            }
        }
    }
    view={};
}
static void present(gentity_t& e) {
    float frame=0.f, weight=0.f;
    if (!arm.sample(level.time,frame,weight) || GetTickCount()-sourceStamp>=250 ||
        sourceEpoch!=KJA_CombatHostEpoch() || !CastGuardEligible(&e) || CastGuardInterrupted(&e)) return;
    kja_loadout load{}; kja_get_loadout(&input,&load);
    if (!kja_valid_loadout(&load) || load.player_id!=sourcePlayer) return;
    const int file=e.client->clientInfo.animFileIndex;
    if (file<0 || file>=level.numKnownAnimFileSets || e.playerModel<0 || e.playerModel>=e.ghoul2.size()) return;
    const auto& clip=level.knownAnimFileSets[file].animations[BOTH_KJ_SLAMCAST];
    if (clip.numFrames!=39 || (clip.frameLerp!=33 && clip.frameLerp!=34) || clip.loopFrames!=-1) return;
    auto& model=e.ghoul2[e.playerModel];
    // The same lumbar and motion controls used by PM_SetAnimFrame(TORSO).
    const int indices[]={e.lowerLumbarBone,e.motionBone};
    if (!model.aHeader || indices[0]<0 || indices[0]==indices[1]) return;
    view.model=&model; view.header=model.aHeader;
    for (int i=0;i<2;++i) {
        const int index=indices[i];
        if (index<0 && i==1) continue;
        if (index<0 || index>=int(model.mBlist.size()) || model.mBlist[index].boneNumber<0) {restore();return;}
        auto& l=view.bones[i];
        l.before=Channel(model.mBlist[index]);
        const int flags=BONE_ANIM_OVERRIDE_FREEZE | (weight<1.f?BONE_ANIM_BLEND:0);
        if (!gi.G2API_SetBoneAnimIndex(&model,index,clip.firstFrame,clip.firstFrame+39,flags,1.f,
                 cg.time,clip.firstFrame+frame,weight<1.f?100:0)) {restore();return;}
        auto& b=model.mBlist[index];
        if (b.blendTime>0) b.blendStart-=int(weight*b.blendTime);
        l.bone=b.boneNumber; l.index=index; l.after=Channel(b);
    }
}
} // namespace slam349

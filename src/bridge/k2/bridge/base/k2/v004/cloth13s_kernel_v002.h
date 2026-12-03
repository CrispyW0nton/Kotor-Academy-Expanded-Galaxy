#pragma once
// Project-owned CLOTH01/v016 pure PBD math, copied without retuning.
// No native pointer reads/writes, external module, clock, registry or hook.
// WritePlan destinations are synthetic index tokens, decoded only by adapter.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace kja_cloth13s_kernel {
using DWORD=uint32_t;
constexpr unsigned MaxProbeNodes=128;
constexpr float ValidationRestPositionTolerance = 0.001f;
constexpr float ValidationQuaternionNormTolerance = 0.01f;
// The debugger can stretch a rendered frame beyond 100 ms while the module is
// loading.  We still integrate at most SolverAcceptedDt and discard excess
// time, but reserve a full state reset for a genuine pause/discontinuity.
constexpr float SolverMaximumDt = 0.5f;
constexpr float SolverAcceptedDt = 0.05f;
constexpr float SolverFixedStep = 1.0f / 120.0f;
constexpr int SolverMaximumSubsteps = 6;
constexpr int SolverConstraintIterations = 9;
constexpr float SolverGravity = 4.25f;
constexpr float SolverRobeDamping = 4.5f;
constexpr float SolverSleeveDamping = 6.5f;
constexpr float SolverRobeFollow = 0.65f;
constexpr float SolverSleeveFollow = 0.45f;
constexpr float SolverMaximumSpeed = 3.5f;
constexpr float SolverCollisionVelocityRetention = 0.20f;
constexpr float SolverTeleportDistance = 0.75f;
constexpr float SolverWorldTeleportDistance = 4.0f;
constexpr float SolverActorTranslationCarry = 0.90f;
constexpr float SolverMaximumSwingDegrees = 135.0f;
constexpr float SolverRobeConeDegrees = 70.0f;
constexpr float SolverSleeveConeDegrees = 115.0f;
constexpr float SolverRobeLateralPlane = 0.055f;
constexpr float SolverRobeFrontBackPlane = 0.040f;
constexpr float SolverRobeFootLateralClearance = 0.020f;
constexpr float SolverRobeFootDepthClearance = 0.100f;
constexpr float SolverMinimumSegmentLength = 0.03f;
constexpr float SolverMaximumSegmentLength = 0.75f;
constexpr float SolverLengthTolerance = 0.0025f;
constexpr unsigned int MaxSolverActors = 8;
constexpr unsigned int MaxChainNodes = 3;
constexpr unsigned int MaxWritePlans = 9;


struct RuntimeNodePrefix {
    uint32_t vtable;          // +0x00
    uint32_t unknown04;       // +0x04
    float position[3];        // +0x08
    float rotationWxyz[4];    // +0x14
    float scale;              // +0x24
    uint32_t nodeKey;         // +0x28
    uint32_t flags2c;         // +0x2c
    uint32_t children;        // +0x30 (Part**)
    int32_t childCount;       // +0x34
    uint32_t unknown38;       // +0x38
    uint32_t parent;          // +0x3c
    uint32_t ownerGob;        // +0x40
};
static_assert(sizeof(RuntimeNodePrefix) == 0x44,
              "RuntimeNodePrefix must match the 32-bit Part layout");
static_assert(offsetof(RuntimeNodePrefix, rotationWxyz) == 0x14,
              "Runtime quaternion offset must remain exactly +0x14");

struct ProbeTraversal {
    uint32_t visited[MaxProbeNodes];
    unsigned int nodeCount;
    bool truncated;
};

struct ClothNodeReference {
    unsigned int ordinal;
    uint32_t runtimeKey;
    const char* name;
    float restPosition[3];
};

struct Vec3 {
    float x;
    float y;
    float z;
};

struct Quat {
    float w;
    float x;
    float y;
    float z;
};

struct NodeSnapshot {
    uint32_t pointer;
    RuntimeNodePrefix prefix;
    int parentIndex;
    Vec3 worldPosition;
    Quat worldRotation;
    float worldScale;
};

struct RuntimeSnapshot {
    NodeSnapshot nodes[MaxProbeNodes];
    unsigned int count;
    bool truncated;
    Vec3 gobPosition;
    Quat gobRotation;
    float gobScale;
};

struct ChainDefinition {
    const char* name;
    unsigned int nodeCount;
    uint32_t keys[MaxChainNodes];
    bool sleeve;
};

struct ChainFrame {
    int nodeIndices[MaxChainNodes];
    Vec3 sampledPositions[MaxChainNodes];
};

struct ParticleState {
    Vec3 position;
    Vec3 velocity;
};

struct ChainState {
    bool initialized;
    uint32_t nodePointers[MaxChainNodes];
    float restLengths[MaxChainNodes - 1];
    ParticleState particles[MaxChainNodes];
    Vec3 lastAnchor;
};

struct ChainValidationDiagnostic {
    const char* reason;
    unsigned int nodeIndex;
    uint32_t expectedPointer;
    uint32_t actualPointer;
    float sampledLength;
    float restLength;
};

struct SimulationDiagnostic {
    const char* reason;
    float value;
};

struct ActorSolverState {
    bool active;
    uint32_t gob;
    uint32_t root;
    DWORD lastSeenTick;
    float accumulator;
    unsigned long frameCount;
    unsigned long resetCount;
    bool transformInitialized;
    Vec3 lastGobPosition;
    Quat lastGobRotation;
    bool clockInitialized;
    int64_t lastPerformanceCounter;
    ChainState chains[6];
};

struct Capsule {
    Vec3 start;
    Vec3 end;
    float radius;
};

struct WritePlan {
    void* destination;
    float quaternionWxyz[4];
    uint32_t key;
};


constexpr ChainDefinition ChainDefinitions[] = {
    {"front_robe", 2, {95, 96, 0}, false},
    {"right_sleeve", 2, {25, 26, 0}, true},
    {"left_sleeve", 2, {75, 76, 0}, true},
    {"middle_robe", 3, {83, 84, 85}, false},
    {"right_robe", 3, {77, 78, 79}, false},
    {"left_robe", 3, {80, 81, 82}, false},
};
constexpr unsigned int ChainCount =
    sizeof(ChainDefinitions) / sizeof(ChainDefinitions[0]);
static_assert(ChainCount == 6, "six chains");

inline float ClampFloat(float value, float minimum, float maximum) {
    return value < minimum ? minimum : (value > maximum ? maximum : value);
}

inline Vec3 Add(const Vec3& left, const Vec3& right) {
    return {left.x + right.x, left.y + right.y, left.z + right.z};
}

inline Vec3 Subtract(const Vec3& left, const Vec3& right) {
    return {left.x - right.x, left.y - right.y, left.z - right.z};
}

inline Vec3 Scale(const Vec3& value, float amount) {
    return {value.x * amount, value.y * amount, value.z * amount};
}

inline float Dot(const Vec3& left, const Vec3& right) {
    return left.x * right.x + left.y * right.y + left.z * right.z;
}

inline Vec3 Cross(const Vec3& left, const Vec3& right) {
    return {
        left.y * right.z - left.z * right.y,
        left.z * right.x - left.x * right.z,
        left.x * right.y - left.y * right.x,
    };
}

inline float LengthSquared(const Vec3& value) {
    return Dot(value, value);
}

inline float Length(const Vec3& value) {
    return std::sqrt(LengthSquared(value));
}

inline bool IsFinite(const Vec3& value) {
    return std::isfinite(value.x) && std::isfinite(value.y)
        && std::isfinite(value.z);
}

inline bool Normalize(Vec3& value) {
    const float length = Length(value);
    if (!std::isfinite(length) || length < 0.000001f) {
        return false;
    }
    value = Scale(value, 1.0f / length);
    return true;
}

inline Quat QuaternionFromArray(const float (&values)[4]) {
    return {values[0], values[1], values[2], values[3]};
}

inline float QuaternionNorm(const Quat& quaternion) {
    return std::sqrt(
        quaternion.w * quaternion.w + quaternion.x * quaternion.x
        + quaternion.y * quaternion.y + quaternion.z * quaternion.z);
}

inline bool IsFinite(const Quat& quaternion) {
    return std::isfinite(quaternion.w) && std::isfinite(quaternion.x)
        && std::isfinite(quaternion.y) && std::isfinite(quaternion.z);
}

inline bool Normalize(Quat& quaternion) {
    const float norm = QuaternionNorm(quaternion);
    if (!std::isfinite(norm) || norm < 0.000001f) {
        return false;
    }
    const float inverse = 1.0f / norm;
    quaternion.w *= inverse;
    quaternion.x *= inverse;
    quaternion.y *= inverse;
    quaternion.z *= inverse;
    return true;
}

inline Quat Multiply(const Quat& left, const Quat& right) {
    return {
        left.w * right.w - left.x * right.x - left.y * right.y
            - left.z * right.z,
        left.w * right.x + left.x * right.w + left.y * right.z
            - left.z * right.y,
        left.w * right.y - left.x * right.z + left.y * right.w
            + left.z * right.x,
        left.w * right.z + left.x * right.y - left.y * right.x
            + left.z * right.w,
    };
}

inline Quat Conjugate(const Quat& quaternion) {
    return {quaternion.w, -quaternion.x, -quaternion.y, -quaternion.z};
}

inline float QuaternionDot(const Quat& left, const Quat& right) {
    return left.w * right.w + left.x * right.x + left.y * right.y
        + left.z * right.z;
}

inline Vec3 Rotate(const Quat& quaternion, const Vec3& value) {
    const Vec3 axis = {quaternion.x, quaternion.y, quaternion.z};
    const Vec3 twiceCross = Scale(Cross(axis, value), 2.0f);
    return Add(value, Add(Scale(twiceCross, quaternion.w),
                          Cross(axis, twiceCross)));
}

inline Quat QuaternionFromTo(Vec3 from, Vec3 to) {
    if (!Normalize(from) || !Normalize(to)) {
        return {1.0f, 0.0f, 0.0f, 0.0f};
    }
    const float dot = ClampFloat(Dot(from, to), -1.0f, 1.0f);
    if (dot > 0.99999f) {
        return {1.0f, 0.0f, 0.0f, 0.0f};
    }
    if (dot < -0.9999f) {
        Vec3 axis = Cross(from, {1.0f, 0.0f, 0.0f});
        if (!Normalize(axis)) {
            axis = Cross(from, {0.0f, 1.0f, 0.0f});
            Normalize(axis);
        }
        return {0.0f, axis.x, axis.y, axis.z};
    }
    const Vec3 axis = Cross(from, to);
    Quat result = {1.0f + dot, axis.x, axis.y, axis.z};
    Normalize(result);
    return result;
}


inline int FindSnapshotNode(const RuntimeSnapshot& snapshot, uint32_t key) {
    int found = -1;
    for (unsigned int index = 0; index < snapshot.count; ++index) {
        if (snapshot.nodes[index].prefix.nodeKey == key) {
            if (found >= 0) {
                return -1;
            }
            found = static_cast<int>(index);
        }
    }
    return found;
}

// Claude 13s fix: CLOTH01 robe_support_CLOTH01_v014.h:66 ResolveProfiledChainFrame, verbatim body (inline; the extractor missed it).
inline bool ResolveProfiledChainFrame(const RuntimeSnapshot& snapshot,
        const ChainDefinition& definition,ChainFrame& frame) {
    std::memset(&frame,0,sizeof(frame));
    for (unsigned i=0;i<definition.nodeCount;++i) {
        const int n=FindSnapshotNode(snapshot,definition.keys[i]);if (n<0) return false;
        if (i && snapshot.nodes[n].parentIndex!=frame.nodeIndices[i-1]) return false;
        frame.nodeIndices[i]=n;frame.sampledPositions[i]=snapshot.nodes[n].worldPosition;
    }
    return true;
}


inline void LockActorTransform(ActorSolverState& state,
                        const RuntimeSnapshot& snapshot) {
    state.lastGobPosition = snapshot.gobPosition;
    state.lastGobRotation = snapshot.gobRotation;
    state.transformInitialized = true;
}


inline bool CarryParticlesWithActor(ActorSolverState& state,
                             const RuntimeSnapshot& snapshot,
                             float& worldTranslationDistance) {
    worldTranslationDistance = 0.0f;
    if (!state.transformInitialized) {
        LockActorTransform(state, snapshot);
        return true;
    }
    const Vec3 translation = Subtract(
        snapshot.gobPosition, state.lastGobPosition);
    worldTranslationDistance = Length(translation);
    if (!std::isfinite(worldTranslationDistance)
            || worldTranslationDistance
                > SolverWorldTeleportDistance * snapshot.gobScale) {
        return false;
    }
    Quat rotationDelta = Multiply(
        snapshot.gobRotation, Conjugate(state.lastGobRotation));
    if (!Normalize(rotationDelta)) {
        return false;
    }
    const Vec3 carriedOrigin = Add(
        state.lastGobPosition,
        Scale(translation, SolverActorTranslationCarry));
    for (unsigned int chain = 0; chain < ChainCount; ++chain) {
        ChainState& dynamicChain = state.chains[chain];
        if (!dynamicChain.initialized) {
            continue;
        }
        for (unsigned int particle = 0;
             particle < ChainDefinitions[chain].nodeCount; ++particle) {
            ParticleState& dynamic = dynamicChain.particles[particle];
            dynamic.position = Add(
                carriedOrigin,
                Rotate(rotationDelta,
                       Subtract(dynamic.position, state.lastGobPosition)));
            dynamic.velocity = Rotate(rotationDelta, dynamic.velocity);
        }
        dynamicChain.lastAnchor = Add(
            carriedOrigin,
            Rotate(rotationDelta,
                   Subtract(dynamicChain.lastAnchor,
                            state.lastGobPosition)));
    }
    LockActorTransform(state, snapshot);
    return true;
}

inline bool InitializeChain(const RuntimeSnapshot& snapshot,
                     const ChainDefinition& definition,
                     const ChainFrame& frame, ChainState& state) {
    std::memset(&state, 0, sizeof(state));
    for (unsigned int index = 0; index < definition.nodeCount; ++index) {
        const NodeSnapshot& node = snapshot.nodes[frame.nodeIndices[index]];
        state.nodePointers[index] = node.pointer;
        state.particles[index].position = frame.sampledPositions[index];
        state.particles[index].velocity = {0.0f, 0.0f, 0.0f};
        if (index > 0) {
            const float length = Length(Subtract(
                frame.sampledPositions[index],
                frame.sampledPositions[index - 1]));
            if (!std::isfinite(length) || length < SolverMinimumSegmentLength
                    || length > SolverMaximumSegmentLength) {
                return false;
            }
            state.restLengths[index - 1] = length;
        }
    }
    state.lastAnchor = frame.sampledPositions[0];
    state.initialized = true;
    return true;
}

inline bool ValidateChainState(const RuntimeSnapshot& snapshot,
                        const ChainDefinition& definition,
                        const ChainFrame& frame,
                        const ChainState& state,
                        ChainValidationDiagnostic& diagnostic) {
    std::memset(&diagnostic, 0, sizeof(diagnostic));
    if (!state.initialized) {
        diagnostic.reason = "not_initialized";
        return false;
    }
    for (unsigned int index = 0; index < definition.nodeCount; ++index) {
        diagnostic.nodeIndex = index;
        diagnostic.expectedPointer = state.nodePointers[index];
        diagnostic.actualPointer =
            snapshot.nodes[frame.nodeIndices[index]].pointer;
        if (diagnostic.expectedPointer != diagnostic.actualPointer) {
            diagnostic.reason = "node_pointer_changed";
            return false;
        }
        if (!IsFinite(state.particles[index].position)) {
            diagnostic.reason = "particle_position_nonfinite";
            return false;
        }
        if (!IsFinite(state.particles[index].velocity)) {
            diagnostic.reason = "particle_velocity_nonfinite";
            return false;
        }
        if (index > 0) {
            const float sampledLength = Length(Subtract(
                frame.sampledPositions[index],
                frame.sampledPositions[index - 1]));
            diagnostic.sampledLength = sampledLength;
            diagnostic.restLength = state.restLengths[index - 1];
            if (!std::isfinite(sampledLength)) {
                diagnostic.reason = "sampled_length_nonfinite";
                return false;
            }
            if (std::fabs(sampledLength - diagnostic.restLength)
                    > SolverLengthTolerance) {
                diagnostic.reason = "sampled_length_changed";
                return false;
            }
        }
    }
    diagnostic.reason = "ok";
    return true;
}

inline bool CapsuleFromKeys(const RuntimeSnapshot& snapshot, uint32_t startKey,
                     uint32_t endKey, float radius, Capsule& capsule) {
    const int startIndex = FindSnapshotNode(snapshot, startKey);
    const int endIndex = FindSnapshotNode(snapshot, endKey);
    if (startIndex < 0 || endIndex < 0) {
        return false;
    }
    capsule.start = snapshot.nodes[startIndex].worldPosition;
    capsule.end = snapshot.nodes[endIndex].worldPosition;
    capsule.radius = radius * snapshot.gobScale;
    return IsFinite(capsule.start) && IsFinite(capsule.end)
        && std::isfinite(capsule.radius) && capsule.radius > 0.0f;
}

inline bool ProjectOutsideCapsule(Vec3& position, const Capsule& capsule) {
    const Vec3 axis = Subtract(capsule.end, capsule.start);
    const float axisLengthSquared = LengthSquared(axis);
    float along = 0.0f;
    if (axisLengthSquared > 0.000001f) {
        along = ClampFloat(
            Dot(Subtract(position, capsule.start), axis)
                / axisLengthSquared,
            0.0f, 1.0f);
    }
    const Vec3 closest = Add(capsule.start, Scale(axis, along));
    Vec3 normal = Subtract(position, closest);
    float distance = Length(normal);
    if (!std::isfinite(distance) || distance >= capsule.radius) {
        return false;
    }
    if (distance < 0.000001f) {
        normal = {0.0f, -1.0f, 0.0f};
        distance = 1.0f;
    }
    else {
        normal = Scale(normal, 1.0f / distance);
    }
    position = Add(closest, Scale(normal, capsule.radius));
    return true;
}


inline void ClampVelocity(Vec3& velocity) {
    const float speed = Length(velocity);
    if (std::isfinite(speed) && speed > SolverMaximumSpeed) {
        velocity = Scale(velocity, SolverMaximumSpeed / speed);
    }
}

inline void ConstrainChainSwing(const ChainDefinition& definition,
                         const ChainFrame& frame, ChainState& state) {
    const float maximumDegrees = definition.sleeve
        ? SolverSleeveConeDegrees : SolverRobeConeDegrees;
    const float maximumRadians = maximumDegrees * 0.0174532925199f;
    const float minimumDot = std::cos(maximumRadians);
    const float coneSin = std::sin(maximumRadians);
    for (unsigned int segment = 0;
         segment + 1 < definition.nodeCount; ++segment) {
        Vec3 sampledDirection = Subtract(
            frame.sampledPositions[segment + 1],
            frame.sampledPositions[segment]);
        Vec3 dynamicDirection = Subtract(
            state.particles[segment + 1].position,
            state.particles[segment].position);
        if (!Normalize(sampledDirection) || !Normalize(dynamicDirection)) {
            continue;
        }
        const float alignment = ClampFloat(
            Dot(sampledDirection, dynamicDirection), -1.0f, 1.0f);
        if (alignment >= minimumDot) {
            continue;
        }
        Vec3 tangent = Subtract(
            dynamicDirection, Scale(sampledDirection, alignment));
        if (!Normalize(tangent)) {
            tangent = Cross(sampledDirection, {0.0f, 0.0f, 1.0f});
            if (!Normalize(tangent)) {
                tangent = Cross(sampledDirection, {0.0f, 1.0f, 0.0f});
                if (!Normalize(tangent)) {
                    continue;
                }
            }
        }
        const Vec3 limitedDirection = Add(
            Scale(sampledDirection, minimumDot),
            Scale(tangent, coneSin));
        state.particles[segment + 1].position = Add(
            state.particles[segment].position,
            Scale(limitedDirection, state.restLengths[segment]));
    }
}


inline bool AppendChainWritePlans(const RuntimeSnapshot& snapshot,
                           const ChainDefinition& definition,
                           const ChainFrame& frame,
                           const ChainState& state,
                           WritePlan (&plans)[MaxWritePlans],
                           unsigned int& planCount) {
    Quat desiredParentWorld = {};
    for (unsigned int segment = 0;
         segment + 1 < definition.nodeCount; ++segment) {
        const NodeSnapshot& node = snapshot.nodes[frame.nodeIndices[segment]];
        if (segment == 0) {
            if (node.parentIndex < 0) {
                return false;
            }
            desiredParentWorld =
                snapshot.nodes[node.parentIndex].worldRotation;
        }
        Vec3 sampledDirection = Subtract(
            frame.sampledPositions[segment + 1],
            frame.sampledPositions[segment]);
        Vec3 targetDirection = Subtract(
            state.particles[segment + 1].position,
            state.particles[segment].position);
        if (!Normalize(sampledDirection) || !Normalize(targetDirection)) {
            return false;
        }
        const float swingDegrees = std::acos(ClampFloat(
            Dot(sampledDirection, targetDirection), -1.0f, 1.0f))
            * 57.2957795131f;
        if (!std::isfinite(swingDegrees)
                || swingDegrees > SolverMaximumSwingDegrees) {
            return false;
        }
        const Quat delta = QuaternionFromTo(
            sampledDirection, targetDirection);
        Quat desiredWorld = Multiply(delta, node.worldRotation);
        Quat desiredLocal = Multiply(
            Conjugate(desiredParentWorld), desiredWorld);
        if (!Normalize(desiredWorld) || !Normalize(desiredLocal)) {
            return false;
        }
        const Quat sampledLocal =
            QuaternionFromArray(node.prefix.rotationWxyz);
        if (QuaternionDot(desiredLocal, sampledLocal) < 0.0f) {
            desiredLocal.w = -desiredLocal.w;
            desiredLocal.x = -desiredLocal.x;
            desiredLocal.y = -desiredLocal.y;
            desiredLocal.z = -desiredLocal.z;
        }
        if (planCount >= MaxWritePlans) {
            return false;
        }
        WritePlan& plan = plans[planCount++];
        plan.destination = reinterpret_cast<void*>(
            static_cast<uintptr_t>(node.pointer)
                + offsetof(RuntimeNodePrefix, rotationWxyz));
        plan.quaternionWxyz[0] = desiredLocal.w;
        plan.quaternionWxyz[1] = desiredLocal.x;
        plan.quaternionWxyz[2] = desiredLocal.y;
        plan.quaternionWxyz[3] = desiredLocal.z;
        plan.key = node.prefix.nodeKey;
        desiredParentWorld = desiredWorld;
    }
    return true;
}


struct RobeCollisionFrame {
    int byKey[128];const RuntimeSnapshot* snapshot;
    Capsule body[9],rightSleeve[3],leftSleeve[3];
    unsigned bodyCount,rightCount,leftCount;
};
inline RobeCollisionFrame robeCollision{};
inline bool robeSkirtGuidePlanes=true;
inline int RobeFindSnapshotNode(const RuntimeSnapshot& snapshot,uint32_t key) {
    return robeCollision.snapshot==&snapshot && key<128 ? robeCollision.byKey[key] : -1;
}
inline void BuildRobeCollisionFrame(const RuntimeSnapshot& snapshot) {
    robeCollision.snapshot=&snapshot;for(int& n:robeCollision.byKey)n=-1;
    for(unsigned i=0;i<snapshot.count;++i){uint32_t k=snapshot.nodes[i].prefix.nodeKey;
        if(k<128)robeCollision.byKey[k]=robeCollision.byKey[k]==-1?int(i):-2;}
    robeCollision.bodyCount=robeCollision.rightCount=robeCollision.leftCount=0;
    const uint32_t pairs[][2]={{3,86},{87,91},{87,88},{88,89},{91,92},{92,93},{88,92},{89,89},{93,93}};
    const float radii[]={.18f,.13f,.095f,.11f,.095f,.11f,.11f,.13f,.13f};
    for(unsigned i=0;i<9;++i)if(CapsuleFromKeys(snapshot,pairs[i][0],pairs[i][1],radii[i],robeCollision.body[robeCollision.bodyCount]))++robeCollision.bodyCount;
    for(unsigned side=0;side<2;++side){Capsule* out=side?robeCollision.leftSleeve:robeCollision.rightSleeve;
        unsigned& n=side?robeCollision.leftCount:robeCollision.rightCount;
        if(CapsuleFromKeys(snapshot,side?59:7,side?61:9,.075f,out[n]))++n;
        if(CapsuleFromKeys(snapshot,side?61:9,side?62:10,.065f,out[n]))++n;
        if(CapsuleFromKeys(snapshot,3,4,.16f,out[n]))++n;
    }
}
inline unsigned int RobeProjectGuidePlanes(const RuntimeSnapshot& snapshot,
                                    const ChainDefinition& definition,
                                    unsigned int particleIndex,
                                    Vec3& position) {
    if (definition.sleeve || !robeSkirtGuidePlanes) {
        return 0;
    }
    const int pelvisIndex = RobeFindSnapshotNode(snapshot, 86);
    if (pelvisIndex < 0) {
        return 0;
    }
    const Vec3 pelvis = snapshot.nodes[pelvisIndex].worldPosition;
    const Vec3 rightAxis = Rotate(
        snapshot.gobRotation, {1.0f, 0.0f, 0.0f});
    const Vec3 forwardAxis = Rotate(
        snapshot.gobRotation, {0.0f, 1.0f, 0.0f});
    Vec3 relative = Subtract(position, pelvis);
    const float scale = snapshot.gobScale;
    unsigned int projections = 0;

    const bool terminalParticle =
        particleIndex + 1 == definition.nodeCount;
    if (definition.keys[0] == 77) {
        const float lateral = Dot(relative, rightAxis);
        float minimum = SolverRobeLateralPlane * scale;
        if (terminalParticle) {
            const int rightFootIndex = RobeFindSnapshotNode(snapshot, 93);
            if (rightFootIndex >= 0) {
                const float footLateral = Dot(Subtract(
                    snapshot.nodes[rightFootIndex].worldPosition, pelvis),
                    rightAxis);
                minimum = std::fmax(
                    minimum,
                    footLateral
                        + SolverRobeFootLateralClearance * scale);
            }
        }
        if (lateral < minimum) {
            position = Add(position,
                           Scale(rightAxis, minimum - lateral));
            ++projections;
        }
    }
    else if (definition.keys[0] == 80) {
        const float lateral = Dot(relative, rightAxis);
        float maximum = -SolverRobeLateralPlane * scale;
        if (terminalParticle) {
            const int leftFootIndex = RobeFindSnapshotNode(snapshot, 89);
            if (leftFootIndex >= 0) {
                const float footLateral = Dot(Subtract(
                    snapshot.nodes[leftFootIndex].worldPosition, pelvis),
                    rightAxis);
                maximum = std::fmin(
                    maximum,
                    footLateral
                        - SolverRobeFootLateralClearance * scale);
            }
        }
        if (lateral > maximum) {
            position = Add(position,
                           Scale(rightAxis, maximum - lateral));
            ++projections;
        }
    }

    relative = Subtract(position, pelvis);
    const float forward = Dot(relative, forwardAxis);
    if (definition.keys[0] == 95) {
        float minimum = SolverRobeFrontBackPlane * scale;
        if (terminalParticle) {
            const int leftFootIndex = RobeFindSnapshotNode(snapshot, 89);
            const int rightFootIndex = RobeFindSnapshotNode(snapshot, 93);
            if (leftFootIndex >= 0 && rightFootIndex >= 0) {
                const float leftForward = Dot(Subtract(
                    snapshot.nodes[leftFootIndex].worldPosition, pelvis),
                    forwardAxis);
                const float rightForward = Dot(Subtract(
                    snapshot.nodes[rightFootIndex].worldPosition, pelvis),
                    forwardAxis);
                minimum = std::fmax(
                    minimum,
                    std::fmax(leftForward, rightForward)
                        + SolverRobeFootDepthClearance * scale);
            }
        }
        if (forward < minimum) {
            position = Add(position,
                           Scale(forwardAxis, minimum - forward));
            ++projections;
        }
    }
    else {
        float maximum = -SolverRobeFrontBackPlane * scale;
        if (terminalParticle) {
            const int leftFootIndex = RobeFindSnapshotNode(snapshot, 89);
            const int rightFootIndex = RobeFindSnapshotNode(snapshot, 93);
            if (leftFootIndex >= 0 && rightFootIndex >= 0) {
                const float leftForward = Dot(Subtract(
                    snapshot.nodes[leftFootIndex].worldPosition, pelvis),
                    forwardAxis);
                const float rightForward = Dot(Subtract(
                    snapshot.nodes[rightFootIndex].worldPosition, pelvis),
                    forwardAxis);
                maximum = std::fmin(
                    maximum,
                    std::fmin(leftForward, rightForward)
                        - SolverRobeFootDepthClearance * scale);
            }
        }
        if (forward > maximum) {
            position = Add(position,
                           Scale(forwardAxis, maximum - forward));
            ++projections;
        }
    }
    return projections;
}

inline unsigned int RobeProjectCollisions(const RuntimeSnapshot& snapshot,const ChainDefinition& definition,
        unsigned particleIndex,Vec3& position) {
    if(robeCollision.snapshot!=&snapshot)return 0;
    const bool right=definition.keys[0]==25;
    const Capsule* capsules=definition.sleeve?(right?robeCollision.rightSleeve:robeCollision.leftSleeve):robeCollision.body;
    const unsigned count=definition.sleeve?(right?robeCollision.rightCount:robeCollision.leftCount):robeCollision.bodyCount;
    unsigned projections=0;for(unsigned i=0;i<count;++i)if(ProjectOutsideCapsule(position,capsules[i]))++projections;
    return projections+RobeProjectGuidePlanes(snapshot,definition,particleIndex,position);
}
inline void RobeSolveChainConstraints(const RuntimeSnapshot& snapshot,
                           const ChainDefinition& definition,
                           const ChainFrame& frame, const Vec3& anchor,
                           ChainState& state,
                           unsigned int& collisionCount,
                           bool (&collided)[MaxChainNodes]) {
    for (int iteration = 0; iteration < SolverConstraintIterations;
         ++iteration) {
        state.particles[0].position = anchor;
        for (unsigned int segment = 0;
             segment + 1 < definition.nodeCount; ++segment) {
            Vec3 delta = Subtract(
                state.particles[segment + 1].position,
                state.particles[segment].position);
            const float distance = Length(delta);
            if (!std::isfinite(distance) || distance < 0.000001f) {
                continue;
            }
            const float error =
                (distance - state.restLengths[segment]) / distance;
            if (segment == 0) {
                state.particles[segment + 1].position = Subtract(
                    state.particles[segment + 1].position,
                    Scale(delta, error));
            }
            else {
                const Vec3 correction = Scale(delta, 0.5f * error);
                state.particles[segment].position = Add(
                    state.particles[segment].position, correction);
                state.particles[segment + 1].position = Subtract(
                    state.particles[segment + 1].position, correction);
            }
        }
        ConstrainChainSwing(definition, frame, state);
        for (unsigned int particle = 1;
             particle < definition.nodeCount; ++particle) {
            const unsigned int projections = RobeProjectCollisions(
                snapshot, definition, particle,
                state.particles[particle].position);
            collisionCount += projections;
            collided[particle] = collided[particle] || projections > 0;
        }
    }
    state.particles[0].position = anchor;
}

inline bool RobeSimulateChain(const RuntimeSnapshot& snapshot,
                   const ChainDefinition& definition,
                   const ChainFrame& frame, int substeps,
                   ChainState& state, unsigned int& collisionCount,
                   SimulationDiagnostic& diagnostic) {
    std::memset(&diagnostic, 0, sizeof(diagnostic));
    const Vec3 currentAnchor = frame.sampledPositions[0];
    const Vec3 startingAnchor = state.lastAnchor;
    const float anchorDistance =
        Length(Subtract(currentAnchor, startingAnchor));
    diagnostic.value = anchorDistance;
    if (!std::isfinite(anchorDistance)) {
        diagnostic.reason = "anchor_distance_nonfinite";
        return false;
    }
    if (anchorDistance > SolverTeleportDistance * snapshot.gobScale) {
        diagnostic.reason = "anchor_teleport";
        return false;
    }
    const float damping = definition.sleeve
        ? SolverSleeveDamping : SolverRobeDamping;
    const float follow = definition.sleeve
        ? SolverSleeveFollow : SolverRobeFollow;
    for (int substep = 0; substep < substeps; ++substep) {
        const float alpha = static_cast<float>(substep + 1)
            / static_cast<float>(substeps);
        const Vec3 anchor = Add(
            startingAnchor,
            Scale(Subtract(currentAnchor, startingAnchor), alpha));
        Vec3 oldPositions[MaxChainNodes] = {};
        bool collided[MaxChainNodes] = {};
        for (unsigned int particle = 1;
             particle < definition.nodeCount; ++particle) {
            ParticleState& dynamic = state.particles[particle];
            oldPositions[particle] = dynamic.position;
            const Vec3 gravity = {0.0f, 0.0f, -SolverGravity};
            const Vec3 followAcceleration = Scale(
                Subtract(frame.sampledPositions[particle], dynamic.position),
                follow);
            dynamic.velocity = Add(
                dynamic.velocity,
                Scale(Add(gravity, followAcceleration), SolverFixedStep));
            dynamic.velocity = Scale(
                dynamic.velocity,
                std::exp(-damping * SolverFixedStep));
            ClampVelocity(dynamic.velocity);
            dynamic.position = Add(
                dynamic.position,
                Scale(dynamic.velocity, SolverFixedStep));
        }
        RobeSolveChainConstraints(
            snapshot, definition, frame, anchor, state, collisionCount,
            collided);
        for (unsigned int particle = 1;
             particle < definition.nodeCount; ++particle) {
            ParticleState& dynamic = state.particles[particle];
            dynamic.velocity = Scale(
                Subtract(dynamic.position, oldPositions[particle]),
                1.0f / SolverFixedStep);
            if (collided[particle]) {
                dynamic.velocity = Scale(
                    dynamic.velocity, SolverCollisionVelocityRetention);
            }
            ClampVelocity(dynamic.velocity);
            if (!IsFinite(dynamic.position) || !IsFinite(dynamic.velocity)) {
                diagnostic.reason = "particle_nonfinite";
                diagnostic.value = static_cast<float>(particle);
                return false;
            }
        }
    }
    if (substeps == 0) {
        bool collided[MaxChainNodes] = {};
        RobeSolveChainConstraints(
            snapshot, definition, frame, currentAnchor, state,
            collisionCount, collided);
    }
    state.lastAnchor = currentAnchor;
    diagnostic.reason = "ok";
    return true;
}


inline float QuaternionNorm(const float (&q)[4]){return QuaternionNorm(QuaternionFromArray(q));}
}

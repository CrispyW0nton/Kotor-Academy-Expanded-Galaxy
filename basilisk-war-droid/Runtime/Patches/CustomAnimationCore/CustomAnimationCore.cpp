#include "Common.h"
#include "GameAPI/CExoString.h"
#include "GameAPI/GameVersion.h"
#include "Registry.h"

#include <cstdint>
#include <cstring>
#include <mutex>
#include <string.h>

namespace {
constexpr uint16_t InvalidAnimationId = 0xffff;
constexpr size_t LastAnimationNameCapacity = 64;
constexpr const char* Kotor2SteamAspyrSha =
    "6A522E71631DCEE93467BD2010F3B23D9145326E1E2E89305F13AB104DBBFFEF";
constexpr const char* Kotor2SteamAspyrModdedSha =
    "4AB72FC1AB082F427E008CDA32FC5602D27B4E12FEF48C4A1A2C6F7B2F36FB5A";
// Live active mod-list executable. Its PE headers, section table, entire .text,
// and the FindAnimation/AnimRun/PlayAnimation regions are verified byte-identical
// to the 4AB72F baseline (tools/verify_k2_exe_hook_compat.py), so it shares the
// same Gob object layout and animation hook offsets.
constexpr const char* Kotor2SteamAspyrModdedLiveSha =
    "306F3CF9C45B8D9A086AFE10964A3512FC202477D7F8398511B297550990AE51";
constexpr uintptr_t Kotor2GobPlayAnimationAddress = 0x004E3270;
constexpr size_t Kotor2GobRuntimeRootOffset = 0x98;
constexpr DWORD RecentRunWindowMilliseconds = 300;
constexpr DWORD PendingWeaponPairWindowMilliseconds = 50;
constexpr DWORD PendingOverlayWindowMilliseconds = 500;

struct GobModelOffsets {
    size_t localModel;
    size_t addInModel;
};

using CExoStringAssignFn = void*(__thiscall*)(void* thisPtr, char* value);
CExoStringAssignFn cExoStringAssign = nullptr;

struct LastAnimationExistsProbe {
    LONG sequence = 0;
    void* animBase = nullptr;
    void* target = nullptr;
    uint16_t animationId = InvalidAnimationId;
    char name[LastAnimationNameCapacity] = {};
};

LastAnimationExistsProbe lastAnimationExistsProbe;

uint8_t LowByteOrZero(const uint32_t* value) {
    if (!value) {
        return 0;
    }

    __try {
        return static_cast<uint8_t>(*value & 0xff);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

bool EnsureCExoStringAssign() {
    if (cExoStringAssign) {
        return true;
    }

    try {
        cExoStringAssign = reinterpret_cast<CExoStringAssignFn>(
            GameVersion::GetFunctionAddress("CExoString", "operator=")
        );
    }
    catch (const GameVersionException& e) {
        debugLog("[CustomAnimationCore] ERROR: %s\n", e.what());
        return false;
    }

    return cExoStringAssign != nullptr;
}

bool AssignCExoString(void* outputString, const char* value) {
    if (!outputString || !value || !EnsureCExoStringAssign()) {
        return false;
    }

    cExoStringAssign(outputString, const_cast<char*>(value));
    return true;
}

bool IsInterestingAnimationName(const char* name) {
    if (!name) {
        return false;
    }

    __try {
        return std::strstr(name, "dance")
            || std::strstr(name, "victory")
            || std::strstr(name, "kpm")
            || std::strstr(name, "g1w")
            || std::strstr(name, "g1r")
            || std::strstr(name, "g2w")
            || std::strstr(name, "g2r")
            || std::strstr(name, "pstl")
            || std::strstr(name, "pause")
            || std::strstr(name, "walk")
            || std::strstr(name, "run");
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void CopyProbeName(char* destination, const char* source) {
    if (!destination) {
        return;
    }

    destination[0] = '\0';
    if (!source) {
        return;
    }

    __try {
        std::strncpy(destination, source, LastAnimationNameCapacity - 1);
        destination[LastAnimationNameCapacity - 1] = '\0';
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        destination[0] = '\0';
    }
}

const char* SafeReadCString(const char* value) {
    if (!value) {
        return nullptr;
    }

    __try {
        volatile char first = value[0];
        (void)first;
        return value;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

void* SafeReadPointer(void* base, size_t offset) {
    if (!base) {
        return nullptr;
    }

    __try {
        return *reinterpret_cast<void**>(static_cast<uint8_t*>(base) + offset);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

const GobModelOffsets& GetGobModelOffsets() {
    // GameVersion is immutable for the life of this loaded DLL. Resolve the
    // two model offsets once so every PlayAnimation lookup avoids allocating
    // and comparing a SHA string.
    static const GobModelOffsets offsets = []() {
        const std::string versionSha = GameVersion::GetVersionSha();
        if (versionSha == Kotor2SteamAspyrSha
            || versionSha == Kotor2SteamAspyrModdedSha
            || versionSha == Kotor2SteamAspyrModdedLiveSha) {
            return GobModelOffsets{0x84, 0x90};
        }
        return GobModelOffsets{0x58, 0x64};
    }();
    return offsets;
}

void* SafeReadGobLocalModel(void* gob) {
    return SafeReadPointer(gob, GetGobModelOffsets().localModel);
}

void* SafeReadGobAddInModel(void* gob) {
    return SafeReadPointer(gob, GetGobModelOffsets().addInModel);
}

int32_t SafeReadInt32(void* base, size_t offset) {
    if (!base) {
        return 0;
    }

    __try {
        return *reinterpret_cast<int32_t*>(static_cast<uint8_t*>(base) + offset);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

float SafeReadFloat(void* base, size_t offset) {
    if (!base) {
        return 0.0f;
    }

    __try {
        return *reinterpret_cast<float*>(static_cast<uint8_t*>(base) + offset);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0.0f;
    }
}

const char* SafeReadAnimationName(void* animation) {
    if (!animation) {
        return nullptr;
    }

    return SafeReadCString(reinterpret_cast<const char*>(static_cast<uint8_t*>(animation) + 0x8));
}

void* FindAnimationInModelChain(void* model, const char* animName, int depth = 0) {
    if (!model || !animName || depth > 16) {
        return nullptr;
    }

    const int32_t localAnimCount = SafeReadInt32(model, 0x5c);
    void* localAnimArray = SafeReadPointer(model, 0x58);
    if (localAnimCount > 0 && localAnimCount < 4096 && localAnimArray) {
        for (int32_t index = 0; index < localAnimCount; ++index) {
            void* animation = nullptr;
            __try {
                animation = *(reinterpret_cast<void**>(localAnimArray) + index);
            }
            __except (EXCEPTION_EXECUTE_HANDLER) {
                animation = nullptr;
            }

            const char* candidateName = SafeReadAnimationName(animation);
            if (candidateName && _stricmp(candidateName, animName) == 0) {
                return animation;
            }
        }
    }

    return FindAnimationInModelChain(SafeReadPointer(model, 0x64), animName, depth + 1);
}

enum class RecentWeaponProfile : uint32_t {
    Blade = 0,
    Lightsaber = 1,
    SinglePistol = 2,
    Unknown = 3,
    // Two pistol weapon gobs animated alongside the body: the single-pistol
    // flourish must not fire (Atton dual-wields by default). Deliberately
    // ordered after Unknown so the player worker's `<= SinglePistol` gates
    // exclude it without changes.
    DualPistol = 4,
    // Rifles, carbines, repeaters, and other long-gun blaster families do not
    // have a compatible custom flourish. Keep them distinct from Blade so a
    // ranged weapon can never fall through to the melee/lightsaber clips.
    UnsupportedRanged = 5,
};

// One entry per weapon-model PlayAnimation call. A ring (not a single slot)
// because a dual wielder emits one call per equipped weapon gob immediately
// before the body call, and distinguishing one pistol from two requires
// counting DISTINCT weapon gobs inside the pairing window.
struct PendingWeaponObservation {
    void* gob = nullptr;
    RecentWeaponProfile profile = RecentWeaponProfile::Unknown;
    DWORD tick = 0;
    char animationName[LastAnimationNameCapacity] = {};
};

constexpr size_t PendingWeaponObservationCapacity = 4;

// One entry per compatible body gob. A single shared slot let party members
// (e.g. dual-pistol Atton idling nearby) overwrite the player's context and
// suppress the player's flourish; per-gob entries plus candidate scoring fix
// that contention.
struct RecentCompatibleBodyContext {
    void* gob = nullptr;
    RecentWeaponProfile profile = RecentWeaponProfile::Unknown;
    DWORD tick = 0;
    char animationName[LastAnimationNameCapacity] = {};
};

constexpr size_t RecentBodyCapacity = 6;
constexpr DWORD RecentBodyMaxAgeMilliseconds = 5000;

struct PendingBodyOverlay {
    bool requested = false;
    void* gob = nullptr;
    DWORD tick = 0;
    char animationName[LastAnimationNameCapacity] = {};
};

// A standing (non-locomoting) flourish has no engine request to remap, so the
// player worker asks the core to play the full-body clip directly. Unlike the
// overlay path this stores the target gob because the injection is serviced on
// the game thread from ANY hooked PlayAnimation call (NPCs animate every frame),
// keeping latency to ~1 frame even while the player stands perfectly still.
struct PendingBodyFullPlay {
    bool requested = false;
    void* gob = nullptr;
    DWORD tick = 0;
    char animationName[LastAnimationNameCapacity] = {};
};

struct RecentPlayAnimationResolution {
    uint32_t sequence = 0;
    DWORD tick = 0;
    char originalName[LastAnimationNameCapacity] = {};
    char resolvedName[LastAnimationNameCapacity] = {};
};

constexpr size_t RecentResolutionCapacity = 16;

// Renderer-side consumers need the animation requested for a specific live
// Part tree, not a process-global "most recent" animation. Gob+0x98 is the
// runtime root proven by the K2 Gob::Animate investigation. Keep this bounded
// and copy-only so renderer plugins never receive pointers into this DLL.
struct RuntimeRootAnimation {
    void* runtimeRoot = nullptr;
    uint32_t sequence = 0;
    DWORD tick = 0;
    char modelName[LastAnimationNameCapacity] = {};
    char animationName[LastAnimationNameCapacity] = {};
};

constexpr size_t RuntimeRootAnimationCapacity = 64;

// Diligent-side creature animation must follow KOTOR's scaled gameplay time.
// The renderer can run while the game is paused, so wall time is not an
// authoritative animation clock. Gob::Animate supplies the engine delta and
// a per-root heartbeat without exposing any engine-owned pointers.
struct RuntimeRootAnimationClock {
    void* runtimeRoot = nullptr;
    uint32_t sequence = 0;
    DWORD tick = 0;
    float deltaSeconds = 0.0f;
};

constexpr size_t RuntimeRootAnimationClockCapacity = 64;

// A content DLL can define a small pool of full-body clips that replaces a
// stock looping PlayAnimation name (for example dance/dance1). The core keeps
// the pool and per-creature scheduling state in fixed-size storage: no caller
// pointers survive registration and no heap grows during play. Sets are
// independent by default, but content patches can explicitly place compatible
// sets in a synchronization group so a stage ensemble shares one selection
// generation and one complete-cycle boundary.
constexpr size_t TimedAnimationSetCapacity = 4;
constexpr size_t TimedAnimationChoiceCapacity = 16;
constexpr size_t TimedAnimationStateCapacity = 32;
constexpr size_t TimedAnimationSyncGroupCapacity = 4;
constexpr DWORD TimedAnimationStateMaxAgeMilliseconds = 10 * 60 * 1000;
constexpr uint32_t InvalidTimedAnimationChoice = 0xffffffffu;

struct TimedPlayAnimationSet {
    bool used = false;
    char sourceName[LastAnimationNameCapacity] = {};
    char choices[TimedAnimationChoiceCapacity][LastAnimationNameCapacity] = {};
    uint32_t choiceCount = 0;
    uint32_t minimumIntervalMilliseconds = 0;
    uint32_t maximumIntervalMilliseconds = 0;
    uint32_t intervalStepMilliseconds = 0;
    uint32_t synchronizationGroupId = 0;
    float playbackRate = 1.0f;
};

struct TimedPlayAnimationState {
    bool used = false;
    void* gob = nullptr;
    void* runtimeRoot = nullptr;
    uint32_t setIndex = 0;
    uint32_t lastChoice = InvalidTimedAnimationChoice;
    DWORD currentStartTick = 0;
    DWORD nextSwitchTick = 0;
    DWORD lastSeenTick = 0;
    uint32_t randomState = 0;
    uint32_t syncGeneration = 0;
};

struct TimedAnimationSyncGroupState {
    bool used = false;
    uint32_t groupId = 0;
    uint32_t lastChoice = InvalidTimedAnimationChoice;
    DWORD currentStartTick = 0;
    DWORD nextSwitchTick = 0;
    uint32_t generation = 0;
    uint32_t randomState = 0;
};

constexpr DWORD PendingFullPlayWindowMilliseconds = 1000;

// Content patches register a ready-stance substitution per saber-form spell id
// (K2 spells.2da 258..264). The engine's own form-activation handler at
// 0x0077d120 writes creature+0x1110 but was never wired to the g2r{2..7}
// animations.2da rows, so a detour on that handler drives these instead.
struct SaberFormStanceMapping {
    bool used = false;
    uint32_t formSpellId = 0;
    char fromName[LastAnimationNameCapacity] = {};
    char toName[LastAnimationNameCapacity] = {};
};

constexpr size_t SaberFormStanceCapacity = 8;
SaberFormStanceMapping saberFormStances[SaberFormStanceCapacity];
uint32_t activeSaberFormSpellId = 0;
void* activeSaberFormBodyGob = nullptr;

std::mutex recentPlaybackMutex;
PendingWeaponObservation pendingWeaponObservations[PendingWeaponObservationCapacity];
size_t pendingWeaponObservationNext = 0;
RecentCompatibleBodyContext recentBodies[RecentBodyCapacity];
PendingBodyOverlay pendingBodyOverlay;
PendingBodyFullPlay pendingBodyFullPlay;
RecentPlayAnimationResolution recentResolutions[RecentResolutionCapacity];
RuntimeRootAnimation runtimeRootAnimations[RuntimeRootAnimationCapacity];
RuntimeRootAnimationClock
    runtimeRootAnimationClocks[RuntimeRootAnimationClockCapacity];
TimedPlayAnimationSet timedAnimationSets[TimedAnimationSetCapacity];
TimedPlayAnimationState timedAnimationStates[TimedAnimationStateCapacity];
TimedAnimationSyncGroupState
    timedAnimationSyncGroups[TimedAnimationSyncGroupCapacity];
volatile LONG playAnimationResolutionSequence = 0;
volatile LONG runtimeRootAnimationSequence = 0;
volatile LONG runtimeRootAnimationClockSequence = 0;
volatile LONG timedAnimationSetsConfigured = 0;
thread_local bool executingBodyAnimation = false;
thread_local bool executingTimedAnimation = false;
bool supportedKotor2Version = false;

void RecordPlayAnimationResolution(const char* originalName, const char* resolvedName) {
    if (!originalName || !*originalName || !resolvedName || !*resolvedName) {
        return;
    }
    const uint32_t sequence = static_cast<uint32_t>(
        InterlockedIncrement(&playAnimationResolutionSequence)
    );
    std::lock_guard<std::mutex> lock(recentPlaybackMutex);
    RecentPlayAnimationResolution& record =
        recentResolutions[sequence % RecentResolutionCapacity];
    record.sequence = sequence;
    record.tick = GetTickCount();
    CopyProbeName(record.originalName, originalName);
    CopyProbeName(record.resolvedName, resolvedName);
}

bool IsSequenceAfter(uint32_t candidate, uint32_t baseline) {
    return static_cast<int32_t>(candidate - baseline) > 0;
}

bool IsSupportedKotor2Version() {
    return supportedKotor2Version;
}

bool HasPrefixInsensitive(const char* value, const char* prefix) {
    if (!value || !prefix) {
        return false;
    }
    return _strnicmp(value, prefix, std::strlen(prefix)) == 0;
}

bool ContainsInsensitive(const char* value, const char* needle) {
    if (!value || !needle || !*needle) {
        return false;
    }
    const size_t valueLength = std::strlen(value);
    const size_t needleLength = std::strlen(needle);
    if (needleLength > valueLength) {
        return false;
    }
    for (size_t index = 0; index + needleLength <= valueLength; ++index) {
        if (_strnicmp(value + index, needle, needleLength) == 0) {
            return true;
        }
    }
    return false;
}

// Player/party clothing bodies: PFB* (female) resolve animations through
// S_Female03 -> S_Female02; PMB* (male, e.g. Atton's PFBEM-equivalent PMBEM)
// have no local animations and chain DIRECTLY to S_Female02 (verified via
// loader: PMBEM supermodel=S_Female02, 0 local anims). The player commoner
// outfits are the exceptional N_* body names: N_CommF -> S_Female03 and
// N_CommM -> S_Female02. Keep those exact so arbitrary NPC bodies and heads
// cannot be selected as the target of a player flourish. Kreia's current
// one-handed party body is an intentional exact exception: it resolves the
// custom clips through the packaged supermodel and needs the same direct X-key
// path, but her heads/stunt/evil bodies must not become generic targets.
bool IsCompatiblePlayerBodyModel(const char* modelName) {
    return HasPrefixInsensitive(modelName, "PFB")
        || HasPrefixInsensitive(modelName, "PMB")
        || (modelName && _stricmp(modelName, "N_CommF") == 0)
        || (modelName && _stricmp(modelName, "N_CommM") == 0)
        || (modelName && _stricmp(modelName, "P_Kreia1hBB") == 0);
}

bool IsRunAnimationName(const char* animationName) {
    return HasPrefixInsensitive(animationName, "run");
}

RecentWeaponProfile ClassifyWeaponModel(const char* modelName) {
    if (!modelName || !HasPrefixInsensitive(modelName, "w_")) {
        return RecentWeaponProfile::Unknown;
    }
    if (HasPrefixInsensitive(modelName, "w_lghtsbr")
            || HasPrefixInsensitive(modelName, "w_shortsbr")
            || HasPrefixInsensitive(modelName, "w_dblsbr")) {
        return RecentWeaponProfile::Lightsaber;
    }
    // Every K2 one-handed ranged family from baseitems.2da (weaponwield=4):
    // Blaster Pistol, Heavy Blaster, Hold-Out Blaster, Ion Blaster, Disruptor
    // Pistol, Sonic Pistol. Heavy and Ion Blasters have no "pstl" in their
    // model names, so each prefix is listed explicitly; the generic "pstl"
    // marker stays as a net for mod-added weapons. Rifle/carbine/repeater
    // families (wield 5/6) use distinct prefixes (w_*Rfl, w_BowCstr,
    // w_BlstrCrbn, w_RptnBlstr, w_HvRptBltr) and stay non-pistol. w_HldOBlst
    // doubles as K2's generic held-out helper model that a single equipped
    // blaster swaps to while locomoting (live capture: the player's pistol
    // renders ONLY as w_HldOBlst_001 during walk/run).
    if (HasPrefixInsensitive(modelName, "w_blstrpstl")
            || HasPrefixInsensitive(modelName, "w_hvyblstr")
            || HasPrefixInsensitive(modelName, "w_hldoblst")
            || HasPrefixInsensitive(modelName, "w_ionblstr")
            || HasPrefixInsensitive(modelName, "w_dsrptpstl")
            || HasPrefixInsensitive(modelName, "w_sonicpstl")
            || ContainsInsensitive(modelName, "pstl")) {
        return RecentWeaponProfile::SinglePistol;
    }
    if (ContainsInsensitive(modelName, "blstr")
            || ContainsInsensitive(modelName, "rfl")
            || ContainsInsensitive(modelName, "bowcstr")
            || ContainsInsensitive(modelName, "repeater")) {
        return RecentWeaponProfile::UnsupportedRanged;
    }
    return RecentWeaponProfile::Blade;
}

// Pick the body most plausibly driven by the player: a drawn weapon
// (g-family ready/flourish) outranks locomotion, which outranks idle fidgets;
// non-dual-pistol bodies dominate dual ones (a dual-pistol candidate is only
// chosen when nothing else is live, which is what makes the suppression
// apply to the actual dual wielder instead of a bystander). Caller holds
// recentPlaybackMutex.
RecentCompatibleBodyContext* ChooseFlourishBody(DWORD now);
RecentCompatibleBodyContext* ChooseFlourishBodyForProfile(
    DWORD now,
    RecentWeaponProfile requiredProfile
);

const char* WeaponProfileName(RecentWeaponProfile profile) {
    switch (profile) {
    case RecentWeaponProfile::Blade:
        return "blade";
    case RecentWeaponProfile::Lightsaber:
        return "lightsaber";
    case RecentWeaponProfile::SinglePistol:
        return "single-pistol";
    case RecentWeaponProfile::DualPistol:
        return "dual-pistol";
    case RecentWeaponProfile::UnsupportedRanged:
        return "unsupported-ranged";
    default:
        return "unknown";
    }
}

// Plays a custom clip on a compatible female player body by re-entering the
// game's own Gob::PlayAnimation on the game thread. flags selects the mode:
//   0x09 = upper-body overlay (0x08) + one-shot (0x01): keeps running legs.
//   0x01 = full-body one-shot: replaces the whole body for a standing flourish.
// Bit 0x01 is K2's one-shot flag; without it Gob::Animate wraps at the clip's
// duration and the flourish loops forever.
bool ExecuteBodyAnimation(void* gob, const char* animationName, uint32_t flags, const char* logTag) {
    if (!gob || !animationName || !*animationName || executingBodyAnimation
            || !IsSupportedKotor2Version()) {
        return false;
    }

    void* localModel = SafeReadGobLocalModel(gob);
    const char* localModelName = SafeReadAnimationName(localModel);
    const bool compatibleBody = IsCompatiblePlayerBodyModel(localModelName);
    void* resolvedAnimation = compatibleBody
        ? FindAnimationInModelChain(localModel, animationName)
        : nullptr;
    if (!compatibleBody || !resolvedAnimation) {
        debugLog(
            "[CustomAnimationCore] %s_UNAVAILABLE gob=%p animation=%s local_model=%s reason=%s\n",
            logTag,
            gob,
            animationName,
            localModelName ? localModelName : "<null>",
            compatibleBody ? "animation-missing-in-chain" : "incompatible-body"
        );
        return false;
    }

    using GobPlayAnimationFn = void(__thiscall*)(void*, const char*, float, uint32_t, float);
    const auto playAnimation = reinterpret_cast<GobPlayAnimationFn>(
        Kotor2GobPlayAnimationAddress
    );
    bool played = false;
    executingBodyAnimation = true;
    __try {
        playAnimation(gob, animationName, 1.0f, flags, 0.0f);
        debugLog(
            "[CustomAnimationCore] %s_PLAY gob=%p animation=%s rate=1.000000 flags=0x%08X local_model=%s\n",
            logTag,
            gob,
            animationName,
            static_cast<unsigned int>(flags),
            localModelName ? localModelName : "<null>"
        );
        played = true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        debugLog(
            "[CustomAnimationCore] %s_ERROR gob=%p animation=%s\n",
            logTag,
            gob,
            animationName
        );
    }
    executingBodyAnimation = false;
    return played;
}

bool TimedTickReached(DWORD now, DWORD target) {
    return static_cast<int32_t>(now - target) >= 0;
}

uint32_t NextTimedRandom(TimedPlayAnimationState& state) {
    uint32_t value = state.randomState;
    if (value == 0) {
        value = static_cast<uint32_t>(
            reinterpret_cast<uintptr_t>(state.gob)
        ) ^ GetTickCount() ^ 0x9e3779b9u;
    }
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    state.randomState = value ? value : 0x6d2b79f5u;
    return state.randomState;
}

uint32_t NextTimedRandom(TimedAnimationSyncGroupState& group) {
    uint32_t value = group.randomState;
    if (value == 0) {
        value = group.groupId ^ GetTickCount() ^ 0x85ebca6bu;
    }
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    group.randomState = value ? value : 0x27d4eb2du;
    return group.randomState;
}

DWORD TimedAnimationIntervalFromRandom(
    uint32_t randomValue,
    const TimedPlayAnimationSet& set
) {
    const uint32_t span =
        set.maximumIntervalMilliseconds - set.minimumIntervalMilliseconds;
    if (span == 0) {
        return set.minimumIntervalMilliseconds;
    }
    if (set.intervalStepMilliseconds > 0) {
        const uint32_t intervalCount =
            span / set.intervalStepMilliseconds + 1;
        return set.minimumIntervalMilliseconds
            + (randomValue % intervalCount)
                * set.intervalStepMilliseconds;
    }
    return set.minimumIntervalMilliseconds
        + (randomValue % (span + 1));
}

DWORD NextTimedAnimationInterval(
    TimedPlayAnimationState& state,
    const TimedPlayAnimationSet& set
) {
    return TimedAnimationIntervalFromRandom(
        NextTimedRandom(state),
        set
    );
}

DWORD NextTimedAnimationInterval(
    TimedAnimationSyncGroupState& group,
    const TimedPlayAnimationSet& set
) {
    return TimedAnimationIntervalFromRandom(
        NextTimedRandom(group),
        set
    );
}

bool TimedAnimationAvailableForGob(void* gob, const char* animationName) {
    if (!gob || !animationName || !*animationName) {
        return false;
    }
    void* localModel = SafeReadGobLocalModel(gob);
    void* addInModel = SafeReadGobAddInModel(gob);
    return FindAnimationInModelChain(localModel, animationName) != nullptr
        || FindAnimationInModelChain(addInModel, animationName) != nullptr;
}

bool IsTimedAnimationChoice(
    const TimedPlayAnimationSet& set,
    const char* animationName
) {
    if (!animationName) {
        return false;
    }
    for (uint32_t index = 0; index < set.choiceCount; ++index) {
        if (_stricmp(set.choices[index], animationName) == 0) {
            return true;
        }
    }
    return false;
}

void CancelTimedAnimationState(
    TimedPlayAnimationState& state,
    const char* reason,
    const char* animationName
) {
    debugLog(
        "[CustomAnimationCore] TIMED_ANIMATION_CANCEL gob=%p source_set=%u reason=%s animation=%s\n",
        state.gob,
        static_cast<unsigned int>(state.setIndex),
        reason ? reason : "<none>",
        animationName ? animationName : "<none>"
    );
    state = TimedPlayAnimationState{};
}

uint32_t FindTimedAnimationSetIndex(const char* sourceName) {
    if (!sourceName || !*sourceName) {
        return InvalidTimedAnimationChoice;
    }
    for (uint32_t index = 0;
            index < TimedAnimationSetCapacity;
            ++index) {
        if (timedAnimationSets[index].used
                && _stricmp(
                    timedAnimationSets[index].sourceName,
                    sourceName
                ) == 0) {
            return index;
        }
    }
    return InvalidTimedAnimationChoice;
}

TimedPlayAnimationState* FindTimedAnimationState(void* gob) {
    for (TimedPlayAnimationState& state : timedAnimationStates) {
        if (state.used && state.gob == gob) {
            return &state;
        }
    }
    return nullptr;
}

TimedAnimationSyncGroupState* FindTimedAnimationSyncGroup(
    uint32_t groupId
) {
    if (groupId == 0) {
        return nullptr;
    }
    for (TimedAnimationSyncGroupState& group : timedAnimationSyncGroups) {
        if (group.used && group.groupId == groupId) {
            return &group;
        }
    }
    return nullptr;
}

uint32_t TimedAnimationStateSyncGroupId(
    const TimedPlayAnimationState& state
) {
    if (!state.used
            || state.setIndex >= TimedAnimationSetCapacity
            || !timedAnimationSets[state.setIndex].used) {
        return 0;
    }
    return timedAnimationSets[state.setIndex].synchronizationGroupId;
}

bool TimedAnimationStateRuntimeIsCurrent(
    const TimedPlayAnimationState& state,
    DWORD now
) {
    return state.used
        && state.gob
        && now - state.lastSeenTick <= TimedAnimationStateMaxAgeMilliseconds
        && SafeReadPointer(
            state.gob,
            Kotor2GobRuntimeRootOffset
        ) == state.runtimeRoot;
}

bool HasOtherActiveTimedAnimationSyncMember(
    const TimedPlayAnimationState& state,
    uint32_t groupId,
    DWORD now
) {
    for (const TimedPlayAnimationState& candidate : timedAnimationStates) {
        if (&candidate == &state
                || TimedAnimationStateSyncGroupId(candidate) != groupId
                || !TimedAnimationStateRuntimeIsCurrent(candidate, now)) {
            continue;
        }
        return true;
    }
    return false;
}

TimedPlayAnimationState* AllocateTimedAnimationState(
    void* gob,
    void* runtimeRoot,
    uint32_t setIndex,
    DWORD now
) {
    TimedPlayAnimationState* state = FindTimedAnimationState(gob);
    if (state && state->runtimeRoot != runtimeRoot) {
        CancelTimedAnimationState(
            *state,
            "runtime-root-changed",
            nullptr
        );
        state = nullptr;
    }
    if (!state) {
        for (TimedPlayAnimationState& candidate : timedAnimationStates) {
            if (!candidate.used
                    || now - candidate.lastSeenTick
                        > TimedAnimationStateMaxAgeMilliseconds) {
                state = &candidate;
                break;
            }
        }
    }
    if (!state) {
        state = &timedAnimationStates[0];
        for (TimedPlayAnimationState& candidate : timedAnimationStates) {
            if (candidate.lastSeenTick < state->lastSeenTick) {
                state = &candidate;
            }
        }
        CancelTimedAnimationState(*state, "capacity-reuse", nullptr);
    }
    if (!state->used) {
        state->used = true;
        state->gob = gob;
        state->runtimeRoot = runtimeRoot;
        state->setIndex = setIndex;
        state->lastChoice = InvalidTimedAnimationChoice;
        state->randomState = static_cast<uint32_t>(
            reinterpret_cast<uintptr_t>(gob)
        ) ^ static_cast<uint32_t>(
            reinterpret_cast<uintptr_t>(runtimeRoot)
        ) ^ now ^ 0xa511e9b3u;
    }
    if (state->setIndex != setIndex) {
        char previousChoice[LastAnimationNameCapacity] = {};
        if (state->setIndex < TimedAnimationSetCapacity
                && state->lastChoice
                    < timedAnimationSets[state->setIndex].choiceCount) {
            CopyProbeName(
                previousChoice,
                timedAnimationSets[state->setIndex]
                    .choices[state->lastChoice]
            );
        }
        state->setIndex = setIndex;
        state->lastChoice = InvalidTimedAnimationChoice;
        if (previousChoice[0]) {
            for (uint32_t index = 0;
                    index < timedAnimationSets[setIndex].choiceCount;
                    ++index) {
                if (_stricmp(
                        timedAnimationSets[setIndex].choices[index],
                        previousChoice
                    ) == 0) {
                    state->lastChoice = index;
                    break;
                }
            }
        }
    }
    state->lastSeenTick = now;
    return state;
}

uint32_t ChooseTimedAnimation(
    TimedPlayAnimationState& state,
    const TimedPlayAnimationSet& set
) {
    uint32_t available[TimedAnimationChoiceCapacity] = {};
    uint32_t availableCount = 0;
    bool hasAlternative = false;
    for (uint32_t index = 0; index < set.choiceCount; ++index) {
        if (!TimedAnimationAvailableForGob(state.gob, set.choices[index])) {
            continue;
        }
        available[availableCount++] = index;
        if (index != state.lastChoice) {
            hasAlternative = true;
        }
    }
    if (availableCount == 0) {
        return InvalidTimedAnimationChoice;
    }

    const uint32_t first = NextTimedRandom(state) % availableCount;
    for (uint32_t offset = 0; offset < availableCount; ++offset) {
        const uint32_t candidate =
            available[(first + offset) % availableCount];
        if (!hasAlternative || candidate != state.lastChoice) {
            return candidate;
        }
    }
    return available[first];
}

uint32_t ChooseSynchronizedTimedAnimation(
    TimedAnimationSyncGroupState& group,
    const TimedPlayAnimationSet& canonicalSet,
    DWORD now
) {
    uint32_t available[TimedAnimationChoiceCapacity] = {};
    uint32_t availableCount = 0;
    bool hasAlternative = false;
    for (uint32_t index = 0;
            index < canonicalSet.choiceCount;
            ++index) {
        bool availableForEveryMember = true;
        for (const TimedPlayAnimationState& state : timedAnimationStates) {
            if (TimedAnimationStateSyncGroupId(state) != group.groupId
                    || !TimedAnimationStateRuntimeIsCurrent(state, now)) {
                continue;
            }
            const TimedPlayAnimationSet& memberSet =
                timedAnimationSets[state.setIndex];
            if (index >= memberSet.choiceCount
                    || _stricmp(
                        memberSet.choices[index],
                        canonicalSet.choices[index]
                    ) != 0
                    || !TimedAnimationAvailableForGob(
                        state.gob,
                        memberSet.choices[index]
                    )) {
                availableForEveryMember = false;
                break;
            }
        }
        if (!availableForEveryMember) {
            continue;
        }
        available[availableCount++] = index;
        if (index != group.lastChoice) {
            hasAlternative = true;
        }
    }
    if (availableCount == 0) {
        return InvalidTimedAnimationChoice;
    }

    const uint32_t first =
        NextTimedRandom(group) % availableCount;
    for (uint32_t offset = 0; offset < availableCount; ++offset) {
        const uint32_t candidate =
            available[(first + offset) % availableCount];
        if (!hasAlternative || candidate != group.lastChoice) {
            return candidate;
        }
    }
    return available[first];
}

bool AdvanceTimedAnimationSyncGroupIfDue(
    TimedAnimationSyncGroupState& group,
    const TimedPlayAnimationSet& canonicalSet,
    DWORD now
) {
    if (group.generation > 0
            && !TimedTickReached(now, group.nextSwitchTick)) {
        return true;
    }
    const uint32_t selected =
        ChooseSynchronizedTimedAnimation(
            group,
            canonicalSet,
            now
        );
    if (selected == InvalidTimedAnimationChoice) {
        return false;
    }

    group.lastChoice = selected;
    group.currentStartTick = now;
    group.nextSwitchTick =
        now + NextTimedAnimationInterval(group, canonicalSet);
    ++group.generation;
    if (group.generation == 0) {
        group.generation = 1;
    }
    debugLog(
        "[CustomAnimationCore] TIMED_ANIMATION_SYNC_ADVANCE group=%u selected=%s next_ms=%u generation=%u\n",
        static_cast<unsigned int>(group.groupId),
        canonicalSet.choices[selected],
        static_cast<unsigned int>(
            group.nextSwitchTick - now
        ),
        static_cast<unsigned int>(group.generation)
    );
    return true;
}

const char* ResolveTimedPlayAnimationRequest(
    void* gob,
    const char* rawName,
    uint32_t flags,
    bool* cancelledForFullBodyExit,
    bool* resumeTimedPhase,
    float* timedPhaseSeconds
) {
    if (cancelledForFullBodyExit) {
        *cancelledForFullBodyExit = false;
    }
    if (resumeTimedPhase) {
        *resumeTimedPhase = false;
    }
    if (timedPhaseSeconds) {
        *timedPhaseSeconds = 0.0f;
    }
    if (!gob || !rawName || !*rawName || executingTimedAnimation
            || InterlockedCompareExchange(
                &timedAnimationSetsConfigured,
                0,
                0
            ) == 0) {
        return nullptr;
    }

    const DWORD now = GetTickCount();
    std::lock_guard<std::mutex> lock(recentPlaybackMutex);

    const uint32_t setIndex =
        FindTimedAnimationSetIndex(rawName);

    TimedPlayAnimationState* existing = FindTimedAnimationState(gob);
    if (setIndex == InvalidTimedAnimationChoice) {
        if (!existing || existing->setIndex >= TimedAnimationSetCapacity) {
            return nullptr;
        }
        const TimedPlayAnimationSet& existingSet =
            timedAnimationSets[existing->setIndex];
        // Overlay gestures do not end a full-body dance. Any other full-body
        // request does, unless it is one of our own pool members.
        if ((flags & 0x08u) == 0
                && !IsTimedAnimationChoice(existingSet, rawName)) {
            if (cancelledForFullBodyExit) {
                *cancelledForFullBodyExit = true;
            }
            CancelTimedAnimationState(
                *existing,
                "non-dance-full-body-request",
                rawName
            );
        }
        return nullptr;
    }

    void* runtimeRoot = SafeReadPointer(gob, Kotor2GobRuntimeRootOffset);
    const TimedPlayAnimationSet& requestedSet =
        timedAnimationSets[setIndex];
    const uint32_t existingGroupId =
        existing ? TimedAnimationStateSyncGroupId(*existing) : 0;
    const bool compatibleSynchronizedSource =
        existingGroupId != 0
        && existingGroupId == requestedSet.synchronizationGroupId;
    if (existing
            && existing->runtimeRoot == runtimeRoot
            && (existing->setIndex == setIndex
                || compatibleSynchronizedSource)
            && existing->lastChoice < requestedSet.choiceCount) {
        // Some scripts reissue their looping source request. Treat that as a
        // continuation of the current scheduled clip instead of rolling a new
        // choice and cutting the dance before its configured boundary. K2's
        // Telos dancers alternate dance/dance1 every few seconds, so sources
        // in one validated synchronization group are equivalent here.
        existing->setIndex = setIndex;
        TimedPlayAnimationSet& existingSet =
            timedAnimationSets[setIndex];
        TimedAnimationSyncGroupState* existingSyncGroup =
            FindTimedAnimationSyncGroup(
                existingSet.synchronizationGroupId
            );
        if (existingSyncGroup) {
            if (!AdvanceTimedAnimationSyncGroupIfDue(
                    *existingSyncGroup,
                    existingSet,
                    now
                )
                    || existingSyncGroup->lastChoice
                        >= existingSet.choiceCount
                    || !TimedAnimationAvailableForGob(
                        existing->gob,
                        existingSet.choices[
                            existingSyncGroup->lastChoice
                        ]
                    )) {
                CancelTimedAnimationState(
                    *existing,
                    "synchronized-continuation-unavailable",
                    rawName
                );
                return nullptr;
            }
            existing->lastChoice =
                existingSyncGroup->lastChoice;
            existing->nextSwitchTick =
                existingSyncGroup->nextSwitchTick;
            existing->currentStartTick =
                existingSyncGroup->currentStartTick;
            existing->syncGeneration =
                existingSyncGroup->generation;
        }
        else if (TimedTickReached(
                now,
                existing->nextSwitchTick
            )) {
            const uint32_t selected =
                ChooseTimedAnimation(*existing, existingSet);
            if (selected == InvalidTimedAnimationChoice) {
                CancelTimedAnimationState(
                    *existing,
                    "continuation-custom-clips-unavailable",
                    rawName
                );
                return nullptr;
            }
            existing->lastChoice = selected;
            existing->currentStartTick = now;
            existing->nextSwitchTick =
                now + NextTimedAnimationInterval(
                    *existing,
                    existingSet
                );
        }
        existing->lastSeenTick = now;
        if (resumeTimedPhase) {
            *resumeTimedPhase = true;
        }
        if (timedPhaseSeconds) {
            *timedPhaseSeconds =
                static_cast<float>(
                    now - existing->currentStartTick
                ) / 1000.0f;
        }
        debugLog(
            "[CustomAnimationCore] TIMED_ANIMATION_CONTINUE gob=%p source=%s selected=%s phase=%.3f next_ms=%u sync_group=%u generation=%u\n",
            gob,
            existingSet.sourceName,
            existingSet.choices[existing->lastChoice],
            timedPhaseSeconds ? *timedPhaseSeconds : 0.0f,
            static_cast<unsigned int>(
                existing->nextSwitchTick - now
            ),
            static_cast<unsigned int>(
                existingSet.synchronizationGroupId
            ),
            static_cast<unsigned int>(existing->syncGeneration)
        );
        return existingSet.choices[existing->lastChoice];
    }

    TimedPlayAnimationState* state = AllocateTimedAnimationState(
        gob,
        runtimeRoot,
        setIndex,
        now
    );
    TimedPlayAnimationSet& set = timedAnimationSets[setIndex];
    uint32_t selected = InvalidTimedAnimationChoice;
    TimedAnimationSyncGroupState* syncGroup =
        FindTimedAnimationSyncGroup(set.synchronizationGroupId);
    bool groupHasActivePeer = false;
    if (syncGroup) {
        groupHasActivePeer =
            HasOtherActiveTimedAnimationSyncMember(
                *state,
                syncGroup->groupId,
                now
            );
        if (!groupHasActivePeer) {
            syncGroup->generation = 0;
            syncGroup->currentStartTick = 0;
            syncGroup->nextSwitchTick = 0;
        }
        if (AdvanceTimedAnimationSyncGroupIfDue(
                *syncGroup,
                set,
                now
            )
                && syncGroup->lastChoice < set.choiceCount
                && TimedAnimationAvailableForGob(
                    state->gob,
                    set.choices[syncGroup->lastChoice]
                )) {
            selected = syncGroup->lastChoice;
        }
    }
    else {
        selected = ChooseTimedAnimation(*state, set);
    }
    if (selected == InvalidTimedAnimationChoice) {
        CancelTimedAnimationState(
            *state,
            "no-available-custom-clip",
            rawName
        );
        debugLog(
            "[CustomAnimationCore] TIMED_ANIMATION_KEEP gob=%p source=%s reason=no-available-custom-clip\n",
            gob,
            rawName
        );
        return nullptr;
    }

    state->lastChoice = selected;
    if (syncGroup) {
        state->currentStartTick = syncGroup->currentStartTick;
        state->nextSwitchTick = syncGroup->nextSwitchTick;
        state->syncGeneration = syncGroup->generation;
        if (groupHasActivePeer) {
            if (resumeTimedPhase) {
                *resumeTimedPhase = true;
            }
            if (timedPhaseSeconds) {
                *timedPhaseSeconds =
                    static_cast<float>(
                        now - syncGroup->currentStartTick
                    ) / 1000.0f;
            }
        }
    }
    else {
        state->currentStartTick = now;
        state->nextSwitchTick =
            now + NextTimedAnimationInterval(*state, set);
        state->syncGeneration = 0;
    }
    state->lastSeenTick = now;
    debugLog(
        "[CustomAnimationCore] TIMED_ANIMATION_START gob=%p source=%s selected=%s next_ms=%u rate=%.3f sync_group=%u generation=%u\n",
        gob,
        set.sourceName,
        set.choices[selected],
        static_cast<unsigned int>(state->nextSwitchTick - now),
        set.playbackRate,
        static_cast<unsigned int>(set.synchronizationGroupId),
        static_cast<unsigned int>(state->syncGeneration)
    );
    return set.choices[selected];
}

void ExecuteTimedAnimationCall(
    void* gob,
    const char* animationName,
    float playbackRate
) {
    using GobPlayAnimationFn =
        void(__thiscall*)(void*, const char*, float, uint32_t, float);
    const auto playAnimation = reinterpret_cast<GobPlayAnimationFn>(
        Kotor2GobPlayAnimationAddress
    );
    executingTimedAnimation = true;
    __try {
        // The third argument is playback rate, not blend time. Flags zero
        // keeps the selected dance looping; the animation's MDL transition
        // time controls its native crossfade.
        playAnimation(gob, animationName, playbackRate, 0, 0.0f);
        debugLog(
            "[CustomAnimationCore] TIMED_ANIMATION_SWITCH gob=%p animation=%s rate=%.3f flags=0x00000000\n",
            gob,
            animationName,
            playbackRate
        );
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        debugLog(
            "[CustomAnimationCore] TIMED_ANIMATION_ERROR gob=%p animation=%s\n",
            gob,
            animationName
        );
    }
    executingTimedAnimation = false;
}

void ServiceTimedPlayAnimationSets() {
    if (executingTimedAnimation
            || InterlockedCompareExchange(
                &timedAnimationSetsConfigured,
                0,
                0
            ) == 0
            || !IsSupportedKotor2Version()) {
        return;
    }

    void* gob = nullptr;
    float playbackRate = 1.0f;
    char animationName[LastAnimationNameCapacity] = {};
    {
        const DWORD now = GetTickCount();
        std::lock_guard<std::mutex> lock(recentPlaybackMutex);

        for (TimedPlayAnimationState& state : timedAnimationStates) {
            if (state.used
                    && !TimedAnimationStateRuntimeIsCurrent(state, now)) {
                CancelTimedAnimationState(
                    state,
                    "stale-gob",
                    nullptr
                );
            }
        }

        for (TimedAnimationSyncGroupState& group :
                timedAnimationSyncGroups) {
            if (!group.used
                    || group.generation == 0
                    || !TimedTickReached(now, group.nextSwitchTick)) {
                continue;
            }

            TimedPlayAnimationSet* canonicalSet = nullptr;
            for (const TimedPlayAnimationState& state :
                    timedAnimationStates) {
                if (TimedAnimationStateSyncGroupId(state)
                        == group.groupId
                        && TimedAnimationStateRuntimeIsCurrent(
                            state,
                            now
                        )) {
                    canonicalSet =
                        &timedAnimationSets[state.setIndex];
                    break;
                }
            }
            if (!canonicalSet) {
                group.lastChoice = InvalidTimedAnimationChoice;
                group.currentStartTick = 0;
                group.nextSwitchTick = 0;
                group.generation = 0;
                continue;
            }

            if (!AdvanceTimedAnimationSyncGroupIfDue(
                    group,
                    *canonicalSet,
                    now
                )) {
                for (TimedPlayAnimationState& state :
                        timedAnimationStates) {
                    if (TimedAnimationStateSyncGroupId(state)
                            == group.groupId) {
                        CancelTimedAnimationState(
                            state,
                            "no-common-synchronized-clip",
                            nullptr
                        );
                    }
                }
                group.lastChoice = InvalidTimedAnimationChoice;
                group.currentStartTick = 0;
                group.nextSwitchTick = 0;
                group.generation = 0;
                continue;
            }
        }

        for (TimedPlayAnimationState& state : timedAnimationStates) {
            if (!state.used
                    || state.setIndex >= TimedAnimationSetCapacity
                    || !timedAnimationSets[state.setIndex].used) {
                continue;
            }

            TimedPlayAnimationSet& set =
                timedAnimationSets[state.setIndex];
            TimedAnimationSyncGroupState* syncGroup =
                FindTimedAnimationSyncGroup(
                    set.synchronizationGroupId
                );
            if (syncGroup) {
                if (state.syncGeneration
                        == syncGroup->generation) {
                    continue;
                }
                if (syncGroup->lastChoice >= set.choiceCount
                        || !TimedAnimationAvailableForGob(
                            state.gob,
                            set.choices[syncGroup->lastChoice]
                        )) {
                    CancelTimedAnimationState(
                        state,
                        "synchronized-clip-unavailable",
                        nullptr
                    );
                    continue;
                }
                state.lastChoice = syncGroup->lastChoice;
                state.currentStartTick =
                    syncGroup->currentStartTick;
                state.nextSwitchTick =
                    syncGroup->nextSwitchTick;
                state.syncGeneration =
                    syncGroup->generation;
                state.lastSeenTick = now;
                gob = state.gob;
                playbackRate = set.playbackRate;
                CopyProbeName(
                    animationName,
                    set.choices[state.lastChoice]
                );
                break;
            }

            if (!TimedTickReached(now, state.nextSwitchTick)) {
                continue;
            }

            const uint32_t selected = ChooseTimedAnimation(state, set);
            if (selected == InvalidTimedAnimationChoice) {
                CancelTimedAnimationState(
                    state,
                    "custom-clips-no-longer-available",
                    nullptr
                );
                continue;
            }
            state.lastChoice = selected;
            state.currentStartTick = now;
            state.nextSwitchTick =
                now + NextTimedAnimationInterval(state, set);
            state.lastSeenTick = now;
            gob = state.gob;
            playbackRate = set.playbackRate;
            CopyProbeName(animationName, set.choices[selected]);
            break;
        }
    }

    if (!gob || !animationName[0]) {
        return;
    }
    ExecuteTimedAnimationCall(gob, animationName, playbackRate);
}

// Gob::PlayAnimation remains responsible for claiming and cancelling timed
// sets. Gob::Animate supplies the per-frame game-thread heartbeat so a lone
// looping dancer still advances even when the engine issues no further
// PlayAnimation requests.
extern "C" void __cdecl ServiceTimedAnimationsOnGobAnimate(
    void* gob,
    float deltaSeconds) {
    void* runtimeRoot = SafeReadPointer(gob, Kotor2GobRuntimeRootOffset);
    if (runtimeRoot != nullptr) {
        const DWORD now = GetTickCount();
        const uint32_t sequence = static_cast<uint32_t>(
            InterlockedIncrement(&runtimeRootAnimationClockSequence));
        std::lock_guard<std::mutex> lock(recentPlaybackMutex);
        RuntimeRootAnimationClock* slot = nullptr;
        for (RuntimeRootAnimationClock& record : runtimeRootAnimationClocks) {
            if (record.runtimeRoot == runtimeRoot) {
                slot = &record;
                break;
            }
            if (slot == nullptr &&
                (record.runtimeRoot == nullptr ||
                 now - record.tick > 30'000)) {
                slot = &record;
            }
        }
        if (slot == nullptr) {
            slot = &runtimeRootAnimationClocks[
                sequence % RuntimeRootAnimationClockCapacity];
        }
        slot->runtimeRoot = runtimeRoot;
        slot->sequence = sequence;
        slot->tick = now;
        slot->deltaSeconds =
            std::isfinite(deltaSeconds) && deltaSeconds > 0.0f
                ? deltaSeconds
                : 0.0f;
    }
    ServiceTimedPlayAnimationSets();
}

void ExecutePendingBodyOverlay(void* gob, const char* animationName) {
    ExecuteBodyAnimation(gob, animationName, 0x09, "BODY_OVERLAY");
}

RecentCompatibleBodyContext* ChooseFlourishBody(DWORD now) {
    RecentCompatibleBodyContext* best = nullptr;
    int bestScore = -1;
    for (RecentCompatibleBodyContext& body : recentBodies) {
        if (!body.gob || now - body.tick > RecentBodyMaxAgeMilliseconds) {
            continue;
        }
        int score = 1;
        if (HasPrefixInsensitive(body.animationName, "g")) {
            score = 3;
        }
        else if (IsRunAnimationName(body.animationName)
                || HasPrefixInsensitive(body.animationName, "walk")) {
            score = 2;
        }
        if (body.profile != RecentWeaponProfile::DualPistol) {
            score += 8;
        }
        if (!best || score > bestScore
                || (score == bestScore && body.tick > best->tick)) {
            best = &body;
            bestScore = score;
        }
    }
    return best;
}

RecentCompatibleBodyContext* ChooseFlourishBodyForProfile(
    DWORD now,
    RecentWeaponProfile requiredProfile
) {
    RecentCompatibleBodyContext* best = nullptr;
    int bestScore = -1;
    for (RecentCompatibleBodyContext& body : recentBodies) {
        if (!body.gob || body.profile != requiredProfile
                || now - body.tick > RecentBodyMaxAgeMilliseconds) {
            continue;
        }
        int score = 1;
        if (HasPrefixInsensitive(body.animationName, "g")) {
            score = 3;
        }
        else if (IsRunAnimationName(body.animationName)
                || HasPrefixInsensitive(body.animationName, "walk")) {
            score = 2;
        }
        if (!best || score > bestScore
                || (score == bestScore && body.tick > best->tick)) {
            best = &body;
            bestScore = score;
        }
    }
    return best;
}

// Serviced on the game thread from every hooked PlayAnimation call so a standing
// flourish starts within ~1 frame even when the player body itself is idle. The
// stored gob is re-validated inside ExecuteBodyAnimation before playing.
void ServicePendingBodyFullPlay() {
    if (executingBodyAnimation) {
        return;
    }

    void* gob = nullptr;
    char animationName[LastAnimationNameCapacity] = {};
    {
        std::lock_guard<std::mutex> lock(recentPlaybackMutex);
        if (!pendingBodyFullPlay.requested) {
            return;
        }
        const DWORD age = GetTickCount() - pendingBodyFullPlay.tick;
        if (!pendingBodyFullPlay.gob || age > PendingFullPlayWindowMilliseconds) {
            pendingBodyFullPlay.requested = false;
            return;
        }
        gob = pendingBodyFullPlay.gob;
        CopyProbeName(animationName, pendingBodyFullPlay.animationName);
        pendingBodyFullPlay.requested = false;
    }

    // Overlay flags (0x08|0x01), not a full-body replace: standing flourish
    // variants are sparse upper-body clips, and the ready handoff must preserve
    // the active custom-animation state rather than resetting the engine stack.
    ExecuteBodyAnimation(gob, animationName, 0x09, "BODY_FULLPLAY");
}

void TrackRecentPlaybackContext(void* gob, const char* animationName, const char* modelName) {
    if (!gob || !animationName || !modelName || executingBodyAnimation) {
        return;
    }

    const DWORD now = GetTickCount();
    void* runtimeRoot =
        SafeReadPointer(gob, Kotor2GobRuntimeRootOffset);
    if (runtimeRoot != nullptr) {
        const uint32_t sequence = static_cast<uint32_t>(
            InterlockedIncrement(&runtimeRootAnimationSequence));
        std::lock_guard<std::mutex> lock(recentPlaybackMutex);
        RuntimeRootAnimation* slot = nullptr;
        for (RuntimeRootAnimation& record : runtimeRootAnimations) {
            if (record.runtimeRoot == runtimeRoot) {
                slot = &record;
                break;
            }
            if (slot == nullptr &&
                (record.runtimeRoot == nullptr ||
                 now - record.tick > 30'000)) {
                slot = &record;
            }
        }
        if (slot == nullptr) {
            slot = &runtimeRootAnimations[
                sequence % RuntimeRootAnimationCapacity];
        }
        slot->runtimeRoot = runtimeRoot;
        slot->sequence = sequence;
        slot->tick = now;
        CopyProbeName(slot->modelName, modelName);
        CopyProbeName(slot->animationName, animationName);
    }

    RecentWeaponProfile weaponProfile = ClassifyWeaponModel(modelName);
    // The g1 family identifies a single pistol only when the model itself is
    // unknown. Never let an animation label override a concrete vibroblade,
    // lightsaber, rifle, or other equipped-weapon model.
    if (weaponProfile == RecentWeaponProfile::Unknown
            && HasPrefixInsensitive(animationName, "g1")) {
        weaponProfile = RecentWeaponProfile::SinglePistol;
    }
    if (weaponProfile != RecentWeaponProfile::Unknown) {
        static RecentWeaponProfile lastLoggedPendingProfile = RecentWeaponProfile::Unknown;
        std::lock_guard<std::mutex> lock(recentPlaybackMutex);
        PendingWeaponObservation& slot =
            pendingWeaponObservations[pendingWeaponObservationNext];
        pendingWeaponObservationNext =
            (pendingWeaponObservationNext + 1) % PendingWeaponObservationCapacity;
        slot.gob = gob;
        slot.profile = weaponProfile;
        slot.tick = now;
        CopyProbeName(slot.animationName, animationName);
        if (weaponProfile != lastLoggedPendingProfile) {
            lastLoggedPendingProfile = weaponProfile;
            debugLog(
                "[CustomAnimationCore] WEAPON_PROFILE_PENDING gob=%p model=%s anim=%s profile=%s\n",
                gob,
                modelName,
                animationName,
                WeaponProfileName(weaponProfile)
            );
        }
        return;
    }

    if (!IsCompatiblePlayerBodyModel(modelName)) {
        return;
    }

    char overlayName[LastAnimationNameCapacity] = {};
    bool shouldPlayOverlay = false;
    RecentWeaponProfile pairedProfileForLog = RecentWeaponProfile::Unknown;
    bool profileChangedForLog = false;
    {
        static RecentWeaponProfile lastLoggedBodyProfile = RecentWeaponProfile::Unknown;
        std::lock_guard<std::mutex> lock(recentPlaybackMutex);
        RecentCompatibleBodyContext* slot = nullptr;
        for (RecentCompatibleBodyContext& body : recentBodies) {
            if (body.gob == gob) {
                slot = &body;
                break;
            }
            if (!slot && (!body.gob
                    || now - body.tick > RecentBodyMaxAgeMilliseconds)) {
                slot = &body;
            }
        }
        if (!slot) {
            slot = &recentBodies[0];
            for (RecentCompatibleBodyContext& body : recentBodies) {
                if (body.tick < slot->tick) {
                    slot = &body;
                }
            }
        }
        RecentCompatibleBodyContext& recentCompatibleBodyContext = *slot;
        recentCompatibleBodyContext.gob = gob;
        recentCompatibleBodyContext.tick = now;
        CopyProbeName(recentCompatibleBodyContext.animationName, animationName);

        // Each equipped weapon gob plays the same animation name immediately
        // before its body does, so counting DISTINCT pistol gobs inside the
        // pairing window separates one pistol from two (Atton dual-wields by
        // default; the single-pistol flourish must not fire for him then).
        void* pistolGobs[PendingWeaponObservationCapacity] = {};
        size_t pistolGobCount = 0;
        bool sawLightsaber = false;
        bool sawBlade = false;
        bool sawUnsupportedRanged = false;
        for (const PendingWeaponObservation& observed : pendingWeaponObservations) {
            if (observed.profile == RecentWeaponProfile::Unknown
                    || now - observed.tick > PendingWeaponPairWindowMilliseconds
                    || _stricmp(observed.animationName, animationName) != 0) {
                continue;
            }
            if (observed.profile == RecentWeaponProfile::SinglePistol) {
                bool alreadyCounted = false;
                for (size_t index = 0; index < pistolGobCount; ++index) {
                    if (pistolGobs[index] == observed.gob) {
                        alreadyCounted = true;
                        break;
                    }
                }
                if (!alreadyCounted) {
                    pistolGobs[pistolGobCount++] = observed.gob;
                }
            }
            else if (observed.profile == RecentWeaponProfile::Lightsaber) {
                sawLightsaber = true;
            }
            else if (observed.profile == RecentWeaponProfile::Blade) {
                sawBlade = true;
            }
            else if (observed.profile == RecentWeaponProfile::UnsupportedRanged) {
                sawUnsupportedRanged = true;
            }
        }
        if (pistolGobCount >= 2) {
            recentCompatibleBodyContext.profile = RecentWeaponProfile::DualPistol;
        }
        else if (pistolGobCount == 1) {
            recentCompatibleBodyContext.profile = RecentWeaponProfile::SinglePistol;
        }
        else if (sawLightsaber) {
            recentCompatibleBodyContext.profile = RecentWeaponProfile::Lightsaber;
        }
        else if (sawUnsupportedRanged) {
            recentCompatibleBodyContext.profile = RecentWeaponProfile::UnsupportedRanged;
        }
        else if (sawBlade) {
            recentCompatibleBodyContext.profile = RecentWeaponProfile::Blade;
        }
        pairedProfileForLog = recentCompatibleBodyContext.profile;
        if (pairedProfileForLog != lastLoggedBodyProfile) {
            lastLoggedBodyProfile = pairedProfileForLog;
            profileChangedForLog = true;
        }

        const DWORD requestAge = now - pendingBodyOverlay.tick;
        if (IsRunAnimationName(animationName)
                && pendingBodyOverlay.requested
                && pendingBodyOverlay.gob == gob
                && requestAge <= PendingOverlayWindowMilliseconds) {
            CopyProbeName(overlayName, pendingBodyOverlay.animationName);
            pendingBodyOverlay.requested = false;
            shouldPlayOverlay = overlayName[0] != '\0';
        }
        else if (pendingBodyOverlay.requested
                && requestAge > PendingOverlayWindowMilliseconds) {
            pendingBodyOverlay.requested = false;
        }
    }

    if (profileChangedForLog) {
        debugLog(
            "[CustomAnimationCore] COMPATIBLE_BODY_PROFILE model=%s anim=%s profile=%s\n",
            modelName,
            animationName,
            WeaponProfileName(pairedProfileForLog)
        );
    }

    if (shouldPlayOverlay) {
        ExecutePendingBodyOverlay(gob, overlayName);
    }
}

bool CopyRuntimeRootAnimationResult(
    const RuntimeRootAnimation& record,
    char* outputName,
    uint32_t outputCapacity,
    uint32_t* outputSequence,
    uint32_t* outputAgeMilliseconds
) {
    const size_t nameLength = std::strlen(record.animationName);
    const size_t maximumCopy =
        static_cast<size_t>(outputCapacity - 1);
    const size_t copyCount =
        nameLength < maximumCopy ? nameLength : maximumCopy;
    __try {
        std::memcpy(outputName, record.animationName, copyCount);
        outputName[copyCount] = '\0';
        if (outputSequence) {
            *outputSequence = record.sequence;
        }
        if (outputAgeMilliseconds) {
            *outputAgeMilliseconds = GetTickCount() - record.tick;
        }
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool CopyRuntimeRootModelNameResult(
    const RuntimeRootAnimation& record,
    char* outputName,
    uint32_t outputCapacity
) {
    const size_t nameLength = std::strlen(record.modelName);
    const size_t maximumCopy =
        static_cast<size_t>(outputCapacity - 1);
    const size_t copyCount =
        nameLength < maximumCopy ? nameLength : maximumCopy;
    __try {
        std::memcpy(outputName, record.modelName, copyCount);
        outputName[copyCount] = '\0';
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool CopyRuntimeRootAnimationClockResult(
    const RuntimeRootAnimationClock& record,
    float* outputDeltaSeconds,
    uint32_t* outputSequence,
    uint32_t* outputAgeMilliseconds
) {
    __try {
        *outputDeltaSeconds = record.deltaSeconds;
        *outputSequence = record.sequence;
        if (outputAgeMilliseconds) {
            *outputAgeMilliseconds = GetTickCount() - record.tick;
        }
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

uintptr_t SafeReadReturnAddress(const char** stackSlot) {
    if (!stackSlot) {
        return 0;
    }

    __try {
        return reinterpret_cast<uintptr_t>(*(stackSlot - 1));
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

const char* ResolveRegisteredNameForId(uint16_t requestedId, uint16_t* resolvedIdOut = nullptr) {
    uint16_t resolvedId = requestedId;
    const char* animName = CustomAnimationRegistry::Instance().LookupAnimationNameById(requestedId);
    if (!animName) {
        const uint16_t mappedId = CustomAnimationRegistry::Instance().LookupAnimationIdOverride(requestedId);
        if (mappedId != InvalidAnimationId) {
            resolvedId = mappedId;
            animName = CustomAnimationRegistry::Instance().LookupAnimationNameById(mappedId);
        }
    }

    if (resolvedIdOut) {
        *resolvedIdOut = resolvedId;
    }
    return animName;
}

bool ShouldLogInterestingSequence(LONG sequence, const char* name) {
    if (sequence <= 500) {
        return true;
    }

    return IsInterestingAnimationName(name) && (sequence % 1000 == 0);
}

uint32_t ResolveAnimationOverride(
    const char* source,
    uint8_t resolverFamily,
    uint32_t vanillaId,
    const uint32_t* key1,
    const uint32_t* key2
) {
    const uint8_t resolverKey1 = LowByteOrZero(key1);
    const uint8_t resolverKey2 = LowByteOrZero(key2);

    const char* animName = CustomAnimationRegistry::Instance().LookupRegisteredResolverAnim(
        resolverFamily,
        resolverKey1,
        resolverKey2
    );
    if (!animName) {
        debugLog(
            "[CustomAnimationCore] %s miss family=%u keys=(%u,%u); keeping %u\n",
            source,
            resolverFamily,
            resolverKey1,
            resolverKey2,
            vanillaId
        );
        return vanillaId;
    }

    const uint16_t mappedId = CustomAnimationRegistry::Instance().LookupAnimationId(animName);
    if (mappedId == InvalidAnimationId) {
        debugLog(
            "[CustomAnimationCore] %s mapping family=%u keys=(%u,%u)->%s has no registered id; keeping %u\n",
            source,
            resolverFamily,
            resolverKey1,
            resolverKey2,
            animName,
            vanillaId
        );
        return vanillaId;
    }

    debugLog(
        "[CustomAnimationCore] %s override family=%u keys=(%u,%u): %u -> %u (%s)\n",
        source,
        resolverFamily,
        resolverKey1,
        resolverKey2,
        vanillaId,
        mappedId,
        animName
    );
    return mappedId;
}
}

extern "C" uint32_t __cdecl ResolveMeleeAnimationOverride(
    uint32_t vanillaId,
    const uint32_t* key1,
    const uint32_t* key2
) {
    return ResolveAnimationOverride(
        "melee",
        static_cast<uint8_t>(AnimationResolverFamily::Melee),
        vanillaId,
        key1,
        key2
    );
}

extern "C" uint32_t __cdecl ResolveRangedAnimationOverride(
    uint32_t vanillaId,
    const uint32_t* key1,
    const uint32_t* key2
) {
    return ResolveAnimationOverride(
        "ranged",
        static_cast<uint8_t>(AnimationResolverFamily::Ranged),
        vanillaId,
        key1,
        key2
    );
}

extern "C" uint32_t __cdecl ResolveCustomAnimationNameFromId(
    uint32_t animationId,
    void* outputString
) {
    const uint16_t requestedId = static_cast<uint16_t>(animationId & 0xffff);
    uint16_t resolvedId = requestedId;
    const char* animName = CustomAnimationRegistry::Instance().LookupAnimationNameById(requestedId);
    if (!animName) {
        const uint16_t mappedId = CustomAnimationRegistry::Instance().LookupAnimationIdOverride(requestedId);
        if (mappedId != InvalidAnimationId) {
            resolvedId = mappedId;
            animName = CustomAnimationRegistry::Instance().LookupAnimationNameById(mappedId);
        }
    }

    if (!animName) {
        debugLog("[CustomAnimationCore] GetAnimationName miss for id %u\n", animationId);
        return 0;
    }

    if (!AssignCExoString(outputString, animName)) {
        debugLog("[CustomAnimationCore] GetAnimationName failed to assign %s for id %u\n", animName, animationId);
        return 0;
    }

    if (resolvedId != requestedId) {
        debugLog(
            "[CustomAnimationCore] GetAnimationName override id %u -> %u (%s)\n",
            animationId,
            resolvedId,
            animName
        );
    }
    else {
        debugLog("[CustomAnimationCore] GetAnimationName override id %u -> %s\n", animationId, animName);
    }
    return 1;
}

void ResolveSetAnimationIdOverride(const char* context, uint32_t* animationIdSlot) {
    if (!animationIdSlot) {
        return;
    }

    uint16_t vanillaId = InvalidAnimationId;
    __try {
        vanillaId = static_cast<uint16_t>(*animationIdSlot & 0xffff);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }

    const uint16_t mappedId = CustomAnimationRegistry::Instance().LookupAnimationIdOverride(vanillaId);
    const char* registeredName = CustomAnimationRegistry::Instance().LookupAnimationNameById(vanillaId);

    static LONG requestLogCount = 0;
    const LONG requestLog = InterlockedIncrement(&requestLogCount);
    if (mappedId == InvalidAnimationId || mappedId == vanillaId) {
        if (registeredName) {
            debugLog(
                "[CustomAnimationCore] %s request #%ld slot=%p registered custom id=%u (%s) pass-through\n",
                context,
                requestLog,
                animationIdSlot,
                vanillaId,
                registeredName
            );
        }
        else if (requestLog <= 200) {
            debugLog(
                "[CustomAnimationCore] %s request #%ld slot=%p id=%u no override\n",
                context,
                requestLog,
                animationIdSlot,
                vanillaId
            );
        }
        return;
    }

    __try {
        *animationIdSlot = mappedId;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }

    if (requestLog <= 200) {
        const char* mappedName = CustomAnimationRegistry::Instance().LookupAnimationNameById(mappedId);
        debugLog(
            "[CustomAnimationCore] %s request #%ld slot=%p id override %u -> %u (%s)\n",
            context,
            requestLog,
            animationIdSlot,
            vanillaId,
            mappedId,
            mappedName ? mappedName : "<unknown>"
        );
    }
}

extern "C" void __cdecl OverrideSetAnimationId(uint32_t* animationIdSlot) {
    ResolveSetAnimationIdOverride("SetAnimation", animationIdSlot);
}

extern "C" void __cdecl OverrideSetAnimationInternalId(uint32_t* animationIdSlot) {
    ResolveSetAnimationIdOverride("SetAnimationInternal", animationIdSlot);
}

extern "C" void __cdecl LogPlayAnimationRequest(void* gob, const char** animNameSlot) {
    static LONG requestLogCount = 0;
    const LONG requestLog = InterlockedIncrement(&requestLogCount);

    const char* rawName = nullptr;
    __try {
        rawName = animNameSlot ? *animNameSlot : nullptr;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        rawName = nullptr;
    }

    rawName = SafeReadCString(rawName);
    const uintptr_t caller = SafeReadReturnAddress(animNameSlot);
    void* localModel = SafeReadGobLocalModel(gob);
    const char* localModelName = SafeReadAnimationName(localModel);
    const char* plannedOverride = CustomAnimationRegistry::Instance()
        .LookupPlayAnimationNameOverrideForModel(localModelName, rawName);

    if (requestLog <= 200 || IsInterestingAnimationName(rawName)) {
        debugLog(
            "[CustomAnimationCore] Gob::PlayAnimation ENTRY #%ld gob=%p caller=%p raw_name=%s planned=%s local_model=%s slot=%p\n",
            requestLog,
            gob,
            reinterpret_cast<void*>(caller),
            rawName ? rawName : "<null>",
            plannedOverride ? plannedOverride : "<none>",
            localModelName ? localModelName : "<null>",
            animNameSlot
        );
    }

    if (requestLog > 120 && !IsInterestingAnimationName(rawName) && !plannedOverride) {
        return;
    }

    __try {
        debugLog(
            "[CustomAnimationCore] Gob::PlayAnimation ENTRY_DONE #%ld gob=%p raw_name=%s caller=%p\n",
            requestLog,
            gob,
            rawName ? rawName : "<null>",
            reinterpret_cast<void*>(caller)
        );
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        debugLog(
            "[CustomAnimationCore] Gob::PlayAnimation ENTRY_DONE #%ld gob=%p raw_name=<invalid:%p>\n",
            requestLog,
            gob,
            animNameSlot
        );
    }
}

extern "C" const char* __cdecl ResolvePlayAnimationNameRegisterOverride(const char* rawName, void* gob) {
    static LONG registerLogCount = 0;
    const LONG registerLog = InterlockedIncrement(&registerLogCount);
    const char* safeName = SafeReadCString(rawName);
    void* localModel = SafeReadGobLocalModel(gob);
    const char* localModelName = SafeReadAnimationName(localModel);
    const char* overrideName = CustomAnimationRegistry::Instance()
        .ResolvePlayAnimationNameOverrideForModel(localModelName, safeName);
    if (!overrideName) {
        RecordPlayAnimationResolution(safeName, safeName);
        // PlayAnimation's register path can run every animation frame.  Do not
        // make an attached Win32 debugger synchronously consume hundreds of
        // thousands of identical dance/pause messages; the dedicated timed
        // start/switch/cancel records retain the actionable lifecycle signal.
        if (ShouldLogInterestingSequence(registerLog, safeName)) {
            debugLog(
                "[CustomAnimationCore] Gob::PlayAnimation REGISTER_KEEP #%ld gob=%p name=%s local_model=%s\n",
                registerLog,
                gob,
                safeName ? safeName : "<null>",
                localModelName ? localModelName : "<null>"
            );
        }
        return rawName;
    }

    // Ready-stance destinations are globally registered so the content DLL can
    // borrow g2w1 for the immediate ignition transition. Scope every route to
    // that destination (including the permanent g2r3 mapping) to the exact body
    // selected when the form button was clicked. Availability through a shared
    // supermodel alone must never put companions such as Kreia into the stance.
    bool registeredSaberFormStanceDestination = false;
    bool activeSaberFormStanceTarget = false;
    bool lazilyPinnedSaberFormBody = false;
    void* scopedSaberFormBodyGob = nullptr;
    {
        std::lock_guard<std::mutex> lock(recentPlaybackMutex);
        for (const SaberFormStanceMapping& stance : saberFormStances) {
            if (!stance.used || _stricmp(stance.toName, overrideName) != 0) {
                continue;
            }
            registeredSaberFormStanceDestination = true;
            if (activeSaberFormSpellId == stance.formSpellId) {
                // The GUI form callback fires just before the engine emits the
                // lightsaber/body g2 ready pair. If no lightsaber body was fresh
                // at click time, complete the pin here on that first positively
                // paired compatible body. TrackRecentPlaybackContext ran before
                // this resolver, so this cannot select the weapon gob, a head,
                // or a blade/pistol companion.
                if (!activeSaberFormBodyGob
                        && IsCompatiblePlayerBodyModel(localModelName)) {
                    const DWORD now = GetTickCount();
                    for (const RecentCompatibleBodyContext& body : recentBodies) {
                        if (body.gob == gob
                                && body.profile == RecentWeaponProfile::Lightsaber
                                && now - body.tick <= RecentRunWindowMilliseconds) {
                            activeSaberFormBodyGob = gob;
                            lazilyPinnedSaberFormBody = true;
                            break;
                        }
                    }
                }
                activeSaberFormStanceTarget = gob == activeSaberFormBodyGob;
            }
            break;
        }
        scopedSaberFormBodyGob = activeSaberFormBodyGob;
    }
    if (lazilyPinnedSaberFormBody) {
        debugLog(
            "[CustomAnimationCore] SABER_FORM_BODY_PIN_LATE form=%u body=%p animation=%s local_model=%s\n",
            static_cast<unsigned int>(activeSaberFormSpellId),
            scopedSaberFormBodyGob,
            safeName ? safeName : "<null>",
            localModelName ? localModelName : "<null>"
        );
    }
    if (registeredSaberFormStanceDestination && !activeSaberFormStanceTarget) {
        RecordPlayAnimationResolution(safeName, safeName);
        debugLog(
            "[CustomAnimationCore] Gob::PlayAnimation REGISTER_STANCE_SCOPED_KEEP #%ld gob=%p name=%s requested=%s active_body=%p local_model=%s\n",
            registerLog,
            gob,
            safeName ? safeName : "<null>",
            overrideName,
            scopedSaberFormBodyGob,
            localModelName ? localModelName : "<null>"
        );
        return rawName;
    }

    void* addInModel = SafeReadGobAddInModel(gob);
    void* localAnimation = FindAnimationInModelChain(localModel, overrideName);
    void* addInAnimation = localAnimation ? nullptr : FindAnimationInModelChain(addInModel, overrideName);
    void* resolvedAnimation = localAnimation ? localAnimation : addInAnimation;
    const char* addInModelName = SafeReadAnimationName(addInModel);
    if (!resolvedAnimation) {
        RecordPlayAnimationResolution(safeName, safeName);
        debugLog(
            "[CustomAnimationCore] Gob::PlayAnimation REGISTER_UNAVAILABLE #%ld gob=%p original=%s requested=%s local_model=%s addin_model=%s; keeping original\n",
            registerLog,
            gob,
            safeName ? safeName : "<null>",
            overrideName,
            localModelName ? localModelName : "<null>",
            addInModelName ? addInModelName : "<null>"
        );
        return rawName;
    }

    debugLog(
        "[CustomAnimationCore] Gob::PlayAnimation REGISTER_MAPPED #%ld gob=%p original=%s resolved=%s source=%s animation=%p local_model=%s addin_model=%s\n",
        registerLog,
        gob,
        safeName ? safeName : "<null>",
        overrideName,
        localAnimation ? "local" : "addin",
        resolvedAnimation,
        localModelName ? localModelName : "<null>",
        addInModelName ? addInModelName : "<null>"
    );
    RecordPlayAnimationResolution(safeName, overrideName);
    return overrideName;
}

extern "C" void __cdecl OverridePlayAnimationRequest(void* gob, const char** animNameSlot) {
    const char* rawName = nullptr;
    float playbackRate = 0.0f;
    uint32_t flags = 0;
    float startTime = 0.0f;
    uintptr_t caller = 0;
    __try {
        rawName = animNameSlot ? *animNameSlot : nullptr;
        if (animNameSlot) {
            caller = reinterpret_cast<uintptr_t>(*(animNameSlot - 1));
            playbackRate =
                *reinterpret_cast<const float*>(animNameSlot + 1);
            flags = *reinterpret_cast<const uint32_t*>(animNameSlot + 2);
            startTime = *reinterpret_cast<const float*>(animNameSlot + 3);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        rawName = nullptr;
        playbackRate = 0.0f;
        flags = 0;
        startTime = 0.0f;
        caller = 0;
    }

    const char* safeRawName = SafeReadCString(rawName);
    void* localModel = SafeReadGobLocalModel(gob);
    const char* localModelName = SafeReadAnimationName(localModel);
    TrackRecentPlaybackContext(gob, safeRawName, localModelName);
    // Runs on the game thread on every PlayAnimation call (the player body plus
    // every animating NPC), so a pending standing flourish is injected onto the
    // stored player gob within a frame even while the player stands still.
    ServicePendingBodyFullPlay();
    // A timed set first claims or cancels the current gob's full-body state.
    // Servicing comes afterward so a stop/walk/combat request cannot race one
    // final scheduled dance switch. Other dancers are still serviced by this
    // same game-thread animation traffic.
    bool cancelledForFullBodyExit = false;
    bool resumeTimedPhase = false;
    float timedPhaseSeconds = 0.0f;
    const char* timedResolvedName = ResolveTimedPlayAnimationRequest(
        gob,
        safeRawName,
        flags,
        &cancelledForFullBodyExit,
        &resumeTimedPhase,
        &timedPhaseSeconds
    );
    if (timedResolvedName && resumeTimedPhase && animNameSlot) {
        __try {
            float* startTimeSlot =
                reinterpret_cast<float*>(animNameSlot + 3);
            *startTimeSlot = timedPhaseSeconds;
            startTime = timedPhaseSeconds;
            debugLog(
                "[CustomAnimationCore] TIMED_ANIMATION_RESUME gob=%p source=%s selected=%s phase=%.3f\n",
                gob,
                safeRawName ? safeRawName : "<null>",
                timedResolvedName,
                timedPhaseSeconds
            );
        }
        __except (EXCEPTION_EXECUTE_HANDLER) {
            debugLog(
                "[CustomAnimationCore] TIMED_ANIMATION_RESUME_ERROR gob=%p source=%s\n",
                gob,
                safeRawName ? safeRawName : "<null>"
            );
        }
    }
    // Do not rewrite the third argument when a timed set starts, resumes, or
    // exits. Ghidra-confirmed Gob::Animate advances AnimRun time by
    // deltaSeconds * playbackRate; treating it as a blend duration freezes or
    // slows every full-body animation. Crossfade duration lives in the MDL
    // animation's transition-time field.
    (void)cancelledForFullBodyExit;
    ServiceTimedPlayAnimationSets();
    // Capture full parameters for the melee AND single-pistol flourish/ready
    // family so a combat-mode capture reveals exactly which request (if any) the
    // engine issues on the player body when X is pressed with a pistol drawn.
    const bool probeParameters = safeRawName
        && (_stricmp(safeRawName, "g2w1") == 0
            || _stricmp(safeRawName, "g2r1") == 0
            || _stricmp(safeRawName, "g1w1") == 0
            || _stricmp(safeRawName, "g1r1") == 0
            || HasPrefixInsensitive(safeRawName, "g1w")
            || HasPrefixInsensitive(safeRawName, "g1r"));
    if (probeParameters) {
        debugLog(
            "[CustomAnimationCore] Gob::PlayAnimation PARAMETERS gob=%p caller=%p name=%s rate=%.6f flags=0x%08X start=%.6f local_model=%s\n",
            gob,
            reinterpret_cast<void*>(caller),
            safeRawName,
            playbackRate,
            static_cast<unsigned int>(flags),
            startTime,
            localModelName ? localModelName : "<null>"
        );
    }

    const char* resolvedName = timedResolvedName
        ? timedResolvedName
        : ResolvePlayAnimationNameRegisterOverride(rawName, gob);
    if (timedResolvedName) {
        RecordPlayAnimationResolution(safeRawName, timedResolvedName);
    }
    if (!animNameSlot || !resolvedName || resolvedName == rawName) {
        return;
    }

    __try {
        *animNameSlot = resolvedName;
        debugLog(
            "[CustomAnimationCore] Gob::PlayAnimation STACK_MAPPED gob=%p slot=%p original=%s resolved=%s\n",
            gob,
            animNameSlot,
            rawName ? rawName : "<null>",
            resolvedName
        );
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        debugLog(
            "[CustomAnimationCore] Gob::PlayAnimation STACK_MAP_FAILED gob=%p slot=%p\n",
            gob,
            animNameSlot
        );
    }
}

extern "C" __declspec(naked) void __cdecl OverridePlayAnimationNameRegister() {
    __asm {
        push dword ptr [esp + 8]
        push dword ptr [esp + 8]
        call ResolvePlayAnimationNameRegisterOverride
        add esp, 8

        // KPM's wrapper keeps the saved game registers behind EBX. EBX is the
        // live animation-name register at this hook site, so patch the saved
        // EBX slot before restoring CPU state.
        mov dword ptr [ebx + 20], eax
        mov edx, ebx
        mov esp, edx
        popfd
        popad

        push ebx
        push 0x0073ee04
        mov eax, 0x00485bfc
        jmp eax
    }
}

extern "C" void __cdecl LogAnimationExistsRequest(void* animBase, uint32_t* animationIdSlot) {
    static LONG requestLogCount = 0;
    const LONG requestLog = InterlockedIncrement(&requestLogCount);

    uint16_t requestedId = InvalidAnimationId;
    __try {
        requestedId = animationIdSlot ? static_cast<uint16_t>(*animationIdSlot & 0xffff) : InvalidAnimationId;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        requestedId = InvalidAnimationId;
    }

    uint16_t resolvedId = requestedId;
    const char* registeredName = ResolveRegisteredNameForId(requestedId, &resolvedId);
    if (ShouldLogInterestingSequence(requestLog, registeredName)) {
        if (registeredName && resolvedId != requestedId) {
            debugLog(
                "[CustomAnimationCore] AnimationExists ENTRY #%ld animBase=%p id=%u mapped=%u name=%s\n",
                requestLog,
                animBase,
                requestedId,
                resolvedId,
                registeredName
            );
        }
        else {
            debugLog(
                "[CustomAnimationCore] AnimationExists ENTRY #%ld animBase=%p id=%u name=%s\n",
                requestLog,
                animBase,
                requestedId,
                registeredName ? registeredName : "<vanilla-or-unresolved>"
            );
        }
    }
}

extern "C" void __cdecl LogAnimationExistsLookup(void* target, const char* animName) {
    static LONG lookupLogCount = 0;
    const LONG lookupLog = InterlockedIncrement(&lookupLogCount);
    const char* safeName = SafeReadCString(animName);
    const bool shouldLog = ShouldLogInterestingSequence(lookupLog, safeName);

    if (shouldLog && IsInterestingAnimationName(safeName)) {
        void* localModel = SafeReadGobLocalModel(target);
        void* addInModel = SafeReadGobAddInModel(target);
        void* localAnimation = FindAnimationInModelChain(localModel, safeName);
        void* addInAnimation = localAnimation ? nullptr : FindAnimationInModelChain(addInModel, safeName);
        const char* availability = localAnimation ? "local" : (addInAnimation ? "addin" : "missing");
        const char* localModelName = SafeReadAnimationName(localModel);
        const char* addInModelName = SafeReadAnimationName(addInModel);

        debugLog(
            "[CustomAnimationCore] AnimationExists LOOKUP #%ld target=%p name=%s availability=%s animation=%p local_model=%s addin_model=%s\n",
            lookupLog,
            target,
            safeName ? safeName : "<null>",
            availability,
            localAnimation ? localAnimation : addInAnimation,
            localModelName ? localModelName : "<null>",
            addInModelName ? addInModelName : "<null>"
        );
    }
    else if (shouldLog) {
        debugLog(
            "[CustomAnimationCore] AnimationExists LOOKUP #%ld target=%p name=%s availability=not_inspected\n",
            lookupLog,
            target,
            safeName ? safeName : "<null>"
        );
    }

    lastAnimationExistsProbe.sequence = lookupLog;
    lastAnimationExistsProbe.target = target;
    CopyProbeName(lastAnimationExistsProbe.name, safeName);
}

void LogAnimationExistsResult(const char* resultText, int resultValue) {
    if (lastAnimationExistsProbe.sequence <= 0 && resultValue == 0) {
        return;
    }

    if (lastAnimationExistsProbe.sequence <= 200 || IsInterestingAnimationName(lastAnimationExistsProbe.name)) {
        debugLog(
            "[CustomAnimationCore] AnimationExists RESULT #%ld target=%p name=%s result=%s\n",
            lastAnimationExistsProbe.sequence,
            lastAnimationExistsProbe.target,
            lastAnimationExistsProbe.name[0] ? lastAnimationExistsProbe.name : "<unknown>",
            resultText
        );
    }
}

extern "C" void __cdecl LogAnimationExistsResultTrue() {
    LogAnimationExistsResult("TRUE", 1);
}

extern "C" void __cdecl LogAnimationExistsResultFalse() {
    LogAnimationExistsResult("FALSE", 0);
}

extern "C" void __cdecl LogAnimRunConstruct(void* animRun, uint32_t* animationSlot) {
    static LONG constructLogCount = 0;
    const LONG constructLog = InterlockedIncrement(&constructLogCount);

    void* animation = nullptr;
    __try {
        animation = animationSlot ? reinterpret_cast<void*>(*animationSlot) : nullptr;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        animation = nullptr;
    }

    const char* animName = SafeReadAnimationName(animation);
    const float duration = SafeReadFloat(animation, 0x50);

    if (constructLog <= 200 || IsInterestingAnimationName(animName)) {
        debugLog(
            "[CustomAnimationCore] AnimRun CREATE #%ld run=%p animation=%p name=%s duration=%.3f\n",
            constructLog,
            animRun,
            animation,
            animName ? animName : "<unknown>",
            duration
        );
    }
}

bool ShouldLogFindAnimationProbe(LONG sequence, const char* animName) {
    return sequence <= 500
        || IsInterestingAnimationName(animName)
        || CustomAnimationRegistry::Instance().LookupPlayAnimationNameOverride(animName) != nullptr;
}

extern "C" void __cdecl LogFindAnimationSearch(void* model, const char* animName) {
    static LONG searchLogCount = 0;
    const LONG searchLog = InterlockedIncrement(&searchLogCount);
    const char* safeName = SafeReadCString(animName);
    if (!ShouldLogFindAnimationProbe(searchLog, safeName)) {
        return;
    }

    const char* modelName = SafeReadAnimationName(model);
    const int32_t localAnimCount = SafeReadInt32(model, 0x5c);
    void* localAnimArray = SafeReadPointer(model, 0x58);
    void* superModel = SafeReadPointer(model, 0x64);

    debugLog(
        "[CustomAnimationCore] FindAnimation SEARCH #%ld model=%p model_name=%s name=%s local_count=%d local_array=%p super=%p\n",
        searchLog,
        model,
        modelName ? modelName : "<unknown>",
        safeName ? safeName : "<null>",
        localAnimCount,
        localAnimArray,
        superModel
    );
}

void LogGobFindAnimationResult(
    const char* context,
    void* gob,
    const char* animName,
    void* result,
    size_t modelOffset
) {
    static LONG resultLogCount = 0;
    const LONG resultLog = InterlockedIncrement(&resultLogCount);
    const char* safeName = SafeReadCString(animName);
    if (!ShouldLogFindAnimationProbe(resultLog, safeName)) {
        return;
    }

    void* model = SafeReadPointer(gob, modelOffset);
    const char* modelName = SafeReadAnimationName(model);
    const char* resultName = SafeReadAnimationName(result);
    const float resultDuration = SafeReadFloat(result, 0x50);

    debugLog(
        "[CustomAnimationCore] FindAnimation %s RESULT #%ld gob=%p model=%p model_name=%s query=%s result=%p result_name=%s duration=%.3f\n",
        context,
        resultLog,
        gob,
        model,
        modelName ? modelName : "<unknown>",
        safeName ? safeName : "<null>",
        result,
        resultName ? resultName : "<null>",
        resultDuration
    );
}

extern "C" void __cdecl LogGobFindAnimationAddInResult(void* gob, const char* animName, void* result) {
    LogGobFindAnimationResult("ADDIN", gob, animName, result, GetGobModelOffsets().addInModel);
}

extern "C" void __cdecl LogGobFindAnimationLocalResult(void* gob, const char* animName, void* result) {
    LogGobFindAnimationResult("LOCAL", gob, animName, result, GetGobModelOffsets().localModel);
}

void LogAnimationPlayCall(const char* context, void* target, const char* animName) {
    static LONG playCallLogCount = 0;
    const LONG requestLog = InterlockedIncrement(&playCallLogCount);

    if (requestLog > 200 && !IsInterestingAnimationName(animName)) {
        return;
    }

    __try {
        debugLog(
            "[CustomAnimationCore] %s PlayAnimation call #%ld target=%p name=%s\n",
            context,
            requestLog,
            target,
            animName ? animName : "<null>"
        );
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        debugLog(
            "[CustomAnimationCore] %s PlayAnimation call #%ld target=%p name=<invalid:%p>\n",
            context,
            requestLog,
            target,
            animName
        );
    }
}

extern "C" void __cdecl LogBaseAnimationPlayCall(void* target, const char* animName) {
    LogAnimationPlayCall("Base", target, animName);
}

extern "C" void __cdecl LogTWPrimaryAnimationPlayCall(void* target, const char* animName) {
    LogAnimationPlayCall("TWPrimary", target, animName);
}

extern "C" void __cdecl LogTWSecondaryAnimationPlayCall(void* target, const char* animName) {
    LogAnimationPlayCall("TWSecondary", target, animName);
}

extern "C" __declspec(naked) void __cdecl OverrideMeleeDefaultAnimationId() {
    __asm {
        push dword ptr [esp + 12]
        push dword ptr [esp + 8]
        push dword ptr [esp + 4]
        call ResolveMeleeAnimationOverride
        add esp, 12

        // KPM's wrapper saved the original game ESI at [EBX+8]. Patch that
        // saved value, restore the wrapper state, then run the original game
        // epilogue ourselves. Returning to the wrapper would make it replay a
        // RET from wrapper memory, not from UpdateMeleeAttackData's frame.
        mov dword ptr [ebx + 8], eax
        mov edx, ebx
        mov esp, edx
        popfd
        popad

        pop edi
        mov eax, esi
        pop esi
        pop ebx
        ret 0x10
    }
}

extern "C" __declspec(naked) void __cdecl OverrideRangedDefaultAnimationId() {
    __asm {
        push dword ptr [esp + 12]
        push dword ptr [esp + 8]
        push dword ptr [esp + 4]
        call ResolveRangedAnimationOverride
        add esp, 12

        // See OverrideMeleeDefaultAnimationId for why this hook restores state
        // and emulates the original epilogue instead of returning to the wrapper.
        mov dword ptr [ebx + 8], eax
        mov edx, ebx
        mov esp, edx
        popfd
        popad

        mov eax, esi
        pop esi
        ret 0x08
    }
}

extern "C" __declspec(naked) void __cdecl OverrideAnimationNameLookup() {
    __asm {
        // Check the registry before honoring the vanilla animations.2da result.
        // This lets a smoke test keep a vanilla row's timing/metadata while
        // swapping only the model animation name that row resolves to.
        mov ecx, dword ptr [ebx + 16]
        lea ecx, [ecx + 0x18]
        push ecx
        push edi
        call ResolveCustomAnimationNameFromId
        add esp, 8
        test eax, eax
        jnz CustomAnimationNameSuccess

        mov eax, dword ptr [ebx + 32]
        test eax, eax
        jnz CustomAnimationNameSuccess

    CustomAnimationNameFailure:
        mov edx, ebx
        mov esp, edx
        popfd
        popad
        push 0x0073d71c
        mov eax, 0x0069e699
        jmp eax

    CustomAnimationNameSuccess:
        mov edx, ebx
        mov esp, edx
        popfd
        popad
        mov eax, 0x0069e6a2
        jmp eax
    }
}

extern "C" uint16_t __cdecl RegisterAnimation(const char* name) {
    const uint16_t id = CustomAnimationRegistry::Instance().RegisterAnimation(name);
    debugLog("[CustomAnimationCore] RegisterAnimation(%s) -> %u\n", name ? name : "<null>", id);
    return id;
}

extern "C" bool __cdecl RegisterAnimationWithId(const char* name, uint16_t id) {
    const bool success = CustomAnimationRegistry::Instance().RegisterAnimationWithId(name, id);
    debugLog("[CustomAnimationCore] RegisterAnimationWithId(%s, %u) -> %i\n", name ? name : "<null>", id, success);
    return success;
}

extern "C" bool __cdecl MapWeaponAction(uint8_t weaponType, uint8_t actionKind, const char* animName) {
    const bool success = CustomAnimationRegistry::Instance().MapWeaponAction(weaponType, actionKind, animName);
    debugLog(
        "[CustomAnimationCore] MapWeaponAction(weapon=%u, action=%u, anim=%s) -> %i\n",
        weaponType,
        actionKind,
        animName ? animName : "<null>",
        success
    );
    return success;
}

extern "C" bool __cdecl MapResolverAnimation(
    uint8_t resolverFamily,
    uint8_t key1,
    uint8_t key2,
    const char* animName
) {
    const bool success = CustomAnimationRegistry::Instance().MapResolverAnimation(
        resolverFamily,
        key1,
        key2,
        animName
    );
    debugLog(
        "[CustomAnimationCore] MapResolverAnimation(family=%u, key1=%u, key2=%u, anim=%s) -> %i\n",
        resolverFamily,
        key1,
        key2,
        animName ? animName : "<null>",
        success
    );
    return success;
}

extern "C" bool __cdecl MapAnimationIdOverride(uint16_t fromId, uint16_t toId) {
    const bool success = CustomAnimationRegistry::Instance().MapAnimationIdOverride(fromId, toId);
    debugLog("[CustomAnimationCore] MapAnimationIdOverride(%u -> %u) -> %i\n", fromId, toId, success);
    return success;
}

extern "C" bool __cdecl MapPlayAnimationNameOverride(const char* fromName, const char* toName) {
    const bool success = CustomAnimationRegistry::Instance().MapPlayAnimationNameOverride(fromName, toName);
    debugLog(
        "[CustomAnimationCore] MapPlayAnimationNameOverride(%s -> %s) -> %i\n",
        fromName ? fromName : "<null>",
        toName ? toName : "<null>",
        success
    );
    return success;
}

extern "C" bool __cdecl MapPlayAnimationNameRandomOverride(
    const char* fromName,
    const char* toName,
    uint32_t numerator,
    uint32_t denominator
) {
    const bool success = CustomAnimationRegistry::Instance()
        .MapPlayAnimationNameRandomOverride(fromName, toName, numerator, denominator);
    debugLog(
        "[CustomAnimationCore] MapPlayAnimationNameRandomOverride(%s -> %s, %u/%u) -> %i\n",
        fromName ? fromName : "<null>",
        toName ? toName : "<null>",
        static_cast<unsigned int>(numerator),
        static_cast<unsigned int>(denominator),
        success
    );
    return success;
}

extern "C" bool __cdecl MapPlayAnimationNameRandomChoice(
    const char* fromName,
    const char* primaryName,
    const char* alternateName,
    uint32_t alternateNumerator,
    uint32_t denominator
) {
    const bool success = CustomAnimationRegistry::Instance()
        .MapPlayAnimationNameRandomChoice(
            fromName,
            primaryName,
            alternateName,
            alternateNumerator,
            denominator
        );
    debugLog(
        "[CustomAnimationCore] MapPlayAnimationNameRandomChoice(%s -> %s/%s, alternate=%u/%u) -> %i\n",
        fromName ? fromName : "<null>",
        primaryName ? primaryName : "<null>",
        alternateName ? alternateName : "<null>",
        static_cast<unsigned int>(alternateNumerator),
        static_cast<unsigned int>(denominator),
        success
    );
    return success;
}

bool ValidateTimedAnimationNames(
    const char* sourceName,
    const char* const* animationNames,
    uint32_t animationCount,
    const char** validatedNames
) {
    __try {
        for (uint32_t index = 0; index < animationCount; ++index) {
            validatedNames[index] = SafeReadCString(animationNames[index]);
            if (!validatedNames[index] || !*validatedNames[index]
                    || (sourceName
                        && _stricmp(
                            validatedNames[index],
                            sourceName
                        ) == 0)) {
                return false;
            }
            for (uint32_t previous = 0; previous < index; ++previous) {
                if (_stricmp(
                        validatedNames[index],
                        validatedNames[previous]
                    ) == 0) {
                    return false;
                }
            }
        }
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

extern "C" bool __cdecl ConfigureTimedPlayAnimationSet(
    const char* sourceName,
    const char* const* animationNames,
    uint32_t animationCount,
    uint32_t minimumIntervalMilliseconds,
    uint32_t maximumIntervalMilliseconds,
    float playbackRate
) {
    sourceName = SafeReadCString(sourceName);
    if (!sourceName || !*sourceName || !animationNames
            || animationCount < 1
            || animationCount > TimedAnimationChoiceCapacity
            || minimumIntervalMilliseconds < 500
            || maximumIntervalMilliseconds < minimumIntervalMilliseconds
            || maximumIntervalMilliseconds > 10 * 60 * 1000
            || playbackRate <= 0.0f
            || playbackRate > 5.0f) {
        debugLog(
            "[CustomAnimationCore] ConfigureTimedPlayAnimationSet rejected source=%s count=%u interval=%u-%u rate=%.3f\n",
            sourceName ? sourceName : "<null>",
            static_cast<unsigned int>(animationCount),
            static_cast<unsigned int>(minimumIntervalMilliseconds),
            static_cast<unsigned int>(maximumIntervalMilliseconds),
            playbackRate
        );
        return false;
    }

    const char* validatedNames[TimedAnimationChoiceCapacity] = {};
    if (!ValidateTimedAnimationNames(
            sourceName,
            animationNames,
            animationCount,
            validatedNames
        )) {
        return false;
    }

    uint32_t configuredIndex = InvalidTimedAnimationChoice;
    {
        std::lock_guard<std::mutex> lock(recentPlaybackMutex);
        for (uint32_t index = 0; index < TimedAnimationSetCapacity; ++index) {
            if (timedAnimationSets[index].used
                    && _stricmp(
                        timedAnimationSets[index].sourceName,
                        sourceName
                    ) == 0) {
                configuredIndex = index;
                break;
            }
            if (configuredIndex == InvalidTimedAnimationChoice
                    && !timedAnimationSets[index].used) {
                configuredIndex = index;
            }
        }
        if (configuredIndex == InvalidTimedAnimationChoice) {
            return false;
        }

        for (TimedPlayAnimationState& state : timedAnimationStates) {
            if (state.used && state.setIndex == configuredIndex) {
                state = TimedPlayAnimationState{};
            }
        }
        TimedPlayAnimationSet& set =
            timedAnimationSets[configuredIndex];
        set = TimedPlayAnimationSet{};
        set.used = true;
        CopyProbeName(set.sourceName, sourceName);
        set.choiceCount = animationCount;
        set.minimumIntervalMilliseconds =
            minimumIntervalMilliseconds;
        set.maximumIntervalMilliseconds =
            maximumIntervalMilliseconds;
        set.playbackRate = playbackRate;
        for (uint32_t index = 0; index < animationCount; ++index) {
            CopyProbeName(set.choices[index], validatedNames[index]);
        }
        InterlockedExchange(&timedAnimationSetsConfigured, 1);
    }

    debugLog(
        "[CustomAnimationCore] ConfigureTimedPlayAnimationSet source=%s choices=%u interval=%u-%u rate=%.3f set=%u\n",
        sourceName,
        static_cast<unsigned int>(animationCount),
        static_cast<unsigned int>(minimumIntervalMilliseconds),
        static_cast<unsigned int>(maximumIntervalMilliseconds),
        playbackRate,
        static_cast<unsigned int>(configuredIndex)
    );
    return true;
}

extern "C" bool __cdecl ConfigureTimedPlayAnimationSetAligned(
    const char* sourceName,
    const char* const* animationNames,
    uint32_t animationCount,
    uint32_t cycleMilliseconds,
    uint32_t minimumCycles,
    uint32_t maximumCycles,
    float playbackRate
) {
    if (cycleMilliseconds < 500
            || minimumCycles < 1
            || maximumCycles < minimumCycles) {
        return false;
    }
    const uint64_t minimumInterval =
        static_cast<uint64_t>(cycleMilliseconds) * minimumCycles;
    const uint64_t maximumInterval =
        static_cast<uint64_t>(cycleMilliseconds) * maximumCycles;
    if (maximumInterval > 10ull * 60ull * 1000ull) {
        return false;
    }
    if (!ConfigureTimedPlayAnimationSet(
            sourceName,
            animationNames,
            animationCount,
            static_cast<uint32_t>(minimumInterval),
            static_cast<uint32_t>(maximumInterval),
            playbackRate
        )) {
        return false;
    }

    const char* safeSourceName = SafeReadCString(sourceName);
    if (!safeSourceName) {
        return false;
    }
    std::lock_guard<std::mutex> lock(recentPlaybackMutex);
    for (TimedPlayAnimationSet& set : timedAnimationSets) {
        if (set.used
                && _stricmp(set.sourceName, safeSourceName) == 0) {
            set.intervalStepMilliseconds = cycleMilliseconds;
            debugLog(
                "[CustomAnimationCore] ConfigureTimedPlayAnimationSetAligned source=%s cycle_ms=%u cycles=%u-%u\n",
                safeSourceName,
                static_cast<unsigned int>(cycleMilliseconds),
                static_cast<unsigned int>(minimumCycles),
                static_cast<unsigned int>(maximumCycles)
            );
            return true;
        }
    }
    return false;
}

extern "C" bool __cdecl SynchronizeTimedPlayAnimationSets(
    const char* const* sourceNames,
    uint32_t sourceCount,
    uint32_t synchronizationGroupId
) {
    if (!sourceNames
            || sourceCount < 2
            || sourceCount > TimedAnimationSetCapacity
            || synchronizationGroupId == 0) {
        return false;
    }

    const char* validatedSources[TimedAnimationSetCapacity] = {};
    if (!ValidateTimedAnimationNames(
            nullptr,
            sourceNames,
            sourceCount,
            validatedSources
        )) {
        return false;
    }

    std::lock_guard<std::mutex> lock(recentPlaybackMutex);
    uint32_t setIndices[TimedAnimationSetCapacity] = {};
    for (uint32_t index = 0; index < sourceCount; ++index) {
        setIndices[index] =
            FindTimedAnimationSetIndex(validatedSources[index]);
        if (setIndices[index] == InvalidTimedAnimationChoice) {
            return false;
        }
    }

    const TimedPlayAnimationSet& canonical =
        timedAnimationSets[setIndices[0]];
    for (uint32_t index = 1; index < sourceCount; ++index) {
        const TimedPlayAnimationSet& candidate =
            timedAnimationSets[setIndices[index]];
        if (candidate.choiceCount != canonical.choiceCount
                || candidate.minimumIntervalMilliseconds
                    != canonical.minimumIntervalMilliseconds
                || candidate.maximumIntervalMilliseconds
                    != canonical.maximumIntervalMilliseconds
                || candidate.intervalStepMilliseconds
                    != canonical.intervalStepMilliseconds
                || candidate.playbackRate != canonical.playbackRate) {
            return false;
        }
        for (uint32_t choice = 0;
                choice < canonical.choiceCount;
                ++choice) {
            if (_stricmp(
                    candidate.choices[choice],
                    canonical.choices[choice]
                ) != 0) {
                return false;
            }
        }
    }

    TimedAnimationSyncGroupState* group = nullptr;
    for (TimedAnimationSyncGroupState& candidate :
            timedAnimationSyncGroups) {
        if (candidate.used
                && candidate.groupId == synchronizationGroupId) {
            group = &candidate;
            break;
        }
        if (!group && !candidate.used) {
            group = &candidate;
        }
    }
    if (!group) {
        return false;
    }

    for (TimedPlayAnimationState& state : timedAnimationStates) {
        bool referencesConfiguredSet = false;
        for (uint32_t index = 0; index < sourceCount; ++index) {
            if (state.setIndex == setIndices[index]) {
                referencesConfiguredSet = true;
                break;
            }
        }
        if (state.used
                && (referencesConfiguredSet
                    || TimedAnimationStateSyncGroupId(state)
                        == synchronizationGroupId)) {
            state = TimedPlayAnimationState{};
        }
    }
    for (TimedPlayAnimationSet& set : timedAnimationSets) {
        if (set.synchronizationGroupId
                == synchronizationGroupId) {
            set.synchronizationGroupId = 0;
        }
    }
    for (uint32_t index = 0; index < sourceCount; ++index) {
        timedAnimationSets[setIndices[index]]
            .synchronizationGroupId = synchronizationGroupId;
    }
    *group = TimedAnimationSyncGroupState{};
    group->used = true;
    group->groupId = synchronizationGroupId;

    debugLog(
        "[CustomAnimationCore] SynchronizeTimedPlayAnimationSets group=%u sources=%u choices=%u interval=%u-%u step=%u\n",
        static_cast<unsigned int>(synchronizationGroupId),
        static_cast<unsigned int>(sourceCount),
        static_cast<unsigned int>(canonical.choiceCount),
        static_cast<unsigned int>(
            canonical.minimumIntervalMilliseconds
        ),
        static_cast<unsigned int>(
            canonical.maximumIntervalMilliseconds
        ),
        static_cast<unsigned int>(
            canonical.intervalStepMilliseconds
        )
    );
    return true;
}

extern "C" bool __cdecl UnmapPlayAnimationNameOverride(const char* fromName) {
    const bool success = CustomAnimationRegistry::Instance().UnmapPlayAnimationNameOverride(fromName);
    debugLog(
        "[CustomAnimationCore] UnmapPlayAnimationNameOverride(%s) -> %i\n",
        fromName ? fromName : "<null>",
        success
    );
    return success;
}

extern "C" uint32_t __cdecl GetRecentCompatibleBodyWeaponProfile() {
    static RecentWeaponProfile lastReportedProfile = RecentWeaponProfile::Unknown;
    const DWORD now = GetTickCount();
    std::lock_guard<std::mutex> lock(recentPlaybackMutex);
    const RecentCompatibleBodyContext* chosen = ChooseFlourishBody(now);
    const RecentWeaponProfile profile =
        chosen ? chosen->profile : RecentWeaponProfile::Unknown;
    if (profile != lastReportedProfile) {
        lastReportedProfile = profile;
        debugLog(
            "[CustomAnimationCore] WEAPON_PROFILE_QUERY profile=%s gob=%p anim=%s\n",
            WeaponProfileName(profile),
            chosen ? chosen->gob : nullptr,
            chosen && chosen->animationName[0] ? chosen->animationName : "<none>"
        );
    }
    return static_cast<uint32_t>(profile);
}

extern "C" uint32_t __cdecl GetPlayAnimationResolutionSequence() {
    return static_cast<uint32_t>(
        InterlockedCompareExchange(&playAnimationResolutionSequence, 0, 0)
    );
}

extern "C" bool __cdecl GetPlayAnimationResolutionAfter(
    const char* originalName,
    uint32_t afterSequence,
    char* resolvedName,
    uint32_t resolvedNameCapacity,
    uint32_t maxAgeMilliseconds
) {
    if (!originalName || !*originalName || !resolvedName
            || resolvedNameCapacity == 0) {
        return false;
    }

    const DWORD now = GetTickCount();
    const RecentPlayAnimationResolution* latest = nullptr;
    std::lock_guard<std::mutex> lock(recentPlaybackMutex);
    for (const RecentPlayAnimationResolution& record : recentResolutions) {
        if (!record.sequence || !IsSequenceAfter(record.sequence, afterSequence)
                || now - record.tick > maxAgeMilliseconds
                || _stricmp(record.originalName, originalName) != 0) {
            continue;
        }
        if (!latest || IsSequenceAfter(record.sequence, latest->sequence)) {
            latest = &record;
        }
    }
    if (!latest) {
        resolvedName[0] = '\0';
        return false;
    }

    std::strncpy(resolvedName, latest->resolvedName, resolvedNameCapacity - 1);
    resolvedName[resolvedNameCapacity - 1] = '\0';
    return true;
}

bool RequestBodyOverlayInternal(
    const char* animationName,
    bool requireProfile,
    RecentWeaponProfile requiredProfile,
    bool requireActiveSaberFormBody
) {
    if (!animationName || !*animationName || !IsSupportedKotor2Version()) {
        return false;
    }

    const DWORD now = GetTickCount();
    void* gob = nullptr;
    char recentAnimation[LastAnimationNameCapacity] = {};
    {
        std::lock_guard<std::mutex> lock(recentPlaybackMutex);
        // A running flourish needs a body with a genuinely fresh 'run'. The
        // profile-scoped path keeps the animation choice and target body atomic
        // across party contention; the Soresu path is pinned to its activator.
        RecentCompatibleBodyContext* target = nullptr;
        void* requiredGob = requireActiveSaberFormBody
            ? activeSaberFormBodyGob
            : nullptr;
        for (RecentCompatibleBodyContext& body : recentBodies) {
            if (!body.gob
                    || now - body.tick > RecentRunWindowMilliseconds
                    || !IsRunAnimationName(body.animationName)
                    || (requireProfile && body.profile != requiredProfile)
                    || (requireActiveSaberFormBody && body.gob != requiredGob)) {
                continue;
            }
            const bool betterProfile = target
                && target->profile == RecentWeaponProfile::DualPistol
                && body.profile != RecentWeaponProfile::DualPistol;
            if (!target || betterProfile
                    || (body.profile == target->profile && body.tick > target->tick)) {
                target = &body;
            }
        }
        if (!target) {
            debugLog(
                "[CustomAnimationCore] BODY_OVERLAY_REJECT overlay=%s reason=no-matching-body-with-fresh-run profile=%s active_body=%p\n",
                animationName,
                requireProfile ? WeaponProfileName(requiredProfile) : "any",
                requiredGob
            );
            return false;
        }
        gob = target->gob;
        CopyProbeName(recentAnimation, target->animationName);
        pendingBodyOverlay.requested = true;
        pendingBodyOverlay.gob = gob;
        pendingBodyOverlay.tick = now;
        CopyProbeName(pendingBodyOverlay.animationName, animationName);
    }

    debugLog(
        "[CustomAnimationCore] BODY_OVERLAY_REQUEST gob=%p base=%s overlay=%s profile=%s active_only=%i\n",
        gob,
        recentAnimation,
        animationName,
        requireProfile ? WeaponProfileName(requiredProfile) : "any",
        requireActiveSaberFormBody
    );
    return true;
}

extern "C" bool __cdecl RequestRecentCompatibleBodyOverlay(const char* animationName) {
    return RequestBodyOverlayInternal(
        animationName,
        false,
        RecentWeaponProfile::Unknown,
        false
    );
}

extern "C" bool __cdecl RequestRecentCompatibleBodyOverlayForProfile(
    const char* animationName,
    uint32_t rawProfile
) {
    if (rawProfile > static_cast<uint32_t>(RecentWeaponProfile::UnsupportedRanged)) {
        return false;
    }
    return RequestBodyOverlayInternal(
        animationName,
        true,
        static_cast<RecentWeaponProfile>(rawProfile),
        false
    );
}

extern "C" bool __cdecl RequestActiveSaberFormBodyOverlay(const char* animationName) {
    return RequestBodyOverlayInternal(
        animationName,
        false,
        RecentWeaponProfile::Lightsaber,
        true
    );
}

extern "C" bool __cdecl MapSaberFormStance(
    uint32_t formSpellId,
    const char* fromName,
    const char* toName
) {
    if (!formSpellId || !fromName || !*fromName || !toName || !*toName) {
        return false;
    }
    std::lock_guard<std::mutex> lock(recentPlaybackMutex);
    SaberFormStanceMapping* slot = nullptr;
    for (SaberFormStanceMapping& candidate : saberFormStances) {
        if (candidate.used && candidate.formSpellId == formSpellId) {
            slot = &candidate;
            break;
        }
        if (!slot && !candidate.used) {
            slot = &candidate;
        }
    }
    if (!slot) {
        debugLog("[CustomAnimationCore] MapSaberFormStance table full\n");
        return false;
    }
    slot->used = true;
    slot->formSpellId = formSpellId;
    CopyProbeName(slot->fromName, fromName);
    CopyProbeName(slot->toName, toName);
    debugLog(
        "[CustomAnimationCore] MapSaberFormStance(form=%u, %s -> %s) -> 1\n",
        static_cast<unsigned int>(formSpellId),
        fromName,
        toName
    );
    return true;
}

// Detour on the engine's form-activation handler (0x0077d120, __thiscall with
// the form spell id as the first stack argument; ECX is the GUI/player manager
// this-pointer). Called once per GUI form-button click. Re-selecting the active
// form toggles the stance off, matching the button's toggle semantics.
extern "C" void __cdecl OnSaberFormActivated(uint32_t* formIdSlot) {
    if (!IsSupportedKotor2Version()) {
        return;
    }
    const uint32_t formSpellId =
        static_cast<uint32_t>(SafeReadInt32(formIdSlot, 0));
    if (!formSpellId) {
        return;
    }

    char unmapFrom[LastAnimationNameCapacity] = {};
    char mapFrom[LastAnimationNameCapacity] = {};
    char mapTo[LastAnimationNameCapacity] = {};
    uint32_t previousFormId = 0;
    void* selectedFormBodyGob = nullptr;
    {
        std::lock_guard<std::mutex> lock(recentPlaybackMutex);
        previousFormId = activeSaberFormSpellId;
        if (previousFormId) {
            for (const SaberFormStanceMapping& stance : saberFormStances) {
                if (stance.used && stance.formSpellId == previousFormId) {
                    CopyProbeName(unmapFrom, stance.fromName);
                    break;
                }
            }
        }
        if (formSpellId == previousFormId) {
            // Same form re-applied: treat as toggle off.
            activeSaberFormSpellId = 0;
            activeSaberFormBodyGob = nullptr;
        }
        else {
            activeSaberFormSpellId = formSpellId;
            // The GUI activation has no creature argument. The freshly sampled
            // lightsaber body is the controlled character whose form button was
            // clicked; pin the stance to that gob until the form is changed.
            RecentCompatibleBodyContext* formBody = ChooseFlourishBodyForProfile(
                GetTickCount(),
                RecentWeaponProfile::Lightsaber
            );
            activeSaberFormBodyGob = formBody ? formBody->gob : nullptr;
            selectedFormBodyGob = activeSaberFormBodyGob;
            for (const SaberFormStanceMapping& stance : saberFormStances) {
                if (stance.used && stance.formSpellId == formSpellId) {
                    CopyProbeName(mapFrom, stance.fromName);
                    CopyProbeName(mapTo, stance.toName);
                    break;
                }
            }
        }
    }

    if (unmapFrom[0]) {
        CustomAnimationRegistry::Instance().UnmapPlayAnimationNameOverride(unmapFrom);
    }
    if (mapFrom[0]) {
        CustomAnimationRegistry::Instance().MapPlayAnimationNameOverride(mapFrom, mapTo);
    }
    debugLog(
        "[CustomAnimationCore] SABER_FORM activated form=%u previous=%u body=%p stance=%s%s%s\n",
        static_cast<unsigned int>(formSpellId),
        static_cast<unsigned int>(previousFormId),
        selectedFormBodyGob,
        mapFrom[0] ? mapFrom : "<vanilla>",
        mapFrom[0] ? " -> " : "",
        mapFrom[0] ? mapTo : ""
    );
}

extern "C" uint32_t __cdecl GetActiveSaberFormSpellId() {
    std::lock_guard<std::mutex> lock(recentPlaybackMutex);
    return activeSaberFormSpellId;
}

bool RequestBodyFullPlayInternal(
    const char* animationName,
    bool requireProfile,
    RecentWeaponProfile requiredProfile
) {
    if (!animationName || !*animationName || !IsSupportedKotor2Version()) {
        return false;
    }

    const DWORD now = GetTickCount();
    void* gob = nullptr;
    {
        std::lock_guard<std::mutex> lock(recentPlaybackMutex);
        // A standing flourish has no locomotion base: target the best-scored
        // recent body (drawn weapon > locomotion > idle, non-dual preferred).
        // The stored gob is re-validated on the game thread before playing.
        RecentCompatibleBodyContext* chosen = requireProfile
            ? ChooseFlourishBodyForProfile(now, requiredProfile)
            : ChooseFlourishBody(now);
        if (!chosen) {
            debugLog(
                "[CustomAnimationCore] BODY_FULLPLAY_REJECT animation=%s reason=no-matching-recent-body profile=%s\n",
                animationName,
                requireProfile ? WeaponProfileName(requiredProfile) : "any"
            );
            return false;
        }
        gob = chosen->gob;
        pendingBodyFullPlay.requested = true;
        pendingBodyFullPlay.gob = gob;
        pendingBodyFullPlay.tick = now;
        CopyProbeName(pendingBodyFullPlay.animationName, animationName);
    }

    debugLog(
        "[CustomAnimationCore] BODY_FULLPLAY_REQUEST gob=%p animation=%s profile=%s\n",
        gob,
        animationName,
        requireProfile ? WeaponProfileName(requiredProfile) : "any"
    );
    return true;
}

extern "C" bool __cdecl RequestRecentCompatibleBodyFullPlay(const char* animationName) {
    return RequestBodyFullPlayInternal(
        animationName,
        false,
        RecentWeaponProfile::Unknown
    );
}

extern "C" bool __cdecl RequestRecentCompatibleBodyFullPlayForProfile(
    const char* animationName,
    uint32_t rawProfile
) {
    if (rawProfile > static_cast<uint32_t>(RecentWeaponProfile::UnsupportedRanged)) {
        return false;
    }
    return RequestBodyFullPlayInternal(
        animationName,
        true,
        static_cast<RecentWeaponProfile>(rawProfile)
    );
}

extern "C" bool __cdecl RequestActiveSaberFormBodyFullPlay(
    const char* animationName
) {
    if (!animationName || !*animationName || !IsSupportedKotor2Version()) {
        return false;
    }

    const DWORD now = GetTickCount();
    void* gob = nullptr;
    {
        std::lock_guard<std::mutex> lock(recentPlaybackMutex);
        gob = activeSaberFormBodyGob;
        if (!activeSaberFormSpellId || !gob) {
            debugLog(
                "[CustomAnimationCore] BODY_FULLPLAY_REJECT animation=%s reason=no-active-saber-form-body\n",
                animationName
            );
            return false;
        }
        pendingBodyFullPlay.requested = true;
        pendingBodyFullPlay.gob = gob;
        pendingBodyFullPlay.tick = now;
        CopyProbeName(pendingBodyFullPlay.animationName, animationName);
    }

    debugLog(
        "[CustomAnimationCore] BODY_FULLPLAY_REQUEST gob=%p animation=%s active_only=1\n",
        gob,
        animationName
    );
    return true;
}

extern "C" bool __cdecl MapPlayAnimationNameOverrideForModel(
    const char* modelName,
    const char* fromName,
    const char* toName
) {
    const bool success = CustomAnimationRegistry::Instance().MapPlayAnimationNameOverrideForModel(
        modelName,
        fromName,
        toName
    );
    debugLog(
        "[CustomAnimationCore] MapPlayAnimationNameOverrideForModel(%s:%s -> %s) -> %i\n",
        modelName ? modelName : "<null>",
        fromName ? fromName : "<null>",
        toName ? toName : "<null>",
        success
    );
    return success;
}

extern "C" const char* __cdecl LookupRegisteredAnim(uint8_t weaponType, uint8_t actionKind) {
    return CustomAnimationRegistry::Instance().LookupRegisteredAnim(weaponType, actionKind);
}

extern "C" const char* __cdecl LookupRegisteredResolverAnim(uint8_t resolverFamily, uint8_t key1, uint8_t key2) {
    return CustomAnimationRegistry::Instance().LookupRegisteredResolverAnim(resolverFamily, key1, key2);
}

extern "C" uint16_t __cdecl LookupAnimationId(const char* name) {
    return CustomAnimationRegistry::Instance().LookupAnimationId(name);
}

extern "C" const char* __cdecl LookupAnimationNameById(uint16_t id) {
    return CustomAnimationRegistry::Instance().LookupAnimationNameById(id);
}

extern "C" bool __cdecl GetRuntimeRootAnimation(
    void* runtimeRoot,
    char* outputName,
    uint32_t outputCapacity,
    uint32_t* outputSequence,
    uint32_t* outputAgeMilliseconds
) {
    if (!runtimeRoot || !outputName || outputCapacity < 2) {
        return false;
    }
    std::lock_guard<std::mutex> lock(recentPlaybackMutex);
    for (const RuntimeRootAnimation& record : runtimeRootAnimations) {
        if (record.runtimeRoot != runtimeRoot ||
            record.animationName[0] == '\0') {
            continue;
        }
        return CopyRuntimeRootAnimationResult(
            record,
            outputName,
            outputCapacity,
            outputSequence,
            outputAgeMilliseconds);
    }
    return false;
}

extern "C" bool __cdecl GetRuntimeRootModelName(
    void* runtimeRoot,
    char* outputName,
    uint32_t outputCapacity
) {
    if (!runtimeRoot || !outputName || outputCapacity < 2) {
        return false;
    }
    std::lock_guard<std::mutex> lock(recentPlaybackMutex);
    for (const RuntimeRootAnimation& record : runtimeRootAnimations) {
        if (record.runtimeRoot != runtimeRoot ||
            record.modelName[0] == '\0') {
            continue;
        }
        return CopyRuntimeRootModelNameResult(
            record,
            outputName,
            outputCapacity);
    }
    return false;
}

extern "C" bool __cdecl GetRuntimeRootAnimationClock(
    void* runtimeRoot,
    float* outputDeltaSeconds,
    uint32_t* outputSequence,
    uint32_t* outputAgeMilliseconds
) {
    if (!runtimeRoot || !outputDeltaSeconds || !outputSequence) {
        return false;
    }
    std::lock_guard<std::mutex> lock(recentPlaybackMutex);
    for (const RuntimeRootAnimationClock& record :
         runtimeRootAnimationClocks) {
        if (record.runtimeRoot != runtimeRoot) {
            continue;
        }
        return CopyRuntimeRootAnimationClockResult(
            record,
            outputDeltaSeconds,
            outputSequence,
            outputAgeMilliseconds);
    }
    return false;
}

extern "C" void __cdecl ClearCustomAnimationRegistry() {
    CustomAnimationRegistry::Instance().Clear();
    InterlockedExchange(&timedAnimationSetsConfigured, 0);
    std::lock_guard<std::mutex> lock(recentPlaybackMutex);
    for (TimedPlayAnimationSet& set : timedAnimationSets) {
        set = TimedPlayAnimationSet{};
    }
    for (TimedPlayAnimationState& state : timedAnimationStates) {
        state = TimedPlayAnimationState{};
    }
    for (TimedAnimationSyncGroupState& group :
            timedAnimationSyncGroups) {
        group = TimedAnimationSyncGroupState{};
    }
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    switch (fdwReason) {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hinstDLL);
        if (!GameVersion::Initialize()) {
            debugLog("[CustomAnimationCore] ERROR: GameVersion::Initialize() failed\n");
            return FALSE;
        }
        {
            const std::string versionSha = GameVersion::GetVersionSha();
            supportedKotor2Version =
                versionSha == Kotor2SteamAspyrSha
                || versionSha == Kotor2SteamAspyrModdedSha
                || versionSha == Kotor2SteamAspyrModdedLiveSha;
        }
        {
            const GobModelOffsets offsets = GetGobModelOffsets();
            debugLog(
                "[CustomAnimationCore] Attached (Gob models: local=0x%X addin=0x%X)\n",
                static_cast<unsigned int>(offsets.localModel),
                static_cast<unsigned int>(offsets.addInModel)
            );
        }
        break;

    case DLL_PROCESS_DETACH:
        CustomAnimationRegistry::Instance().Clear();
        InterlockedExchange(&timedAnimationSetsConfigured, 0);
        for (TimedPlayAnimationSet& set : timedAnimationSets) {
            set = TimedPlayAnimationSet{};
        }
        for (TimedPlayAnimationState& state : timedAnimationStates) {
            state = TimedPlayAnimationState{};
        }
        for (TimedAnimationSyncGroupState& group :
                timedAnimationSyncGroups) {
            group = TimedAnimationSyncGroupState{};
        }
        supportedKotor2Version = false;
        GameVersion::Reset();
        break;
    }
    return TRUE;
}

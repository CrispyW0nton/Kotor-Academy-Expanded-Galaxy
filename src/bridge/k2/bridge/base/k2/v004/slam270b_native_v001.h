#pragma once
#include "droid_native_DROID01_v001.h"
#include "slam270b_policy_v001.h"
#include "slamrig242_profiles_v002.h"
#include "slam270b_foot_v001.h"
#include "slam294_receiver_native_v001.h"

namespace kja_slam270b {
static_assert(moduleScopeVerified && !usesHorizontalHkDraft, "approved SLAMRIG242 profile required");
inline Lease lease;
inline float headroom = -1.f;
inline std::uint32_t clearanceStamp = 0;

inline const Rig* profile(const char* model, bool k1) {
    if (k1) {
        for (const auto& rig : k1Providers)
            if (!_stricmp(model, rig.model)) return &rig;
    } else {
        for (const auto& rig : k2Providers)
            if (!_stricmp(model, rig.model)) return &rig;
    }
    return nullptr;
}

// Action owns the horizontal phases. Classic uses the original continuous profile.
inline const Rig* actionProfile(const char* name, bool k1) {
    const auto* rig = profile(name, k1);
    if (!rig || k1 || std::strcmp(rig->model, "p_hk47")) return rig;
    static const Rig horizontal = [rig] {
        Rig fitted = *rig;
        constexpr float required[] = {6.10385f, 4.21718f, 3.10253f, 1.84901f};
        for (unsigned i = 0; i < 4; ++i)
            fitted.variants[i].headroom = std::max(fitted.variants[i].headroom, required[i]);
        return fitted;
    }();
    return &horizontal;
}

namespace native {
using kja_droid_native::at;
constexpr unsigned flags = 0x4b;
constexpr uintptr_t playAddress = 0x004e3270;

inline bool body(uintptr_t gob, uintptr_t& model, char (&name)[33], float& scale) {
    __try {
        model = gob ? at<uintptr_t>(gob, 0x84) : 0;
        if (!model || at<uintptr_t>(at<uintptr_t>(gob), 0x18) != KJA_DROID01_ADDRESS(playAddress)) return false;
        std::memcpy(name, reinterpret_cast<const void*>(model + 8), 32);
        name[32] = 0;
        scale = at<float>(gob, 0x1e0);
        return name[0] && std::isfinite(scale) && scale > 0.f;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline uintptr_t find(uintptr_t gob, uintptr_t model, const Clip& requested) {
    if (!valid(requested)) return 0;
    __try {
        if (!gob || !model || at<uintptr_t>(gob, 0x84) != model) return 0;
        using Find = uintptr_t(__cdecl*)(uintptr_t, const char*);
        const auto lookup = reinterpret_cast<Find>(KJA_DROID01_ADDRESS(0x004dcf50));
        const auto animationModel = at<uintptr_t>(gob, 0x90);
        auto clip = animationModel ? lookup(animationModel, requested.name) : 0;
        if (!clip) clip = lookup(model, requested.name);
        if (!clip || _stricmp(reinterpret_cast<const char*>(clip + 8), requested.name)) return 0;
        if (animationModel && animationModel != model && lookup(model, requested.name) != clip) return 0;
        const float length = at<float>(clip, 0x50);
        return std::isfinite(length) && std::fabs(length - requested.seconds) <= .002f ? clip : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

struct Run {
    uintptr_t model = 0, node = 0, clip = 0;
    kja_droid_native::Clip tag{};

    uintptr_t current(uintptr_t gob) const {
        if (!node || at<uintptr_t>(gob, 0x84) != model) return 0;
        const auto found = kja_droid_native::owned_run(gob, tag);
        return found == node && at<uintptr_t>(found) == clip ? found : 0;
    }

    void stop(uintptr_t gob) {
        __try {
            if (gob && current(gob)) kja_droid_native::stop_raw(gob, tag);
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
        *this = {};
    }

    bool seek(uintptr_t gob, float time, float length) const {
        __try {
            const auto found = current(gob);
            if (!found || !std::isfinite(time) || time < 0.f || time > length) return false;
            // Gob's ordinary animation evaluation reads this cursor. A zero rate keeps the run resident.
            at<float>(found, 0x10) = std::min(time, std::nextafter(length, 0.f));
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }

    bool start(uintptr_t gob, uintptr_t bodyModel, uintptr_t exact, const Pose& pose, float rate) {
        __try {
            if (node || !exact || !gob || at<uintptr_t>(gob, 0x84) != bodyModel ||
                at<uintptr_t>(at<uintptr_t>(gob), 0x18) != KJA_DROID01_ADDRESS(playAddress))
                return false;
            std::strncpy(tag.name, pose.clip.name, 32);
            std::memcpy(tag.model, reinterpret_cast<const void*>(bodyModel + 8), 32);
            tag.active = true;
            if (kja_droid_native::owned_run(gob, tag)) {
                tag = {};
                return false;
            }
            using Play = void(__thiscall*)(uintptr_t, const char*, float, unsigned, float);
            reinterpret_cast<Play>(KJA_DROID01_ADDRESS(playAddress))(
                gob, pose.clip.name, rate, flags, std::min(pose.cursor, std::nextafter(pose.clip.seconds, 0.f)));
            const auto found = kja_droid_native::owned_run(gob, tag);
            if (!found || at<uintptr_t>(found) != exact) {
                tag = {};
                return false;
            }
            model = bodyModel;
            node = found;
            clip = exact;
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            *this = {};
            return false;
        }
    }
};
}
}

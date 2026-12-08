#pragma once
#include <cstdint>
#include <cstring>

namespace kja_scene_safe {
struct EntryModule {
    const char* name;
    uint64_t grace_ms;
};
struct ProtectedActor {
    const char* module;
    const char* tag;
};

// Initial reported cases. The coordinator binds audited additions as source.
inline constexpr EntryModule entry_modules[] = {
    {"001ebo", 8000},
    {"end_m01aa", 8000},
    {"tar_m02aa", 8000},
    {"101per", 8000},

};
// The raid script promotes exactly these placed actors after the native cutscene. The regular scene, hostility, action
// queue and body admission checks still apply.
constexpr uint64_t taris_raid_opening_ms = 1250;
inline bool taris_raid_combatant(const char* module, const char* tag, bool hosted_k1) {
    return hosted_k1 && !_stricmp(module, "tar_m02aa") &&
           (!_stricmp(tag, "trooper1") || !_stricmp(tag, "droid1") || !_stricmp(tag, "droid2"));
}

inline constexpr ProtectedActor protected_actors[] = {
    {"tar_m02aa", "*"},
};

}

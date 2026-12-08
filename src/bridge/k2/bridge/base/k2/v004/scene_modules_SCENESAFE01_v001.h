#pragma once
#include <cstdint>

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
inline constexpr ProtectedActor protected_actors[] = {
    // The local actor binding for the Taris confrontation is still pending. Until it is verified, keep every actor in
    // this module native.
    {"tar_m02aa", "*"},

};
}

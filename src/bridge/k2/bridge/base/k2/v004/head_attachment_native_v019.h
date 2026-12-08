#pragma once
// Generic native head attachment calls retained byte-for-byte for human hair.
#include <cstdint>
#include <windows.h>
namespace kja_head_attachment_native {
#if defined(_MSC_VER) && defined(_M_IX86)
using Attach = void(__thiscall*)(uintptr_t, uintptr_t, const char*, int);
using Animation = void(__thiscall*)(uintptr_t, const char*, float, int, int);
using Scale = void(__thiscall*)(uintptr_t, float, int);
using Downsample = void(__thiscall*)(uintptr_t, int);
using Texture = void(__thiscall*)(uintptr_t, const char*, const char*);
// Pose scalar order is a candidate only; the authoring/native quaternion mapping still needs S3 qualification.
// Synthetic ABI proves seven 32-bit scalar positions.
using Pose = void(__thiscall*)(uintptr_t, const char*, float, float, float, float, float, float, float);
using Model = const char*(__thiscall*)(uintptr_t);
using Delete = uintptr_t(__thiscall*)(uintptr_t, unsigned);
using Scene = void(__thiscall*)(uintptr_t, uintptr_t);
using FindPart = uintptr_t(__thiscall*)(uintptr_t, const char*);
using NewGob = uintptr_t(__cdecl*)(const char*, const char*, int, int);
namespace offline_seam {
// Caller supplies a synthetic table in tests. Production may enter only through an accepted, game-thread-gated adapter.
// This namespace is NOT an installed hook.
inline uintptr_t entry(uintptr_t gob, unsigned offset) {
    return *reinterpret_cast<const uintptr_t*>(*reinterpret_cast<const uintptr_t*>(gob) + offset);
}
inline bool attach(uintptr_t gob, uintptr_t parent, const char* hook) noexcept {
    __try {
        reinterpret_cast<Attach>(entry(gob, 0x50))(gob, parent, hook, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool animate(uintptr_t gob) noexcept {
    __try {
        reinterpret_cast<Animation>(entry(gob, 0x18))(gob, "default", 1.0f, 0, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool scale(uintptr_t gob, float value) noexcept {
    __try {
        reinterpret_cast<Scale>(entry(gob, 0xcc))(gob, value, 1);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool downsample(uintptr_t gob) noexcept {
    __try {
        reinterpret_cast<Downsample>(entry(gob, 0x40))(gob, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool texture(uintptr_t gob, const char* replacement) noexcept {
    __try {
        reinterpret_cast<Texture>(entry(gob, 0x34))(gob, "", replacement);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool pose(uintptr_t gob, const char* dummy, const float* p) noexcept {
    __try {
        reinterpret_cast<Pose>(entry(gob, 0x9c))(gob, dummy, p[0], p[1], p[2], p[3], p[4], p[5], p[6]);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline const char* model(uintptr_t gob) noexcept {
    __try {
        return reinterpret_cast<Model>(entry(gob, 0x0c))(gob);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}
inline bool clear_scene(uintptr_t gob) noexcept {
    __try {
        reinterpret_cast<Scene>(entry(gob, 0x4c))(gob, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool destroy(uintptr_t gob) noexcept {
    __try {
        reinterpret_cast<Delete>(entry(gob, 0))(gob, 1);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline uintptr_t find_part(uintptr_t gob, const char* part) noexcept {
    __try {
        return reinterpret_cast<FindPart>(entry(gob, 0x10c))(gob, part);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
inline uintptr_t new_gob(NewGob factory, const char* model_name, const char* gob_name) noexcept {
    __try {
        return factory(model_name, gob_name, 0, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    } // no constructor retry
}
} // offline_seam
#endif
} // namespace kja_head_attachment_native

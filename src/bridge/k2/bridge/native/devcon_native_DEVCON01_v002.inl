// Only POD on the SEH side of this boundary.
#include "devcon_pins_DEVCON01_v002.h"
namespace devcon_native {
inline bool area_resref(const Position& p, char (&name)[17]) {
    name[0] = 0;
    __try {
        auto c = kja_vert_native::creature(kja_vert_native::server(), p.actor);
        if (!c || at<uint32_t>(c, 0x90) != p.area) return false;
        auto a = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(c);
        if (!a) return false;
        memcpy(name, reinterpret_cast<const void*>(a + 0x110), 16);
        name[16] = 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Reads the same area's resource-manager GIT as CSWSArea::LoadContents (00525C60). Never pairs an authored list
// index/tag/position with a live object id.
inline bool creature_records(const Position& p, kja_devcon_v2::CreatureRecord* out, unsigned cap, unsigned& count,
                             const char*& why) {
    count = 0;
    why = "area GIT native ABI/preimage unavailable";
    if (GetCurrentThreadId() != game_thread || !devcon_v2_code_qualified()) return false;
    alignas(4) unsigned char storage[0xa0]{};
    bool constructed = false, ok = false;
    char name[17]{};
    __try {
        if (!area_resref(p, name)) {
            why = "no stable native area resref";
            return false;
        }
        // CResRef is fixed 16 bytes; field readers own no caller memory.
        auto g = reinterpret_cast<uintptr_t>(storage);
        reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t, const char*, const char*)>(0x716fd0)(g, 2023,
                                                                                                          "GIT ", name);
        constructed = true;
        if (!at<uint32_t>(g, 0x94)) {
            why = "area GIT unavailable through native resource manager";
        } else {
            uint32_t top = 0, list[5]{};
            if (!reinterpret_cast<int(__thiscall*)(uintptr_t, uint32_t*)>(0x7189d0)(g, &top)) {
                why = "area GIT has no top-level struct";
            } else if (!reinterpret_cast<int(__thiscall*)(uintptr_t, uint32_t*, const uint32_t*, const char*)>(
                           0x718760)(g, list, &top, "Creature List")) {
                why = "area GIT has no Creature List";
                ok = true;
            } else {
                unsigned n = reinterpret_cast<unsigned(__thiscall*)(uintptr_t, const uint32_t*)>(0x718810)(g, list);
                if (n > cap || n > 4096) {
                    why = "area GIT Creature List exceeds 4096-record cap";
                } else {
                    ok = true;
                    why = "area GIT records read; ObjectId is required for identity";
                    for (unsigned i = 0; i < n; ++i) {
                        uint32_t element = 0;
                        if (!reinterpret_cast<int(__thiscall*)(uintptr_t, uint32_t*, const uint32_t*, unsigned)>(
                                0x718890)(g, &element, list, i)) {
                            ok = false;
                            why = "invalid area GIT list element";
                            break;
                        }
                        if (reinterpret_cast<unsigned(__thiscall*)(uintptr_t, const uint32_t*)>(0x718690)(
                                g, &element) != 4)
                            continue;
                        auto& r = out[count++];
                        r = {};
                        int present = 0;
                        r.id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t, const uint32_t*, const char*, int*,
                                                                      uint32_t)>(0x718c00)(g, &element, "ObjectId",
                                                                                           &present, 0x7f000000u);
                        if (!present) r.id = 0x7f000000u;
                        char empty[16]{}, ref[16]{};
                        reinterpret_cast<char*(__thiscall*)(uintptr_t, char*, const uint32_t*, const char*, int*,
                                                            const char*)>(0x718e40)(g, ref, &element, "TemplateResRef",
                                                                                    &present, empty);
                        if (present) {
                            memcpy(r.resref, ref, 16);
                            r.resref[16] = 0;
                        }
                    }
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        why = "native area GIT read fault; template identity unavailable";
    }
    // Stack storage: non-deleting destructor only; qualified in static proof and pins.
    if (constructed) {
        __try {
            reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x7171b0)(reinterpret_cast<uintptr_t>(storage));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ok = false;
            why = "native area GIT release fault";
        }
    }
    if (!ok) count = 0;
    return ok;
}
} // namespace devcon_native

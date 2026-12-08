#pragma once
// Retail adapter for triggers_core_TRIG01_v001.h. Game thread only; every read/call is SEH-guarded; any fault in the
// native call disables TRIG01 for the session. Addresses.
//   0x005C25E0 CSWSCreature::UpdateSubareasOnMoveTo(this, Vector* from, Vector* to, int have_list, CExoArrayList* crossed.
//              int click_transitions) __thiscall, ret 0x14 (0x005C2766). Reads its parameters only, never this+0x94.
//   0x005453C0 CSWSObject::GetArea(this) creature +0x90 area id, +0x94 position
//   creature +0x370 subarea ids (data) / +0x374 count (DispatchSubareaStateChanges 0x005C2930)
//   area +0x2F8 transitionPending, +0x2FD currentTransitionId (CSWSArea::SetTransitionPending 0x0052E110)
//   server app = *(0x00A1B4A4 + 8); internal = *(server + 4): +0x10080 pending module load (0x0051BE80).
//              +0x10078 pause bits (0x00538CD0; SyncPause 0x00538ED0 sets/clears them)
//   VM = *(0x00A1B4A8): +0x1C internal, +0x28 recursion level (-1 idle; TESTKIT01 measured)
//   0x0051C0A0 CServerExoApp::GetGameObjectByGameObjectID; object vtbl +0x10 AsSWSObject (INT03), +0x18 AsSWSDoor and
//              +0x40 AsSWSTrigger (Dispatch 0x005C2930); CSWSObject +0x18 tag (COMP01a); trigger +0x2F4 IsTransition.
//              +0x2FC IsTrap, +0x278 LinkedToModule; door +0x3E0 LinkedToModule (diagnostics only).
#include "triggers_core_TRIG01_v001.h"
#include <windows.h>
#include <cstring>
#include <cstdio>

namespace kja_trig01_native {
using kja_trig01::P3;

constexpr uintptr_t app_global = 0xa1b4a4, vm_global = 0xa1b4a8;
constexpr uintptr_t fn_move_to = 0x5c25e0, fn_move_to_ret = 0x5c2766, fn_get_area = 0x5453c0,
                    fn_server_object = 0x51c0a0;
constexpr unsigned c_area_id = 0x90, c_position = 0x94, c_list = 0x370, c_count = 0x374;
constexpr unsigned a_pending = 0x2f8, a_transition_id = 0x2fd;
constexpr unsigned si_pause = 0x10078, si_load = 0x10080;
constexpr unsigned vm_internal = 0x1c, vm_level = 0x28;

inline DWORD thread = 0;
inline bool qualified = false; // prologue + ret 0x14 verified; cleared by a native fault
inline bool faulted = false;

inline bool qualify() {
    static const unsigned char head[10] = {0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xd0, 0x34, 0x95, 0x00};
    static const unsigned char ret[3] = {0xc2, 0x14, 0x00};
    static const unsigned char area_head[3] = {0x55, 0x8b, 0xec};
    __try {
        qualified = memcmp(reinterpret_cast<const void*>(fn_move_to), head, sizeof(head)) == 0 &&
                    memcmp(reinterpret_cast<const void*>(fn_move_to_ret), ret, sizeof(ret)) == 0 &&
                    memcmp(reinterpret_cast<const void*>(fn_get_area), area_head, sizeof(area_head)) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        qualified = false;
    }
    return qualified;
}

inline uintptr_t server_app() {
    const uintptr_t app = *reinterpret_cast<const uintptr_t*>(app_global);
    return app ? *reinterpret_cast<const uintptr_t*>(app + 8) : 0;
}

struct Retail {
    bool game_thread() const { return thread && GetCurrentThreadId() == thread; }
    bool area(uintptr_t c, uintptr_t& a, uint32_t& id) const {
        a = 0;
        id = 0;
        __try {
            a = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(fn_get_area)(c);
            id = *reinterpret_cast<const uint32_t*>(c + c_area_id);
            return a != 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            a = 0;
            return false;
        }
    }
    // Unreadable = pending / paused / busy: fail closed (no call).
    bool transition_pending(uintptr_t a) const {
        __try {
            return *reinterpret_cast<const int*>(a + a_pending) != 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return true;
        }
    }
    bool load_pending() const {
        __try {
            const uintptr_t s = server_app();
            const uintptr_t in = s ? *reinterpret_cast<const uintptr_t*>(s + 4) : 0;
            return !in || *reinterpret_cast<const int*>(in + si_load) != 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return true;
        }
    }
    bool server_paused() const {
        __try {
            const uintptr_t s = server_app();
            const uintptr_t in = s ? *reinterpret_cast<const uintptr_t*>(s + 4) : 0;
            return !in || *reinterpret_cast<const uint8_t*>(in + si_pause) != 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return true;
        }
    }
    bool vm_idle() const {
        __try {
            const uintptr_t vm = *reinterpret_cast<const uintptr_t*>(vm_global);
            const uintptr_t in = vm ? *reinterpret_cast<const uintptr_t*>(vm + vm_internal) : 0;
            return in && *reinterpret_cast<const int*>(in + vm_level) == -1;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool position(uintptr_t c, P3& p) const {
        __try {
            p = *reinterpret_cast<const P3*>(c + c_position);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    int members(uintptr_t c, uint32_t* out, int cap) const {
        __try {
            const int n = *reinterpret_cast<const int*>(c + c_count);
            const uint32_t* ids = *reinterpret_cast<const uint32_t* const*>(c + c_list);
            if (n < 0 || n > 4096 || (n && !ids)) return -1;
            const int k = n < cap ? n : cap;
            for (int i = 0; i < k; ++i) out[i] = ids[i];
            return n;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return -1;
        }
    }
    int move_to(uintptr_t c, const P3* from, const P3* to, int have_list, int click) const {
        if (!qualified || faulted) return -1;
        using Fn = int(__thiscall*)(uintptr_t, const P3*, const P3*, int, void*, int);
        __try {
            return reinterpret_cast<Fn>(fn_move_to)(c, from, to, have_list, nullptr, click) != 0 ? 1 : 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            faulted = true;
            return -1;
        }
    }
};

inline bool transition_id(uintptr_t creature, unsigned& id) {
    __try {
        const uintptr_t a = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(fn_get_area)(creature);
        if (!a) return false;
        id = *reinterpret_cast<const uint8_t*>(a + a_transition_id);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline void copy_text(char* dst, size_t cap, const char* src) {
    size_t i = 0;
    if (src)
        for (; i + 1 < cap && i < 32 && src[i]; ++i) dst[i] = (src[i] >= 32 && src[i] < 127) ? src[i] : '?';
    dst[i] = 0;
}

// "<tag>:<kind>[-><module>]" for the log; diagnostics only (never feeds a decision).
inline void describe(uint32_t id, char* out, size_t cap) {
    char tag[40] = "", module[40] = "";
    const char* kind = "object";
    __try {
        const uintptr_t s = server_app();
        const uintptr_t obj =
            s ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(fn_server_object)(s, id) : 0;
        if (obj) {
            const uintptr_t vt = *reinterpret_cast<const uintptr_t*>(obj);
            using As = uintptr_t(__thiscall*)(uintptr_t);
            const uintptr_t so = reinterpret_cast<As>(*reinterpret_cast<const uintptr_t*>(vt + 0x10))(obj);
            const uintptr_t door = reinterpret_cast<As>(*reinterpret_cast<const uintptr_t*>(vt + 0x18))(obj);
            const uintptr_t trig = reinterpret_cast<As>(*reinterpret_cast<const uintptr_t*>(vt + 0x40))(obj);
            if (so) copy_text(tag, sizeof(tag), *reinterpret_cast<const char* const*>(so + 0x18));
            if (trig) {
                const bool transition = *reinterpret_cast<const int*>(trig + 0x2f4) != 0;
                kind = transition ? "transition" : *reinterpret_cast<const int*>(trig + 0x2fc) ? "trap" : "trigger";
                if (transition) copy_text(module, sizeof(module), *reinterpret_cast<const char* const*>(trig + 0x278));
            } else if (door) {
                kind = "door";
                copy_text(module, sizeof(module), *reinterpret_cast<const char* const*>(door + 0x3e0));
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        kind = "unreadable";
    }
    snprintf(out, cap, "%08x:%s:%s%s%s", id, tag[0] ? tag : "-", kind, module[0] ? "->" : "", module);
}

} // namespace kja_trig01_native

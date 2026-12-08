// Included after CONSOLE01 native. Uses only existing exact-image-gated VM/placement entry points.
#include "consolefix3_pins_v001.h"
namespace consolefix3_native {
namespace tn = kja_testkit_native;
inline bool faulted = false;
inline bool qualified() {
    if (faulted || strcmp(measured_exe_sha, EXPECTED_SHA) || GetCurrentThreadId() != game_thread) return false;
    __try {
        for (const auto& p : pins)
            if (memcmp(reinterpret_cast<const void*>(p.at), p.bytes, p.size)) return false;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// POD/SEH only. Staging/restoration are independent of a failed push/dispatch.
inline bool read_int(const tn::Vm& v, unsigned slot, uint32_t id, int& value) {
    const int depth = tn::depth(v);
    bool ok = false, staged = false;
    uint32_t mode = 0, self = 0;
    if (!qualified() || !devcon_native::idle() || depth != 0) return false;
    __try {
        mode = tn::at<uint32_t>(v.cmds, 4);
        self = tn::at<uint32_t>(v.cmds, 8);
        staged = true;
        tn::at<uint32_t>(v.cmds, 4) = 1;
        tn::at<uint32_t>(v.cmds, 8) = id;
        const auto t = reinterpret_cast<const uintptr_t*>(v.table);
        const uintptr_t address = slot == 713 ? 0x6966b0 : slot == 116 ? 0x679c90 : 0;
        ok = address && t[slot] == address && (slot != 116 || tn::push_int(v, 0)) && tn::push_object(v, id) &&
             tn::run(v, slot, slot == 116 ? 2 : 1) >= 0 &&
             reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &value);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
    __try {
        if (staged) {
            tn::at<uint32_t>(v.cmds, 4) = mode;
            tn::at<uint32_t>(v.cmds, 8) = self;
            ok = ok && tn::at<uint32_t>(v.cmds, 4) == mode && tn::at<uint32_t>(v.cmds, 8) == self;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        faulted = true;
    }
    tn::restore(v, depth);
    if (tn::depth(v) != depth) {
        faulted = true;
        return false;
    }
    return ok;
}
inline bool hostile(const tn::Vm& v, uint32_t id, uint32_t creator, int& faction) {
    const int depth = tn::depth(v);
    bool ok = false, staged = false;
    uint32_t mode = 0, self = 0;
    if (!qualified() || !devcon_native::idle() || depth != 0) return false;
    __try {
        mode = tn::at<uint32_t>(v.cmds, 4);
        self = tn::at<uint32_t>(v.cmds, 8);
        staged = true;
        tn::at<uint32_t>(v.cmds, 4) = 1;
        tn::at<uint32_t>(v.cmds, 8) = creator;
        ok = reinterpret_cast<const uintptr_t*>(v.table)[412] == 0x66f0a0 && tn::push_int(v, 1) &&
             tn::push_object(v, id) && tn::run(v, 412, 2) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
    __try {
        if (staged) {
            tn::at<uint32_t>(v.cmds, 4) = mode;
            tn::at<uint32_t>(v.cmds, 8) = self;
            ok = ok && tn::at<uint32_t>(v.cmds, 4) == mode && tn::at<uint32_t>(v.cmds, 8) == self;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        faulted = true;
    }
    tn::restore(v, depth);
    if (tn::depth(v) != depth) {
        faulted = true;
        return false;
    }
    return ok && read_int(v, 713, id, faction) && faction == 1 &&
           (kja_enemy_native::is_enemy(id, creator) || kja_enemy_native::is_enemy(creator, id));
}
inline bool defense_cut(const tn::Vm& v, uint32_t id, int cut, uint32_t creator) {
    if (!cut) return true;
    const int depth = tn::depth(v);
    bool ok = false, staged = false;
    uint32_t mode = 0, self = 0;
    if (!qualified() || !devcon_native::idle() || depth != 0) return false;
    __try {
        mode = tn::at<uint32_t>(v.cmds, 4);
        self = tn::at<uint32_t>(v.cmds, 8);
        staged = true;
        tn::at<uint32_t>(v.cmds, 4) = 1;
        tn::at<uint32_t>(v.cmds, 8) = creator;
        const auto t = reinterpret_cast<const uintptr_t*>(v.table);
        // kja_s4_spawn.nss: permanent supernatural AC decrease. Explicit NSS defaults: damage mask=8199, dodge=0.
        // 006719e0 unconditionally pops VALUE and MODIFY TYPE; argc=1 is NOT a legal native call.
        ok = t[450] == 0x6719e0 && t[113] == 0x692910 && t[220] == 0x66d780 && console01_native::push_float(v, 0.f) &&
             tn::push_object(v, id) && tn::push_int(v, 8199) && tn::push_int(v, 0) && tn::push_int(v, cut) &&
             tn::run(v, 450, 3) >= 0 && tn::run(v, 113, 1) >= 0 && tn::push_int(v, 1) && tn::run(v, 220, 4) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
    __try {
        if (staged) {
            tn::at<uint32_t>(v.cmds, 4) = mode;
            tn::at<uint32_t>(v.cmds, 8) = self;
            ok = ok && tn::at<uint32_t>(v.cmds, 4) == mode && tn::at<uint32_t>(v.cmds, 8) == self;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        faulted = true;
    }
    tn::restore(v, depth);
    if (tn::depth(v) != depth) {
        faulted = true;
        return false;
    }
    return ok;
}
} // namespace consolefix3_native

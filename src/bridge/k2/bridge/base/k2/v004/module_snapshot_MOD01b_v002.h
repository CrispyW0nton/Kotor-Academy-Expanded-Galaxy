#pragma once
#include "../../protocol/kja_object_reconcile_OBJREC01_v001.h"
#include "combat_native_CB01_v001.h"
namespace kja_module_native_b {
// Confirmed code-read evidence in research/mod01_v001/re. No native writes.
inline bool snapshot(kja_mod_request& r) {
    // Additive completeness assertion; never infer deletion from VALID alone.
    r.flags &= ~(KJA_MOD_OBJECTS_VALID | KJA_MOD_OBJECTS_COMPLETE);
    __try {
        // LoadGame publishes this loader before asynchronous area/GIT work. A clear flag is only a prerequisite, never
        // a standalone READY signal.
        const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
        const uintptr_t loader = app ? *reinterpret_cast<uintptr_t*>(app + 0x14) : 0;
        if (!loader || *reinterpret_cast<uintptr_t*>(app + 0x14) != loader ||
            *reinterpret_cast<uint32_t*>(loader) != 0 || *reinterpret_cast<uint32_t*>(loader + 0x38) != 0)
            return false;
        uintptr_t srv = kja_cb_native::server();
        if (!srv) return false;
        uint32_t id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(srv);
        uintptr_t pc = kja_cb_native::creature(srv, id);
        if (!pc) return false;
        r.area_id = kja_cb_native::field<uint32_t>(pc, 0x90);
        uintptr_t area = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(pc);
        uintptr_t module = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x51bd90)(srv);
        if (!area || !module) return false;
        // GetModuleFileName (action 210, 006839a0) copies module's CExoString at +5c, removing the resource alias
        // prefix through the last colon.
        const char* raw = kja_cb_native::field<const char*>(module, 0x5c);
        uint32_t len = kja_cb_native::field<uint32_t>(module, 0x60);
        if (!raw || !len || len > 255) return false;
        char name[256]{};
        memcpy(name, raw, len);
        name[len] = 0;
        const char* start = name;
        for (const char* p = name; *p; ++p)
            if (*p == ':' || *p == '/' || *p == '\\') start = p + 1;
        size_t n = strlen(start);
        if (n > 4 && (!_stricmp(start + n - 4, ".mod") || !_stricmp(start + n - 4, ".rim"))) n -= 4;
        if (!n || n > 16) return false;
        for (size_t i = 0; i < n; ++i) {
            char c = start[i];
            r.module[i] = c >= 'A' && c <= 'Z' ? char(c + 32) : c;
        }
        r.module[n] = 0;
        if (!kja_mod_name_valid(r.module)) return false;
        const uintptr_t ids = kja_cb_native::field<uintptr_t>(area, 0x194);
        const int count = kja_cb_native::field<int>(area, 0x198);
        if (count < 0 || count > 65536 || (count && !ids)) return false;
        // Bounded 256 KiB thread-local ID copy: stable complete-list proof, no heap ownership or destructors inside the
        // native SEH region.
        static thread_local uint32_t captured[65536];
        if (count) memcpy(captured, reinterpret_cast<const void*>(ids), size_t(count) * 4);
        bool complete = true;
        r.object_count = 0;
        for (int i = 0; i < count; ++i) {
            uint32_t oid = captured[i];
            uintptr_t rawobj = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x51c0a0)(srv, oid);
            if (!rawobj) {
                complete = false;
                continue;
            }
            using Cast = uintptr_t(__thiscall*)(uintptr_t);
            uintptr_t vt = *reinterpret_cast<uintptr_t*>(rawobj);
            uintptr_t obj = (*reinterpret_cast<Cast*>(vt + 0x18))(rawobj);
            uint32_t kind = KJA_MOD_DOOR;
            if (!obj) {
                obj = (*reinterpret_cast<Cast*>(vt + 0x48))(rawobj);
                kind = KJA_MOD_PLACEABLE;
            }
            if (!obj) continue;
            if (r.object_count >= KJA_MOD_OBJECTS) return false;
            auto& o = r.objects[r.object_count++];
            o.object_id = oid;
            o.kind = kind;
            o.position = kja_cb_native::field<kja_vec3>(obj, 0x94);
            auto orientation = kja_cb_native::field<kja_vec3>(obj, 0xa0);
            o.yaw = std::atan2(orientation.y, orientation.x);
            // Exact GetIsOpen(action 443, 00680140); door state 0=closed, 1/2=open directions, 3=destroyed. Never guess
            // from animation time.
            o.open_state = kind == KJA_MOD_DOOR ? kja_cb_native::field<uint8_t>(obj, 0x31c) : 0;
            const char* tag = kja_cb_native::field<const char*>(obj, 0x18);
            const uint32_t tag_len = kja_cb_native::field<uint32_t>(obj, 0x1c);
            if (tag_len > 255 || (tag_len && !tag)) return false;
            o.tag_hash = tag_len ? kja_modb::hash(tag, tag_len) : 0;
            // Placeable template assignment confirmed at 005ef6a5. Door loader does not retain a proved template
            // member: leave hash unknown.
            o.resref_hash =
                kind == KJA_MOD_PLACEABLE ? kja_modb::hash(reinterpret_cast<const char*>(obj + 0x3d0), 16) : 0;
            o.git_index = 0xffffffffu; // area list is X-sorted, NOT GIT order
            o.target_state = kind == KJA_MOD_DOOR ? kja_cb_native::field<uint8_t>(obj, 0x31d) : 0;
            o.appearance = kind == KJA_MOD_DOOR ? kja_cb_native::field<uint8_t>(obj, 0x2e1) : 0;
            if (!oid || !o.tag_hash || (kind == KJA_MOD_PLACEABLE && !o.resref_hash)) complete = false;
            if (!std::isfinite(o.position.x) || !std::isfinite(o.position.y) || !std::isfinite(o.position.z) ||
                !std::isfinite(o.yaw))
                return false;
            for (uint32_t j = 0; j + 1 < r.object_count; ++j)
                if (r.objects[j].object_id == oid) complete = false;
        }
        // An area/load transition or mutation while enumerating invalidates the whole sample. Unresolved members make
        // it valid-but-incomplete.
        if (kja_cb_native::field<uintptr_t>(area, 0x194) != ids || kja_cb_native::field<int>(area, 0x198) != count ||
            (count && memcmp(captured, reinterpret_cast<const void*>(ids), size_t(count) * 4)) ||
            kja_cb_native::field<uint32_t>(pc, 0x90) != r.area_id ||
            reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(pc) != area ||
            reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x51bd90)(srv) != module ||
            *reinterpret_cast<uintptr_t*>(app + 0x14) != loader || *reinterpret_cast<uint32_t*>(loader) != 0 ||
            *reinterpret_cast<uint32_t*>(loader + 0x38) != 0)
            return false;
        r.flags |= KJA_MOD_OBJECTS_VALID;
        if (complete) r.flags |= KJA_MOD_OBJECTS_COMPLETE;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}

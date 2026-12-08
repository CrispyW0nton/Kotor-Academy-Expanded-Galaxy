// Included inside the existing anonymous bridge namespace after DEVCON's native adapters.
namespace console01_native {
namespace tn = kja_testkit_native;
inline bool pin(uintptr_t at, const char* bytes) {
    return memcmp(reinterpret_cast<const void*>(at), bytes, 8) == 0;
}
inline bool qualified() {
    __try {
        return pin(0x6fda00, "\x55\x8b\xec\x51\x89\x4d\xfc\x51") && pin(0x6fda40, "\x55\x8b\xec\x51\x89\x4d\xfc\x83");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool push_float(const tn::Vm& v, float x) {
    return reinterpret_cast<int(__thiscall*)(uintptr_t, float)>(0x6fda00)(v.vm, x) != 0;
}
inline bool push_vector(const tn::Vm& v, const kja_vec3& x) {
    return reinterpret_cast<int(__thiscall*)(uintptr_t, float, float, float)>(0x6fda40)(v.vm, x.x, x.y, x.z) != 0;
}
inline bool plot(const tn::Vm& v, uint32_t id, bool set, int& value) {
    const int depth = tn::depth(v);
    bool ok = false;
    __try {
        const auto t = reinterpret_cast<const uintptr_t*>(v.table);
        if (t[455] == 0x687790 && t[456] == 0x6926c0) {
            ok = (!set || (tn::push_int(v, value) && tn::push_object(v, id) && tn::run(v, 456, 2) >= 0)) &&
                 tn::push_object(v, id) && tn::run(v, 455, 1) >= 0 &&
                 reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &value);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, depth);
    return ok && tn::depth(v) == depth && (value == 0 || value == 1);
}
inline bool death(const tn::Vm& v, uint32_t id, uint32_t creator) {
    const int depth = tn::depth(v);
    bool ok = false, staged = false;
    uint32_t mode = 0, self = 0;
    __try {
        mode = tn::at<uint32_t>(v.cmds, 4);
        self = tn::at<uint32_t>(v.cmds, 8);
        staged = true;
        tn::at<uint32_t>(v.cmds, 4) = 1;
        tn::at<uint32_t>(v.cmds, 8) = creator;
        const auto t = reinterpret_cast<const uintptr_t*>(v.table);
        // ApplyEffectToObject(0,EffectDeath(FALSE,TRUE,TRUE),id,0.0): reverse pushes, effect stays on the VM stack.
        ok = t[133] == 0x672930 && t[220] == 0x66d780 && push_float(v, 0.f) && tn::push_object(v, id) &&
             tn::push_int(v, 1) && tn::push_int(v, 1) && tn::push_int(v, 0) && tn::run(v, 133, 3) >= 0 &&
             tn::push_int(v, 0) && tn::run(v, 220, 4) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    __try {
        if (staged) {
            tn::at<uint32_t>(v.cmds, 4) = mode;
            tn::at<uint32_t>(v.cmds, 8) = self;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, depth);
    return ok && tn::depth(v) == depth;
}
inline bool spawn(const tn::Vm& v, const char* name, const kja_vec3& point, float yaw, uint32_t& id) {
    const int depth = tn::depth(v);
    bool ok = false;
    char text[33]{};
    tn::ExoStr str{};
    tn::copy_name(text, name, str);
    id = tn::invalid_object;
    __try {
        const auto t = reinterpret_cast<const uintptr_t*>(v.table);
        // Location(vector,float) is independent of OBJECT_SELF (0068c160); current area's CreateObject owns placement.
        ok = t[215] == 0x68c160 && t[243] == 0x66f990 && tn::push_int(v, 0) &&
             push_float(v, yaw * 180.f / float(kja_pose::pi)) && push_vector(v, point) && tn::run(v, 215, 2) >= 0 &&
             tn::push_string(v, &str) && tn::push_int(v, 1) && tn::run(v, 243, 4) >= 0 && tn::pop_object(v, &id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, depth);
    return ok && tn::depth(v) == depth && id && id != tn::invalid_object;
}
inline bool erase_created(const tn::Vm& v, uint32_t id) {
    const int depth = tn::depth(v);
    bool ok = false;
    __try {
        const auto t = reinterpret_cast<const uintptr_t*>(v.table);
        ok = t[241] == 0x670760 && push_float(v, 0.f) && tn::push_object(v, id) && tn::run(v, 241, 2) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, depth);
    return ok && tn::depth(v) == depth;
}
inline bool defense_cut(const tn::Vm& v, uint32_t id, int cut, uint32_t creator) {
    if (!cut) return true;
    const int depth = tn::depth(v);
    bool ok = false, staged = false;
    uint32_t mode = 0, self = 0;
    __try {
        mode = tn::at<uint32_t>(v.cmds, 4);
        self = tn::at<uint32_t>(v.cmds, 8);
        staged = true;
        tn::at<uint32_t>(v.cmds, 4) = 1;
        tn::at<uint32_t>(v.cmds, 8) = creator;
        const auto t = reinterpret_cast<const uintptr_t*>(v.table);
        // Exact Foundry kja_s4_spawn.nss DefenseCut + SupernaturalEffect(EffectACDecrease(cut)).
        ok = t[450] == 0x6719e0 && t[113] == 0x692910 && t[220] == 0x66d780 && push_float(v, 0.f) &&
             tn::push_object(v, id) && tn::push_int(v, cut) && tn::run(v, 450, 1) >= 0 && tn::run(v, 113, 1) >= 0 &&
             tn::push_int(v, 1) && tn::run(v, 220, 4) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    __try {
        if (staged) {
            tn::at<uint32_t>(v.cmds, 4) = mode;
            tn::at<uint32_t>(v.cmds, 8) = self;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, depth);
    return ok && tn::depth(v) == depth;
}
inline uintptr_t identity(uint32_t id) {
    __try {
        return kja_vert_native::creature(kja_vert_native::server(), id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
inline bool alive(uint32_t id, uint32_t area, int* hp = nullptr) {
    kja_enemy_native::Facts f{};
    const bool ok = kja_enemy_native::facts(id, f, false) && f.valid && f.area == area;
    if (hp) *hp = ok ? f.hp : 0;
    return ok && f.hp > 0;
}
inline bool ground(const devcon_native::Position& p, kja_vec3 point, kja_vec3& out) {
    kja_vert_native::Query q{game_thread, p.actor, p.area};
    kja_vert::Surface s{};
    if (!q.project(point, .35f, s) || fabs(s.point.z - point.z) > .6f || !q.clear(s.point)) return false;
    out = s.point;
    return true;
}
// Where to put the player when noclip is switched off away from the floor: K2's floor straight below (or above) him,
// else the nearest floor on rings around him (1 m to 64 m, 12 directions). He must be able to stand there.
inline bool landing(const devcon_native::Position& p, kja_vec3 point, kja_vec3& out, const char*& how) {
    kja_vert_native::Query q{game_thread, p.actor, p.area};
    kja_vert::Surface s{};
    if (q.project(point, 1e6f, s) && q.clear(s.point)) {
        out = s.point;
        how = "the floor below";
        return true;
    }
    for (float r = 1.f; r <= 64.f; r *= 2.f)
        for (int k = 0; k < 12; ++k) {
            const float a = float(k) * .5235988f;
            kja_vec3 t = point;
            t.x += r * cosf(a);
            t.y += r * sinf(a);
            if (q.project(t, 1e6f, s) && q.clear(s.point)) {
                out = s.point;
                how = "the nearest floor";
                return true;
            }
        }
    return false;
}
}

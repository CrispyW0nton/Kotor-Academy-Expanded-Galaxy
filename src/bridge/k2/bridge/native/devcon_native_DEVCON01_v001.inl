#include <cmath>
// Included inside bridge namespace after the established native adapters. POD/SEH boundary only.
namespace devcon_native {
namespace tn = kja_testkit_native;
template <class T> T at(uintptr_t p, unsigned o = 0) {
    return *reinterpret_cast<const T*>(p + o);
}
struct Position {
    bool valid = false;
    uint32_t actor = 0x7f000000u, area = 0x7f000000u;
    char module[17]{};
    kja_vec3 point{}, facing{};
};
inline bool position(Position& p) {
    p = {};
    __try {
        const auto a = kja_vert_native::read(game_thread);
        if (!a.valid) return false;
        auto c = kja_vert_native::creature(kja_vert_native::server(), a.id);
        if (!c) return false;
        p.actor = a.id;
        p.area = a.area;
        memcpy(p.module, a.module, 17);
        p.point = at<kja_vec3>(c, 0x94);
        p.facing = at<kja_vec3>(c, 0xa0);
        return p.valid = kja::finite(p.point) && kja::finite(p.facing);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool idle() {
    const auto s = kja_script::read();
    return !s.fault && !s.loading && !s.no_world && !s.gui && !s.party && !s.movie && !s.cutscene && !s.stunt &&
           !s.server_dialogue && !s.client_dialogue && !s.approach;
}
inline bool native_line(const char* line, char (&reply)[1280]) {
    reply[0] = 0;
    if (GetCurrentThreadId() != game_thread) return false;
    __try {
        if (memcmp(reinterpret_cast<void*>(0x4752a0), "\x55\x8b\xec\xb8\xb0\xc0\x00\x00", 8)) return false;
        char buf[500]{};
        strncpy_s(buf, line, _TRUNCATE);
        const char* r = reinterpret_cast<const char*(__cdecl*)(char*)>(0x4752a0)(buf);
        // The decompiler drops this return; 0040823A consumes EAX, the buffer is A30320.
        if (r != reinterpret_cast<const char*>(0xa30320)) return false;
        strncpy_s(reply, r, _TRUNCATE);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool console_input(char (&line)[500], unsigned& cursor) {
    line[0] = 0;
    cursor = 0;
    if (GetCurrentThreadId() != game_thread) return false;
    __try {
        // Exact-image evidence: HandleCharMessage 0040A66B/0040A6B7 writes 0/1. ConsoleHandleChar uses the 500-byte
        // buffer and cursor (not a length).
        if (at<uint32_t>(0xa1b4e8) != 1 || at<uint32_t>(0xa1b4f0) != 0) return false;
        Position p{};
        if (!position(p)) return false; // no native prompt on menus/unloaded worlds
        const unsigned caret = at<unsigned>(0xa1b4ec);
        unsigned length = 0;
        for (; length < 500; ++length) {
            const char c = at<char>(0xa1b4f4, length);
            if (!c) break;
            if (static_cast<unsigned char>(c) < 32 || static_cast<unsigned char>(c) > 126) return false;
            line[length] = c;
        }
        if (length == 500 || caret > length || at<uint32_t>(0xa1b4e8) != 1 || at<unsigned>(0xa1b4ec) != caret) {
            line[0] = 0;
            return false;
        }
        line[length] = 0;
        cursor = caret;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        line[0] = 0;
        cursor = 0;
        return false;
    }
}
struct ScreenLine {
    char text[1024]{};
    int row = 0;
};
inline unsigned screen_lines(ScreenLine* out, unsigned cap) {
    __try {
        const unsigned n = at<unsigned>(0xa201ec);
        const auto list = at<uintptr_t>(0xa201e8);
        if (n > 4096 || (!list && n)) return 0;
        unsigned count = 0;
        for (unsigned i = 0; i < n && count < cap; ++i) {
            auto p = at<uintptr_t>(list, i * 4);
            if (!p) continue;
            strncpy_s(out[count].text, reinterpret_cast<const char*>(p), _TRUNCATE);
            out[count].row = at<int>(p, 0x430);
            ++count;
        }
        return count;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
inline int pause_state() {
    __try {
        auto app = at<uintptr_t>(0xa1b4a4), cl = app ? at<uintptr_t>(app, 4) : 0, ci = cl ? at<uintptr_t>(cl, 4) : 0;
        return ci ? int(at<uint8_t>(ci, 0x1cc)) : -1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
inline bool pause_toggle() {
    return GetCurrentThreadId() == game_thread && kja_interact::dispatch(241);
}
struct Face {
    bool valid = false;
    int room = -1, face = -1, material = -1;
    float z = 0;
    uint32_t material_bit = 0;
    char name[17]{};
};
inline void face_details(uintptr_t r, Face& out) {
    memcpy(out.name, reinterpret_cast<const void*>(r + 0x20), 16);
    out.name[16] = 0;
    const auto mesh = at<uintptr_t>(r, 0x3c);
    if (!mesh) return;
    const auto count = at<unsigned>(mesh, 0x58), materials = at<uintptr_t>(mesh, 0x64);
    if (count <= 10000000 && unsigned(out.face) < count && materials)
        out.material = int(at<uint32_t>(materials, unsigned(out.face) * 4));
}
inline bool face(const Position& p, bool above, Face& out) {
    out = {};
    __try {
        auto c = kja_vert_native::creature(kja_vert_native::server(), p.actor);
        if (!c || at<uint32_t>(c, 0x90) != p.area) return false;
        auto a = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(c);
        if (!a) return false;
        int n = at<int>(a, 0x250);
        auto rooms = at<uintptr_t>(a, 0x254);
        if (n < 1 || n > 4096 || !rooms) return false;
        float best = above ? INFINITY : -INFINITY;
        for (int i = 0; i < n; ++i) {
            auto r = rooms + uintptr_t(i) * 0x4c;
            if (!at<uintptr_t>(r, 0x3c)) continue;
            uint32_t hit[8]{};
            reinterpret_cast<void(__thiscall*)(void*, uint32_t)>(0x64e080)(hit, 0xffffffffu);
            // A single vertical segment in EACH live room. Direction chooses nearest floor, no first-room bias.
            kja_vec3 start{p.point.x, p.point.y, p.point.z + (above ? .001f : .002f)},
                end{p.point.x, p.point.y, p.point.z + (above ? 3.f : -3.f)};
            using Ray = int(__thiscall*)(uintptr_t, const kja_vec3*, const kja_vec3*, void*);
            if (!reinterpret_cast<Ray>(0x5ff5e0)(r, &start, &end, hit) || int32_t(hit[3]) < 0) continue;
            using Height = float(__thiscall*)(uintptr_t, int, float, float, float);
            float z = reinterpret_cast<Height>(0x5ffa40)(r, int(hit[3]), p.point.x, p.point.y, p.point.z);
            if (!std::isfinite(z) ||
                (above ? (z <= p.point.z + .0001f || z > p.point.z + 3) : (z > p.point.z + .002f || z < p.point.z - 3)))
                continue;
            if (above ? z >= best : z <= best) continue;
            best = z;
            out.valid = true;
            out.room = i;
            out.face = int(hit[3]);
            out.z = z;
            out.material_bit = hit[7];
            face_details(r, out);
        }
        return out.valid;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out = {};
        return false;
    }
}
inline bool current_face(const Position& p, Face& out) {
    out = {};
    __try {
        auto c = kja_vert_native::creature(kja_vert_native::server(), p.actor);
        if (!c) return false;
        auto a = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(c);
        if (!a) return false;
        using Find = uintptr_t(__thiscall*)(uintptr_t, const kja_vec3*, int*, int*);
        auto r = reinterpret_cast<Find>(0x54b1d0)(a, &p.point, &out.face, &out.room);
        if (!r || out.face < 0) return false;
        using Height = float(__thiscall*)(uintptr_t, int, float, float, float);
        out.z = reinterpret_cast<Height>(0x5ffa40)(r, out.face, p.point.x, p.point.y, p.point.z);
        face_details(r, out);
        out.valid = std::isfinite(out.z);
        return out.valid;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out = {};
        return false;
    }
}
inline bool teleport(const Position& now, const kja_vec3& dest, const kja_vec3& facing, bool face_target = false) {
    if (!idle() || !kja::finite(dest)) return false;
    __try {
        auto s = kja_vert_native::server(), c = kja_vert_native::creature(s, now.actor);
        if (!c || at<uint32_t>(c, 0x90) != now.area) return false;
        kja_vert_native::Query q{game_thread, now.actor, now.area};
        kja_vec3 to = dest, face = facing;
        // An object's own spot is occupied by the object; take the nearest clear point around it (front first).
        if (!q.clear(to)) {
            bool found = false;
            const float base = std::atan2(facing.y, facing.x);
            for (float r : {.9f, 1.3f, 1.8f, 2.4f}) {
                for (int k = 0; k < 8 && !found; ++k) {
                    const float ang = base + float(k) * .7853982f;
                    const kja_vec3 p{dest.x + r * std::cos(ang), dest.y + r * std::sin(ang), dest.z};
                    if (q.clear(p)) {
                        to = p;
                        found = true;
                    }
                }
                if (found) break;
            }
            if (!found) return false;
        }
        if (face_target) {
            const float dx = dest.x - to.x, dy = dest.y - to.y, l = std::sqrt(dx * dx + dy * dy);
            if (l > .001f) face = {dx / l, dy / l, 0.f};
        }
        using Set = void(__thiscall*)(uintptr_t, const kja_vec3*, int, int, int);
        reinterpret_cast<Set>(0x543f50)(c, &to, 1, 0, 0);
        reinterpret_cast<void(__thiscall*)(uintptr_t, const kja_vec3*)>(0x543f10)(c, &face);
        auto got = at<kja_vec3>(c, 0x94);
        return kja_handoff::same(got, to);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool resource(const char* s, uint16_t type) {
    __try {
        return kja_sabergui_native::resource_exists(s, type);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool handlers(const tn::Vm& v) {
    __try {
        const auto t = reinterpret_cast<const uintptr_t*>(v.table);
        return t[93] == 0x685630 && t[94] == 0x685630 && t[197] == 0x68a810 && t[200] == 0x685500 &&
               t[213] == 0x682f50 && t[243] == 0x66f990;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool tag_object(const tn::Vm& v, const char* name, uint32_t& id) {
    char text[33];
    tn::ExoStr str{};
    tn::copy_name(text, name, str);
    int size = tn::depth(v);
    bool ok = false;
    id = tn::invalid_object;
    __try {
        ok = handlers(v) && tn::push_string(v, &str) && tn::run(v, 197, 1) >= 0 && tn::pop_object(v, &id);
        if (ok && id == tn::invalid_object)
            ok = tn::push_int(v, 0) && tn::push_string(v, &str) && tn::run(v, 200, 2) >= 0 && tn::pop_object(v, &id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, size);
    return ok && id != tn::invalid_object;
}
inline bool object_position(uint32_t id, uint32_t area, kja_vec3& dest, kja_vec3& facing) {
    __try {
        auto s = kja_vert_native::server();
        auto raw = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x51c0a0)(s, id);
        auto obj = kja_interact::vcast(raw, 0x10);
        if (!obj || at<uint32_t>(obj, 0x90) != area) return false;
        dest = at<kja_vec3>(obj, 0x94);
        facing = at<kja_vec3>(obj, 0xa0);
        return kja::finite(dest) && kja::finite(facing);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool spawn(const tn::Vm& v, uint32_t pc, const char* name, uint32_t& id) {
    char text[33];
    tn::ExoStr str{};
    tn::copy_name(text, name, str);
    const int size = tn::depth(v);
    bool ok = false;
    id = tn::invalid_object;
    __try {
        ok = handlers(v) && tn::push_int(v, 0) && tn::push_object(v, pc) && tn::run(v, 213, 1) >= 0 &&
             tn::push_string(v, &str) && tn::push_int(v, 1) && tn::run(v, 243, 4) >= 0 && tn::pop_object(v, &id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, size);
    return ok && id != tn::invalid_object;
}
inline bool enumerate(const tn::Vm& v, uint32_t area, bool first, uint32_t& id) {
    const int size = tn::depth(v);
    bool ok = false;
    id = tn::invalid_object;
    __try {
        ok = handlers(v) && tn::push_int(v, 1) && tn::push_object(v, area) && tn::run(v, first ? 93 : 94, 2) >= 0 &&
             tn::pop_object(v, &id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, size);
    return ok;
}
struct Npc {
    bool valid = false;
    uint32_t id = 0, action = 0;
    unsigned appearance = 0;
    kja_vec3 point{};
    char tag[128]{}, label[128]{}, scripts[14][33]{};
};
inline bool npc(uint32_t id, Npc& o) {
    o = {};
    __try {
        auto c = kja_vert_native::creature(kja_vert_native::server(), id);
        if (!c) return false;
        o.id = id;
        o.point = at<kja_vec3>(c, 0x94);
        if (!kja::finite(o.point)) return false;
        o.appearance = at<uint16_t>(c, 0x1184);
        const char* tag = at<const char*>(c, 0x18);
        if (tag) strncpy_s(o.tag, tag, _TRUNCATE);
        kja_droid_native::appearance_label(c, o.label);
        o.action = kja_enemy_native::queue_head(c);
        for (unsigned i = 0; i < 14; ++i) {
            const char* script = at<const char*>(c, 0x270 + i * 8);
            if (script) strncpy_s(o.scripts[i], script, 32);
        }
        return o.valid = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool script(const tn::Vm& v, const char* name, uint32_t target) {
    char text[33];
    tn::ExoStr str{};
    tn::copy_name(text, name, str);
    __try {
        if (tn::depth(v) != 0) return false;
        reinterpret_cast<void(__thiscall*)(uintptr_t, tn::ExoStr*, uint32_t, int)>(0x6fd8d0)(v.vm, &str, target, 1);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline int global_type(const char* name) {
    // GetValueNumber/Boolean type-check the same 0x93D inline hash slots, 0x18 stride, type in top 2 bits at +0x16.
    __try {
        auto srv = kja_vert_native::server();
        if (!srv) return -1;
        auto table = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x51c890)(srv);
        if (!table) return -1;
        for (unsigned i = 0; i < 0x93d; ++i) {
            char key[23]{};
            memcpy(key, reinterpret_cast<void*>(table + i * 0x18), 22);
            if (key[0] && !_stricmp(key, name)) return at<uint16_t>(table + i * 0x18, 0x16) >> 14;
        }
        return -1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
inline bool global_bool(const tn::Vm& v, const char* name, bool write, int& value) {
    char buf[33];
    tn::ExoStr s{};
    tn::copy_name(buf, name, s);
    int depth = tn::depth(v);
    bool ok = false;
    __try {
        const auto table = reinterpret_cast<const uintptr_t*>(v.table);
        if (table[578] != 0x67db70 || table[579] != 0x691750) return false;
        if (write)
            ok = tn::push_int(v, value) && tn::push_string(v, &s) && tn::run(v, 579, 2) >= 0;
        else
            ok = true;
        if (ok)
            ok = tn::push_string(v, &s) && tn::run(v, 578, 1) >= 0 &&
                 reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &value) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, depth);
    return ok;
}
} // namespace devcon_native

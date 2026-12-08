#pragma once
// 13l only filled frames whose native core emitted exactly 8/16 zero-area vertices; the 13l log shows 0 such passes
// while the video shows the blade absent on whole frames. With fill_any, every qualified player-blade draw (blade
// ignited: scale > 0, valid history, not simple mode) whose recognized core emissions contain NO real triangle area
// gets the one-current-sample core (the BLADE13L look, never the retired 13k model pass). Invalid (NaN / w != 1)
// emissions still never trigger it. Per-10 s classification counters prove which dropout pattern occurs.
#include "blade_draw_BLADE13K_v001.h" // existing diagnostic latches, ownership stays in root

namespace kja_blade13l {
using Draw = kja_blade13k::Draw;
using Vertex = void(__stdcall*)(float, float, float, float);
inline Draw original = nullptr;
inline Vertex vertex_original = nullptr;
inline bool enabled = false, faulted = false, fill_any = true;
inline unsigned long stat_good = 0, stat_zero_area = 0, stat_empty = 0, stat_partial = 0, stat_invalid = 0,
                     stat_extra = 0;
inline DWORD stat_tick = 0;
inline DWORD owner_thread = 0;
inline bool (*player_part)(uintptr_t) = nullptr;
inline void (*report)(const char*) = nullptr;
inline kja_blade13k::Changes notes;
template <class T> inline T& at(uintptr_t a) {
    return *reinterpret_cast<T*>(a);
}
template <class T> inline T gl(uintptr_t slot) {
    return at<T>(slot);
}
using Get = void(__stdcall*)(unsigned, int*);
using Is = unsigned char(__stdcall*)(unsigned);
using One = void(__stdcall*)(unsigned);
using Mask = void(__stdcall*)(unsigned char);
using Two = void(__stdcall*)(unsigned, unsigned);
using Void = void(__stdcall*)();

// Observe only native current-core emissions, never trail vertices. GL_QUAD_STRIP uses (0,1,3,2), then (2,3,5,4), etc.
// An exactly zero cross product means no triangle area at all. No epsilon: a thin but real core must not be drawn
// twice.
struct Witness {
    struct Strip {
        double v[4][3]{};
        unsigned count = 0;
        bool area = false, invalid = false;
    };
    Strip strips[2]{};
    void vertex(uintptr_t caller, float x, float y, float z, float w) {
        int section = -1;
        if (caller >= 0x4ab9f6 && caller <= 0x4ac747) section = 0;
        if (caller >= 0x4af55d && caller <= 0x4b053e) section = 1;
        if (section < 0) return;
        Strip& s = strips[section];
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || w != 1.f) {
            s.invalid = true;
            return;
        }
        const unsigned slot = s.count % 4;
        s.v[slot][0] = x;
        s.v[slot][1] = y;
        s.v[slot][2] = z;
        ++s.count;
        if (s.count >= 4 && s.count % 2 == 0) {
            // Test both triangles; the circular four slots contain this quad.
            const unsigned a = (s.count - 4) % 4, b = (s.count - 3) % 4, c = (s.count - 1) % 4, d = (s.count - 2) % 4;
            auto area = [&](unsigned i, unsigned j, unsigned k) {
                double u[3], v[3];
                for (int n = 0; n < 3; ++n) {
                    u[n] = s.v[j][n] - s.v[i][n];
                    v[n] = s.v[k][n] - s.v[i][n];
                }
                return u[1] * v[2] != u[2] * v[1] || u[2] * v[0] != u[0] * v[2] || u[0] * v[1] != u[1] * v[0];
            };
            s.area |= area(a, b, c) || area(a, c, d);
        }
    }
    bool real_area() const {
        for (const auto& s : strips)
            if (s.area) return true;
        return false;
    }
    bool any_invalid() const {
        for (const auto& s : strips)
            if (s.invalid) return true;
        return false;
    }
    int classify() const { // 0 good, 1 zero-area 8/16, 2 empty, 3 partial/other, 4 invalid
        if (any_invalid()) return 4;
        if (real_area()) return 0;
        const unsigned n = strips[0].count + strips[1].count;
        if (!n) return 2;
        return (strips[0].count == 8 && (n == 8 || n == 16)) ? 1 : 3;
    }
    bool missing() const {
        if (fill_any) return !any_invalid() && !real_area(); // Any qualified draw without a real core
        unsigned count = 0;
        for (const auto& s : strips) {
            if (s.invalid || s.area || (s.count && (s.count != 8))) return false;
            count += s.count;
        }
        // Each native core emits 8 vertices; second component can be disabled by the existing 009F6520 gate. No
        // recognized output is NOT proof of dropout.
        return strips[0].count == 8 && (count == 8 || count == 16);
    }
};
inline thread_local Witness* active = nullptr;
inline void __stdcall vertex_dispatch(float x, float y, float z, float w) {
    if (active) {
        alignas(16) unsigned char fp[512];
        _fxsave(fp);
        active->vertex(reinterpret_cast<uintptr_t>(_ReturnAddress()), x, y, z, w);
        _fxrstor(fp);
    }
    vertex_original(x, y, z, w); // chain existing import, including another observer
}

struct EntryState {
    int src = 0, dst = 0, depth = 0, stencil = 0;
    unsigned char blend = 0, lighting = 0;
    void capture() {
        auto get = gl<Get>(0x9862cc);
        get(0x0be1, &src);
        get(0x0be0, &dst);
        get(0x0b72, &depth);
        get(0x0b98, &stencil);
        blend = gl<Is>(0x986378)(0x0be2);
        lighting = gl<Is>(0x986378)(0x0b50);
    }
    bool push_and_apply() const {
        int depth_now = 0, maximum = 0;
        auto get = gl<Get>(0x9862cc);
        get(0x0bb0, &depth_now);
        get(0x0d35, &maximum);
        if (depth_now < 0 || maximum <= depth_now) return false;
        gl<One>(0x98627c)(0x000fffff); // preserve full ORIGINAL EXIT state
        gl<Two>(0x98626c)(unsigned(src), unsigned(dst));
        gl<One>(blend ? 0x986268 : 0x9862a0)(0x0be2);
        gl<One>(lighting ? 0x986268 : 0x9862a0)(0x0b50);
        gl<Mask>(0x986360)(static_cast<unsigned char>(depth));
        gl<One>(0x986380)(unsigned(stencil));
        return true;
    }
    static void pop() { gl<Void>(0x986280)(); }
};
struct Current {
    float pos[3]{}, q[4]{1.f, 0.f, 0.f, 0.f};
};
inline bool qualify(uintptr_t part, Current& current) {
    if (!enabled || faulted || GetCurrentThreadId() != owner_thread || !player_part || !player_part(part)) return false;
    const short count = at<short>(part + 0x3bc), head = at<short>(part + 0x3b8), tail = at<short>(part + 0x3ba);
    const float scale = at<float>(part + 0x24);
    if (at<uintptr_t>(part) != 0x98af4c || !at<int>(0x9f652c) || count < 0 || count > 20 || head < 0 || head >= 20 ||
        tail < 0 || tail >= 20 || !std::isfinite(scale) || scale <= 0.f || scale > 8.f)
        return false;
    // Keep simple-mode native draws alone: they already have their normal core.
    if (at<int>(0x9f6394) && count < 2) return false;
    using World = void(__thiscall*)(uintptr_t, float*, float*);
    reinterpret_cast<World>(0x457510)(part, current.pos, current.q);
    float norm = 0.f;
    for (float q : current.q) {
        if (!std::isfinite(q)) return false;
        norm += q * q;
    }
    for (float p : current.pos)
        if (!std::isfinite(p) || std::fabs(p) > 10000.f) return false;
    return std::fabs(norm - 1.f) <= .02f;
}

// Shared by live dispatch and fixtures. Original history draw always runs first with unmodified inputs. The witness
// only admits an additional pass if its actual core emissions were all degenerate. FLICKER01's one-current-sample
// history path has no trail-loop iterations; native textures/UVs/material remain.
inline bool draw_with_core(Draw draw, uintptr_t part, uint32_t arg, const Current& c, bool allowed) {
    Witness witness;
    EntryState entry;
    Witness* previous = active;
    alignas(16) unsigned char fp_entry[512];
    _fxsave(fp_entry);
    if (allowed) entry.capture();
    _fxrstor(fp_entry);
    __try {
        if (allowed) active = &witness;
        draw(part, arg);
    } __finally {
        active = previous;
    }
    alignas(16) unsigned char fp_exit[512];
    _fxsave(fp_exit);
    bool extra = false, pushed = false;
    unsigned char history[0x334]; // +98 through +3CB, all ages/poses/indices/last origin
    const int simple = at<int>(0x9f6394), counter = at<int>(0xa73714);
    __try {
        if (allowed) {
            switch (witness.classify()) {
                case 0: ++stat_good; break;
                case 1: ++stat_zero_area; break;
                case 2: ++stat_empty; break;
                case 3: ++stat_partial; break;
                default: ++stat_invalid;
            }
        }
        if (allowed && witness.missing()) {
            std::memcpy(history, reinterpret_cast<void*>(part + 0x98), sizeof history);
            pushed = entry.push_and_apply();
            if (pushed) {
                __try {
                    std::memcpy(reinterpret_cast<void*>(part + 0xfc), c.pos, 12);
                    std::memcpy(reinterpret_cast<void*>(part + 0x228), c.q, 16);
                    std::memcpy(reinterpret_cast<void*>(part + 0x3c0), c.pos, 12);
                    at<float>(part + 0x98) = 0.f;
                    at<short>(part + 0x3b8) = 1;
                    at<short>(part + 0x3ba) = 0;
                    at<short>(part + 0x3bc) = 1;
                    at<int>(0x9f6394) = 0; // force history path, NEVER model path
                    active = nullptr;
                    draw(part, arg);
                    extra = true;
                    ++stat_extra;
                } __finally {
                    active = previous;
                    std::memcpy(reinterpret_cast<void*>(part + 0x98), history, sizeof history);
                    at<int>(0x9f6394) = simple;
                    at<int>(0xa73714) = counter;
                }
            }
        }
    } __finally {
        if (pushed) EntryState::pop();
        _fxrstor(fp_exit);
    }
    return extra;
}
inline void __fastcall dispatch(uintptr_t part, uintptr_t, uint32_t arg) {
    Current current;
    bool allowed = false;
    alignas(16) unsigned char fp[512];
    _fxsave(fp);
    __try {
        allowed = qualify(part, current);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        if (report) report("BLADE13L qualification fault; steady core disabled; native draw retained");
    }
    _fxrstor(fp);
    if (!allowed) {
        original(part, arg);
        return;
    }
    const bool extra = draw_with_core(original, part, arg, current, true);
    // Restore native floating-point state after diagnostics as well.
    _fxsave(fp);
    __try {
        if (report) {
            const DWORD now = GetTickCount(); // Classification counters every 10 s
            if (!stat_tick)
                stat_tick = now;
            else if (now - stat_tick >= 10000) {
                stat_tick = now;
                char s[224];
                std::snprintf(
                    s, sizeof s,
                    "BLADE13M stats good=%lu zero_area=%lu empty=%lu partial=%lu invalid=%lu extra=%lu fill_any=%d",
                    stat_good, stat_zero_area, stat_empty, stat_partial, stat_invalid, stat_extra, int(fill_any));
                report(s);
            }
        }
        if (extra && report) {
            const uintptr_t gob = at<uintptr_t>(part + 0x40), model = at<uintptr_t>(gob + 0x84);
            if (notes.changed(part, model, 1, 0)) {
                char line[256];
                std::snprintf(
                    line, sizeof line,
                    "BLADE13L core_pass part=%p gob=%p reason=zero_area_core history=one_current_sample trails=unchanged",
                    reinterpret_cast<void*>(part), reinterpret_cast<void*>(gob));
                report(line);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    _fxrstor(fp);
}

inline bool install() {
    if (original) return true;
    const uintptr_t site = 0x4a9ea0;
    const unsigned char prologue[] = {0x55, 0x8b, 0xec, 0x81, 0xec, 0xe4, 0x0f, 0, 0};
    const unsigned char selector[] = {0x0f, 0xbf, 0x82, 0xbc, 3, 0, 0, 0x83, 0xf8, 2, 0x0f, 0x8d, 0xf3, 5, 0, 0};
    if (kja_blade13k::original || std::memcmp(reinterpret_cast<void*>(site), prologue, 9) ||
        std::memcmp(reinterpret_cast<void*>(0x4aa035), "\x83\x3d\x94\x63\x9f\x00\x00", 7) ||
        std::memcmp(reinterpret_cast<void*>(0x4aa048), selector, sizeof selector) ||
        std::memcmp(reinterpret_cast<void*>(0x4b05c6), "\x8b\xe5\x5d\xc2\x04\x00", 6) ||
        std::memcmp(reinterpret_cast<void*>(0x4ab9e1), "\xb9\x07\x00\x00\x00\xc1\xe1\x02", 8) ||
        std::memcmp(reinterpret_cast<void*>(0x4af548), "\xba\x07\x00\x00\x00\xc1\xe2\x02", 8) ||
        at<uintptr_t>(0x98af4c + 0x64) != site || at<uintptr_t>(0x98af4c + 0xc) != 0x457510 || !at<uintptr_t>(0x986374))
        return false;
    auto code = static_cast<unsigned char*>(VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!code) return false;
    std::memcpy(code, prologue, 9);
    code[9] = 0xe9;
    const uint32_t back = uint32_t(site + 9 - reinterpret_cast<uintptr_t>(code + 14));
    std::memcpy(code + 10, &back, 4);
    DWORD old_code = 0, old_site = 0, old_iat = 0;
    if (!VirtualProtect(code, 32, PAGE_EXECUTE_READ, &old_code)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    if (!VirtualProtect(reinterpret_cast<void*>(site), 9, PAGE_EXECUTE_READWRITE, &old_site)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    if (!VirtualProtect(reinterpret_cast<void*>(0x986374), 4, PAGE_READWRITE, &old_iat)) {
        DWORD ignored;
        VirtualProtect(reinterpret_cast<void*>(site), 9, old_site, &ignored);
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    vertex_original = at<Vertex>(0x986374);
    original = reinterpret_cast<Draw>(code);
    InterlockedExchangePointer(reinterpret_cast<void* volatile*>(0x986374), reinterpret_cast<void*>(&vertex_dispatch));
    unsigned char jump[9] = {0xe9, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90};
    const uint32_t offset = uint32_t(reinterpret_cast<uintptr_t>(&dispatch) - (site + 5));
    std::memcpy(jump + 1, &offset, 4);
    std::memcpy(reinterpret_cast<void*>(site), jump, 9);
    DWORD ignored;
    VirtualProtect(reinterpret_cast<void*>(site), 9, old_site, &ignored);
    VirtualProtect(reinterpret_cast<void*>(0x986374), 4, old_iat, &ignored);
    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
    return true;
}
inline void configure(bool want, DWORD thread, bool (*qualifier)(uintptr_t), void (*sink)(const char*)) {
    owner_thread = thread;
    player_part = qualifier;
    report = sink;
    const bool ready = !want || install();
    enabled = want && ready;
    if (report) {
        char line[192];
        std::snprintf(
            line, sizeof line,
            "BLADE13L config v001 steady_core=%d ready=%d legacy_model_pass=0 history=one_current_sample conditional=zero_area",
            int(want), int(ready));
        report(line);
        std::snprintf(line, sizeof line, "BLADE13M config v004 fill_any=%d conditional=no_real_core_area stats_s=10",
                      int(fill_any));
        report(line);
    }
}
} // namespace kja_blade13l

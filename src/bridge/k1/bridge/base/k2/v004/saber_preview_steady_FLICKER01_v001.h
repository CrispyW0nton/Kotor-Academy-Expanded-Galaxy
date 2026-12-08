#pragma once
// GP1110 row 33, source only. A GUI inspection has no swing trail. At the existing Gob::RenderParts boundary
// (004B3D80), retain one CURRENT world-pose sample for each PartLightsaber of the open picker's owned Gob. Never touch
// model resources, animation controllers, gameplay sabers or the global saber draw-path setting.
#include "saber_gui_native_SABERGUI02_v001.h"

namespace kja_flicker01 {
namespace n = kja_sabergui_native;
inline bool requested = false, ready = false, disabled = false;
inline DWORD owner_thread = 0;
inline void (*report)(const char*) = nullptr;
inline void note(const char* text) {
    if (report) report(text);
}
inline bool image_contract() {
    // Exact image is checked by the compiled root before configure. These extra read-only pins qualify the vtable and
    // the history offsets used below.
    return n::at<uintptr_t>(n::va(0x98af4c), 0x0c) == n::va(0x457510) &&
           n::at<uintptr_t>(n::va(0x98af4c), 0x64) == n::va(0x4a9ea0) &&
           n::at<uintptr_t>(n::va(0x98af4c), 0x68) == n::va(0x4e01a0) &&
           !std::memcmp(reinterpret_cast<const void*>(n::va(0x457510)), "\x55\x8b\xec\x81\xec\x30\x01\x00", 8) &&
           !std::memcmp(reinterpret_cast<const void*>(n::va(0x4e041f)), "\x8b\x45\xbc\x8d\x8c\x10\xfc\x00\x00\x00",
                        10) &&
           !std::memcmp(reinterpret_cast<const void*>(n::va(0x4e044a)), "\x8d\x84\x0a\x28\x02\x00\x00", 7) &&
           !std::memcmp(reinterpret_cast<const void*>(n::va(0x4e04a3)), "\x8b\x55\xbc\x66\x89\x8a\xbc\x03\x00\x00",
                        10) &&
           !std::memcmp(reinterpret_cast<const void*>(n::va(0x4aa035)), "\x83\x3d\x94\x63\x9f\x00\x00", 7);
}
inline void configure(bool want, DWORD thread, bool exact, void (*sink)(const char*)) {
    requested = want;
    owner_thread = thread;
    report = sink;
    ready = false;
    disabled = false;
    __try {
        if (want && exact && GetCurrentThreadId() == thread) ready = image_contract();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ready = false;
    }
    char b[192];
    std::snprintf(
        b, sizeof b,
        "FLICKER01 config v001 saber01_gui_steady_blade=%d ready=%d scope=picker_owned_gobs history=one_current_sample",
        int(requested), int(ready));
    note(b);
}
struct Sample {
    uintptr_t part = 0;
    float pos[3]{}, q[4]{}, scale = 0, old_angle = 0;
    short old_count = 0;
};
inline bool collect(uintptr_t gob, Sample* samples, int& total) {
    // Validate the complete owned tree before the first write. A visited set also rejects cycles/shared children; staff
    // and converted hilts need not have four parts, so the bounded capacity is 32 rather than an assumed four.
    struct Entry {
        uintptr_t part;
        unsigned depth;
    };
    Entry pending[256]{};
    uintptr_t seen[256]{};
    unsigned todo = 1, visited = 0;
    total = 0;
    pending[0] = {n::at<uintptr_t>(gob, 0x98), 0};
    while (todo) {
        const Entry e = pending[--todo];
        if (!e.part || e.depth > 32 || visited == 256 || n::at<uintptr_t>(e.part, 0x40) != gob) return false;
        for (unsigned i = 0; i < visited; ++i)
            if (seen[i] == e.part) return false;
        seen[visited++] = e.part;
        if (n::at<uintptr_t>(e.part) == n::va(0x98af4c)) {
            if (total == 32) return false;
            Sample& s = samples[total++];
            s.part = e.part;
            s.scale = n::at<float>(e.part, 0x24);
            const short head = n::at<short>(e.part, 0x3b8), tail = n::at<short>(e.part, 0x3ba);
            s.old_count = n::at<short>(e.part, 0x3bc);
            if (head < 0 || head >= 20 || tail < 0 || tail >= 20 || s.old_count < 0 || s.old_count > 20 ||
                !std::isfinite(s.scale) || s.scale < 0.f || s.scale > 8.f)
                return false;
            using World = void(__thiscall*)(uintptr_t, float*, float*);
            reinterpret_cast<World>(n::va(0x457510))(e.part, s.pos, s.q);
            float norm = 0.f;
            for (float c : s.q) {
                if (!std::isfinite(c)) return false;
                norm += c * c;
            }
            for (float c : s.pos)
                if (!std::isfinite(c) || std::fabs(c) > 10000.f) return false;
            if (std::fabs(norm - 1.f) > 0.02f) return false;
            if (s.old_count) {
                const uintptr_t previous = e.part + 0x228 + unsigned((head + 19) % 20) * 16;
                float old_norm = 0.f, dot = 0.f;
                for (unsigned c = 0; c < 4; ++c) {
                    const float v = n::at<float>(previous, c * 4);
                    if (!std::isfinite(v)) return false;
                    old_norm += v * v;
                    dot += v * s.q[c];
                }
                if (old_norm > 0.000001f) {
                    const float cosine = (std::min)(1.f, std::fabs(dot) / std::sqrt(old_norm * norm));
                    s.old_angle = 2.f * std::acos(cosine) * 57.2957795f;
                }
            }
        }
        const unsigned kids = n::at<unsigned>(e.part, 0x34);
        const uintptr_t array = n::at<uintptr_t>(e.part, 0x30);
        if (kids > 128 || kids > 256 - todo || (kids && !array)) return false;
        for (unsigned i = 0; i < kids; ++i) pending[todo++] = {n::at<uintptr_t>(array, i * 4), e.depth + 1};
    }
    return total > 0;
}
inline void write_current(const Sample& s) {
    // UpdateChildren 004E01A0: age +98, pos +FC, WXYZ +228, next/head +3B8, oldest/tail +3BA, count +3BC, last recorded
    // origin +3C0. Head=1, tail=0, count=1 is a real one-entry ring, including head wrap. Setting the last origin
    // prevents the recorder treating our sample as a jump.
    std::memcpy(reinterpret_cast<void*>(s.part + 0xfc), s.pos, sizeof s.pos);
    std::memcpy(reinterpret_cast<void*>(s.part + 0x228), s.q, sizeof s.q);
    std::memcpy(reinterpret_cast<void*>(s.part + 0x3c0), s.pos, sizeof s.pos);
    n::at<float>(s.part, 0x98) = 0.f;
    n::at<short>(s.part, 0x3b8) = 1;
    n::at<short>(s.part, 0x3ba) = 0;
    n::at<short>(s.part, 0x3bc) = 1;
}
struct Stats {
    uintptr_t panel = 0, gob = 0, model = 0;
    unsigned draws = 0, history_draws = 0;
    int min_count = 20, max_count = 0;
    float angle = 0.f, min_scale = 8.f, max_scale = 0.f;
};
inline Stats stats[2]{};
inline void before_parts(uintptr_t gob) {
    // Called inside the compiled root's existing FXSAVE/FXRSTOR pair, before its JA ownership/menu gates: these are GUI
    // Gobs even when no JA world is active.
    if (!ready || disabled || GetCurrentThreadId() != owner_thread || !n::on_thread() || !gob) return;
    __try {
        const auto* panel = n::g_panel;
        if (!panel || panel->closing || !panel->preview || n::at<uint32_t>(panel->panel, n::panel::magic) != n::magic)
            return;
        const int owned = panel->preview->owned();
        if (owned < 1 || owned > 2 || panel->scene.count() != owned + 1) return;
        int slot = 0;
        for (int i = 1; i <= owned; ++i)
            if (panel->scene.model(i) == gob) {
                slot = i;
                break;
            }
        if (!slot || !n::NativeScene::gob_ok(gob)) return;
        Sample samples[32]{};
        int parts = 0;
        if (!collect(gob, samples, parts)) {
            disabled = true;
            note(
                "FLICKER01 preview unsupported part/history contract; steady blade disabled, native drawing continues");
            return;
        }
        Stats& d = stats[slot - 1];
        const uintptr_t model = n::at<uintptr_t>(gob, 0x84);
        if (d.panel != panel->panel || d.gob != gob || d.model != model) {
            d = {};
            d.panel = panel->panel;
            d.gob = gob;
            d.model = model;
        }
        ++d.draws;
        bool history = false;
        for (int i = 0; i < parts; ++i) {
            const Sample& s = samples[i];
            d.min_count = (std::min)(d.min_count, int(s.old_count));
            d.max_count = (std::max)(d.max_count, int(s.old_count));
            d.angle = (std::max)(d.angle, s.old_angle);
            d.min_scale = (std::min)(d.min_scale, s.scale);
            d.max_scale = (std::max)(d.max_scale, s.scale);
            history |= s.old_count > 1;
            write_current(s);
        }
        if (history) ++d.history_draws;
        if (d.draws == 1 || d.draws % 240 == 0) {
            char name[33]{}, b[384];
            if (model) std::memcpy(name, reinterpret_cast<const void*>(model + 8), 32);
            std::snprintf(b, sizeof b,
                          "FLICKER01 preview slot=%d model=%s parts=%d draws=%u old_count=%d..%d history_draws=%u "
                          "old_pose_error_deg=%.3f scale=%.3f..%.3f ring_count=1 animation=unchanged",
                          slot, name, parts, d.draws, d.min_count, d.max_count, d.history_draws, double(d.angle),
                          double(d.min_scale), double(d.max_scale));
            note(b);
            d.min_count = 20;
            d.max_count = 0;
            d.history_draws = 0;
            d.angle = 0;
            d.min_scale = 8;
            d.max_scale = 0;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        disabled = true;
        note("FLICKER01 preview read/write fault; steady blade disabled, native drawing continues");
    }
}
} // namespace kja_flicker01

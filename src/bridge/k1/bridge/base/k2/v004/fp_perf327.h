#pragma once
#include <windows.h>
#include <cstdint>

namespace fp327 {
enum Stage {
    frame_vm,
    camera_prepare,
    body_hide,
    weapon_pose,
    body_clip,
    camera_finish,
    pre_skin_mask,
    fingers,
    draw_mask,
    shadow_mask,
    private_draw,
    hud,
    body_native,
    shadow_native,
    retarget_body,
    skin_select,
    admit_resources,
    hud_subset,
    weapon_axes,
    rig_warm,
    stage_count
};
inline DWORD owner_thread = 0;
inline long long frequency = 0;
inline bool active() {
    return owner_thread && GetCurrentThreadId() == owner_thread;
}
inline long long clock() {
    LARGE_INTEGER t{};
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}
struct Sample {
    long long ticks = 0;
    unsigned calls = 0;
};
struct Window {
    Sample stages[stage_count]{};
    unsigned frames = 0, fp_frames = 0, world_draws = 0, shadow_passes = 0, private_draws = 0;
    bool mixed = false;
    unsigned changed = 0, entries = 0, slow_entries = 0, entry_frame = 0, worst_frame = 0;
    long long entry_peak = 0;
    bool worst_first = false;
    long long worst = 0;
};
inline Window window{};
inline long long start = 0, previous = 0;
inline bool camera_first = false;
inline int committed_view = -1, previous_view = -1;
inline unsigned first_actor = 0, first_revision = 0;
inline uintptr_t first_model = 0;
inline void configure(const wchar_t* ini) {
    if (!GetPrivateProfileIntW(L"kja", L"fp_perf327_trace", 0, ini)) return;
    LARGE_INTEGER f{};
    if (QueryPerformanceFrequency(&f) && f.QuadPart > 0) {
        frequency = f.QuadPart;
        owner_thread = GetCurrentThreadId();
    }
}
struct Timer {
    Stage stage;
    long long from;
    ~Timer() {
        auto& s = window.stages[stage];
        s.ticks += clock() - from;
        ++s.calls;
    }
};
template <class F> inline decltype(auto) timed(Stage stage, F&& call) {
    if (!active()) return call();
    Timer timer{stage, clock()};
    return call();
}
inline bool edge(long long now, unsigned actor, unsigned revision, uintptr_t model, unsigned closing = 0) {
    const int view = int(committed_view == 1);
    committed_view = -1;
    if (!previous) {
        start = previous = now;
        previous_view = view;
        camera_first = false;
        return false;
    }
    const auto elapsed = now - previous;
    if (previous_view == 0 && view == 1) {
        ++window.entries;
        window.slow_entries += elapsed * 100 >= frequency * 3;
        if (elapsed > window.entry_peak) {
            window.entry_peak = elapsed;
            window.entry_frame = closing - 1;
        }
    }
    previous_view = view;
    if (elapsed > window.worst) {
        window.worst_frame = closing - 1;
        window.worst_first = view == 1;
    }
    if (!window.frames) {
        first_actor = actor;
        first_revision = revision;
        first_model = model;
    }
    window.changed |= unsigned(first_actor != actor) | (unsigned(first_revision != revision) << 1) |
                      (unsigned(first_model != model) << 2);
    window.mixed |= first_actor != actor || first_revision != revision || first_model != model;
    ++window.frames;
    window.fp_frames += camera_first;
    camera_first = false;
    if (now - previous > window.worst) window.worst = now - previous;
    previous = now;
    return now - start >= frequency;
}
inline double ms(long long ticks) {
    return 1000.0 * double(ticks) / double(frequency);
}
inline unsigned name_hash(const char* name) {
    unsigned h = 2166136261u;
    while (*name) h = (h ^ static_cast<unsigned char>(*name++)) * 16777619u;
    return h;
}
struct Bracket {
    uintptr_t bp = 0;
    long long begin = 0;
};
inline Bracket body_pass[2]{};
inline void begin_body(uintptr_t bp, bool shadow) {
    auto& pass = body_pass[shadow];
    if (shadow)
        ++window.shadow_passes;
    else
        ++window.world_draws;
    if (!pass.bp) pass = {bp, clock()};
}
inline void end_body(uintptr_t bp, bool shadow) {
    auto& pass = body_pass[shadow];
    if (bp && pass.bp == bp) {
        auto& s = window.stages[shadow ? shadow_native : body_native];
        s.ticks += clock() - pass.begin;
        ++s.calls;
        pass = {};
    }
}
// Optional renderer witness. Hold a reference while calling the export. The stock renderer's interval counters keep
// their independent reset.
inline bool renderer_delta(unsigned& draws, unsigned& verts, unsigned& indices) {
    using Read = void(__cdecl*)(unsigned*);
    static unsigned prev[3]{};
    static HMODULE last = nullptr;
    HMODULE mod = nullptr;
    if (!GetModuleHandleExW(0, L"renderer-diligent-k2.dll", &mod)) {
        last = nullptr;
        return false;
    }
    auto read = reinterpret_cast<Read>(GetProcAddress(mod, "KjaReadFp327DrawCounts"));
    unsigned cur[3]{};
    if (read) read(cur);
    const bool valid = read && last == mod;
    if (valid) {
        draws = cur[0] - prev[0];
        verts = cur[1] - prev[1];
        indices = cur[2] - prev[2];
    }
    for (unsigned i = 0; i < 3; ++i) prev[i] = cur[i];
    last = read ? mod : nullptr;
    FreeLibrary(mod);
    return valid;
}
}

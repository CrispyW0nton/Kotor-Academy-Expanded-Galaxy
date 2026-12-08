#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include "settings_GUI03_v001.h"
// Exact retail VA evidence: research/gui03_v001. No GUI/TLK file is changed.
namespace kja_gui03 {
#ifndef KJA_GUI03_TEST_BIAS
#define KJA_GUI03_TEST_BIAS 0
#endif
constexpr uintptr_t va(uintptr_t a) {
    return a + KJA_GUI03_TEST_BIAS;
}
constexpr uintptr_t panel_vt = va(0x9a8ee4), checkbox_vt = va(0x9a1954);
constexpr uintptr_t load_site = va(0x8e0145), destroy_site = va(0x8e0a60);
inline DWORD thread = 0;
inline bool installed = false, faulted = false;
inline bool (*read_live)() = nullptr;
inline bool (*toggle)() = nullptr;
inline void (*report)(const char*) = nullptr;
inline void (*extra_load)(uintptr_t) = nullptr;
inline uintptr_t (*extra_find)(uintptr_t) = nullptr;
inline void (*extra_tick)(uintptr_t) =
    nullptr; // A second owned Gameplay row, bound after GUI03's (camera_distance_native_DUELCAM13O_v001.h)
// Exclusive clone page. False means the untouched 13o.1 path.
inline bool (*page_load)(uintptr_t) = nullptr;
inline bool (*page_tick)(uintptr_t) = nullptr;
inline bool (*page_destroy)(uintptr_t, bool) = nullptr;
inline void (*page_ready)(uintptr_t) = nullptr;
inline void note(const char* s) {
    if (report) report(s);
}
template <class T> inline T& field(uintptr_t p, unsigned o) {
    return *reinterpret_cast<T*>(p + o);
}
struct ExoString {
    const char* p;
    uint32_t n;
};
static_assert(sizeof(ExoString) == 8, "retail GUI ABI is x86");
inline Rect rect(uintptr_t p) {
    return field<Rect>(p, 4);
}
inline void place(uintptr_t p, Rect r) {
    reinterpret_cast<void(__thiscall*)(uintptr_t, const Rect*)>(field<uintptr_t>(field<uintptr_t>(p, 0), 4))(p, &r);
}
inline void set_text(uintptr_t params, const char* s) {
    ExoString v{s, uint32_t(strlen(s) + 1)};
    reinterpret_cast<void(__thiscall*)(uintptr_t, const ExoString*)>(va(0x416e30))(params, &v);
}
inline void __fastcall clicked(uintptr_t, uintptr_t, uintptr_t);
inline void __fastcall focused(uintptr_t, uintptr_t, uintptr_t);
inline bool member(uintptr_t p, uintptr_t c) {
    if (!c || field<uintptr_t>(c, 0x38) != p || field<uintptr_t>(c, 0x18)) return false;
    const int id = field<int>(c, 0x54), n = field<int>(p, 0x28);
    const auto list = field<uintptr_t>(p, 0x24);
    return id >= 0 && id < n && n <= 128 && list && field<uintptr_t>(list, id * 4) == c;
}
inline bool handler_is(uintptr_t c, int event, uintptr_t p, uintptr_t h) {
    uintptr_t owner = 0, handler = 0;
    reinterpret_cast<int(__thiscall*)(uintptr_t, int, uintptr_t*, uintptr_t*)>(va(0x418bb0))(c, event, &owner,
                                                                                             &handler);
    return owner == p && handler == h;
}
inline bool owned(uintptr_t c, uintptr_t p) {
    return c && field<uintptr_t>(c, 0) == checkbox_vt && member(p, c) &&
           handler_is(c, 0x27, p, reinterpret_cast<uintptr_t>(&clicked));
}
inline uintptr_t find(uintptr_t p) {
    const int n = field<int>(p, 0x28);
    const auto list = field<uintptr_t>(p, 0x24);
    if (n < 1 || n > 128 || !list) return 0;
    for (int i = 0; i < n; ++i) {
        auto c = field<uintptr_t>(list, i * 4);
        if (owned(c, p)) return c;
    }
    return 0;
}
inline void checked(uintptr_t c) {
    auto& flags = field<uint32_t>(c, 0x1d4);
    flags = (flags & ~1u) | (read_live() ? 1u : 0u);
}
inline void refresh(uintptr_t p) {
    auto c = find(p);
    if (c) checked(c);
}
inline bool callback_ok(uintptr_t p, uintptr_t c) {
    return installed && !faulted && GetCurrentThreadId() == thread && field<uintptr_t>(p, 0) == panel_vt &&
           owned(c, p) && field<int>(c, 0x50) != 0;
}
inline void __fastcall clicked(uintptr_t p, uintptr_t, uintptr_t c) {
    if (GetCurrentThreadId() != thread || faulted) return;
    __try {
        if (!callback_ok(p, c)) return;
        const int event = field<int>(c, 0x4c);
        if (event != 0x27 && event != 0x2d) return;
        toggle();
        checked(c); // undo native speculative check on failed INI write
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        note("GUI03 click fault; control disabled");
    }
}
inline void show_description(uintptr_t p) {
    // Same label/list path as 008E1410, replacing only its TLK lookup with inline text.
    set_text(p + 0x158, description);
    reinterpret_cast<void(__thiscall*)(uintptr_t)>(va(0x41d290))(p + 0x2f8);
    Rect r = rect(p + 0x68);
    int height =
        reinterpret_cast<int(__thiscall*)(uintptr_t)>(field<uintptr_t>(field<uintptr_t>(p, 0x140), 8))(p + 0x140);
    float scale = reinterpret_cast<float(__cdecl*)()>(va(0x479ab0))();
    if (height <= 0 || height > 16384 || !(scale > 0 && scale < 32)) return;
    r.h = int(float(height) * scale);
    place(p + 0x68, r);
    uintptr_t label = p + 0x68;
    reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t*, int, int, int, int)>(va(0x41fd90))(p + 0x2f8, &label, 1,
                                                                                                 0, 0, 0);
    reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t, int)>(va(0x41e9a0))(p + 0x2f8, label, 0);
}
inline void __fastcall focused(uintptr_t p, uintptr_t, uintptr_t c) {
    if (GetCurrentThreadId() != thread || faulted) return;
    __try {
        if (callback_ok(p, c) && field<int>(c, 0x4c) == 0) show_description(p);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        note("GUI03 description fault; control disabled");
    }
}
inline void reg(uintptr_t c, int e, uintptr_t p, uintptr_t h) {
    reinterpret_cast<void(__thiscall*)(uintptr_t, int, uintptr_t, uintptr_t)>(va(0x418af0))(c, e, p, h);
}
inline void destroy_control(uintptr_t c) {
    reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(field<uintptr_t>(field<uintptr_t>(c, 0), 0))(c, 1);
}
struct Edit {
    uintptr_t c;
    Rect before, after;
};
inline bool plan(uintptr_t p, Edit (&edits)[9], Rect& added) {
    // Embedded members identify native semantic rows even if mod IDs/order differ.
    const unsigned offsets[7] = {0xd28, 0x1298, 0x1560, 0x1828, 0x1af0, 0x1db8, 0x2080};
    const uintptr_t box = p + 0x2a2c, donor = p + 0x2080;
    if (!member(p, box) || !member(p, donor) || !member(p, p + 0xb58) || !member(p, p + 0x2f8) ||
        field<uintptr_t>(donor, 0) != checkbox_vt)
        return false;
    for (int i = 0; i < 7; ++i) {
        auto c = p + offsets[i];
        if (!member(p, c) || !(field<unsigned>(c, 0x48) & 2)) return false;
        if (i && field<uintptr_t>(c, 0) != checkbox_vt) return false;
        edits[i] = {c, rect(c), rect(c)};
    }
    std::sort(edits, edits + 7, [](const Edit& a, const Edit& b) { return a.before.y < b.before.y; });
    Rect before[7]{}, rows[8]{};
    for (int i = 0; i < 7; ++i) before[i] = edits[i].before;
    Rect area = rect(box);
    // Stock LBL_BAR2 overlaps the background's top five pixels. It is a separate decoration, not free list space; honor
    // the resolved mod extent.
    if (!member(p, p + 0x279c)) return false;
    const Rect separator = rect(p + 0x279c);
    if (overlaps(area, separator) && separator.y <= area.y) {
        const int bottom = area.y + area.h;
        area.y = separator.y + separator.h;
        area.h = bottom - area.y;
    }
    // Controls are panel-local. The panel itself may have a screen-space origin.
    const Rect bounds{0, 0, field<int>(p, 0xc), field<int>(p, 0x10)};
    if (!layout(bounds, area, before, rect(donor), rows)) return false;
    added = rows[7];
    int dy = 0;
    for (int i = 0; i < 7; ++i) {
        edits[i].after = rows[i];
        if (edits[i].c == p + 0xd28) dy = rows[i].y - edits[i].before.y;
    }
    for (int i = 0; i < 2; ++i) {
        auto c = p + (i ? 0xef8 : 0x10c8);
        if (!member(p, c)) return false;
        edits[7 + i] = {c, rect(c), rect(c)};
        edits[7 + i].after.y += dy;
        if (!contains(bounds, edits[7 + i].after)) return false;
    }
    // Preserve all other controls: no overlap with any visible unrelated control.
    const int n = field<int>(p, 0x28);
    auto list = field<uintptr_t>(p, 0x24);
    for (int i = 0; i < n; ++i) {
        auto c = field<uintptr_t>(list, i * 4);
        if (!c || c == box || !(field<unsigned>(c, 0x48) & 2)) continue;
        bool changed = false;
        for (const auto& e : edits)
            if (c == e.c) changed = true;
        if (changed) continue;
        if (!valid(rect(c))) return false;
        for (const auto& row : rows)
            if (overlaps(row, rect(c))) return false;
    }
    return true;
}
inline void bind_extra(uintptr_t p) {
    uintptr_t made = 0;
    bool constructed = false;
    int original_count = 0, placed = 0;
    Edit edits[9]{};
    Rect added{};
    __try {
        if (faulted || GetCurrentThreadId() != thread || field<uintptr_t>(p, 0) != panel_vt ||
            !field<uintptr_t>(p, 0x30))
            return;
        if (find(p)) return;
        original_count = field<int>(p, 0x28);
        if (original_count < 19 || original_count >= 128 || !plan(p, edits, added)) {
            note("GUI03 layout qualification refused; native panel preserved");
            return;
        }
        made = reinterpret_cast<uintptr_t(__cdecl*)(size_t)>(va(0x919723))(0x2c8);
        if (!made) {
            note("GUI03 checkbox allocation failed");
            return;
        }
        reinterpret_cast<void(__thiscall*)(uintptr_t)>(va(0x41a330))(made);
        constructed = true;
        field<uintptr_t>(made, 0) = checkbox_vt;
        ExoString tag{"CB_DISABLEMOVE", 15};
        // Deep native clone from the SAME already-resolved in-memory GFF node. Independent material/text/handler
        // ownership, never memcpy a C++ object.
        reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t, const ExoString*, int, int)>(va(0x40f620))(p, made,
                                                                                                            &tag, 0, 1);
        if (field<int>(made, 0x54) != field<int>(p + 0x2080, 0x54) || !valid(rect(made)) ||
            field<uintptr_t>(made, 0x18)) {
            note("GUI03 native checkbox resource unavailable");
            constructed = false;
            destroy_control(made);
            return;
        }
        field<int>(made, 0x54) = original_count;
        field<int>(made, 0x5c) = -1;
        set_text(made + 0x178, title);
        place(made, added);
        checked(made);
        // Keep native toggle hit semantics (unlike GUI01 push buttons).
        reg(made, 0x27, p, reinterpret_cast<uintptr_t>(&clicked));
        reg(made, 0x2d, p, reinterpret_cast<uintptr_t>(&clicked));
        reg(made, 0, p, reinterpret_cast<uintptr_t>(&focused));
        if (!handler_is(made, 0x27, p, reinterpret_cast<uintptr_t>(&clicked)) ||
            !handler_is(made, 0x2d, p, reinterpret_cast<uintptr_t>(&clicked)) ||
            !handler_is(made, 0, p, reinterpret_cast<uintptr_t>(&focused))) {
            constructed = false;
            destroy_control(made);
            return;
        }
        // Clone navigation refers to IDs until native EndLoad resolves them.
        field<int>(made, 0x64) = field<int>(edits[6].c, 0x54);
        field<int>(made, 0x6c) = field<int>(p + 0xb58, 0x54); // down: Mouse Settings
        field<int>(made, 0x60) = field<int>(made, 0x68) = -1;
        for (auto& e : edits) {
            ++placed;
            place(e.c, e.after);
        }
        reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t)>(va(0x40fd80))(p, made);
        if (field<int>(p, 0x28) != original_count + 1 || !owned(made, p)) RaiseException(0xe0420301, 0, 0, nullptr);
        // Reciprocal navigation only after all fallible binding/layout work.
        field<int>(edits[6].c, 0x6c) = original_count;
        field<int>(p + 0xb58, 0x64) = original_count;
        note("GUI03 Gameplay checkbox bound (1); native resource clone; inside list");
        return;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        note("GUI03 binding fault; rolling back owned changes");
    }
    __try {
        if (original_count > 0) {
            const int n = field<int>(p, 0x28);
            auto list = field<uintptr_t>(p, 0x24);
            if (n == original_count + 1 && field<uintptr_t>(list, original_count * 4) == made) {
                field<uintptr_t>(list, original_count * 4) = 0;
                field<int>(p, 0x28) = original_count;
            } else if (n != original_count)
                return;
        }
        for (int i = 0; i < placed; ++i) place(edits[i].c, edits[i].before);
        if (constructed) destroy_control(made);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        note("GUI03 rollback fault; further injection disabled");
    }
}
inline void __fastcall finish_load(uintptr_t p, uintptr_t) {
    if (!page_load || !page_load(p)) {
        bind_extra(p);
        if (extra_load) extra_load(p);
    }
    reinterpret_cast<void(__thiscall*)(uintptr_t)>(va(0x40f5a0))(p);
    if (page_ready) page_ready(p);
}
inline LONG trace_destroy_exception(uintptr_t panel, const char* phase, int clone,
                                    const EXCEPTION_POINTERS* exception) {
    const auto& record = *exception->ExceptionRecord;
    char message[200];
    sprintf_s(message, "OPTIONEXIT162 exception phase=%s panel=%p clone=%d code=%08lX ip=%p", phase,
              reinterpret_cast<void*>(panel), clone, record.ExceptionCode, record.ExceptionAddress);
    note(message);
    return EXCEPTION_CONTINUE_SEARCH;
}
inline void __fastcall finish_destroy(uintptr_t p, uintptr_t) {
    // The derived Gameplay destructor has already run its embedded control destructors.
    if (page_destroy && page_destroy(p, false)) {
        __try {
            reinterpret_cast<void(__thiscall*)(uintptr_t)>(va(0x40e860))(p);
        } __except (trace_destroy_exception(p, "native_base", -1, GetExceptionInformation())) {}
        page_destroy(p, true);
        return;
    }
    uintptr_t victim = 0, victim2 = 0;
    __try {
        if (GetCurrentThreadId() == thread) victim = find(p);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        note("GUI03 cleanup lookup fault");
    }
    if (extra_find) victim2 = extra_find(p); // Our row, looked up before base removal like GUI03's (own fault guard)
    // Base removal can dispatch focus callbacks: allocation stays alive through it.
    reinterpret_cast<void(__thiscall*)(uintptr_t)>(va(0x40e860))(p);
    __try {
        if (victim) destroy_control(victim);
        if (victim2) destroy_control(victim2);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        note("GUI03 checkbox destruction fault");
    }
}
inline bool install(DWORD tid) {
    if (installed) return true;
    if (!read_live || !toggle || GetCurrentThreadId() != tid) return false;
    __try {
        if (memcmp(reinterpret_cast<void*>(load_site), "\xe8\x56\xf4\xb2\xff", 5) ||
            memcmp(reinterpret_cast<void*>(destroy_site), "\xe8\xfb\xdd\xb2\xff", 5))
            return false;
        DWORD old = 0;
        if (!VirtualProtect(reinterpret_cast<void*>(va(0x8e0000)), 0x1000, PAGE_EXECUTE_READWRITE, &old)) return false;
        thread = tid;
        uint32_t l = uint32_t(reinterpret_cast<uintptr_t>(&finish_load) - load_site - 5),
                 d = uint32_t(reinterpret_cast<uintptr_t>(&finish_destroy) - destroy_site - 5);
        memcpy(reinterpret_cast<void*>(load_site + 1), &l, 4);
        memcpy(reinterpret_cast<void*>(destroy_site + 1), &d, 4);
        DWORD ignored;
        VirtualProtect(reinterpret_cast<void*>(va(0x8e0000)), 0x1000, old, &ignored);
        FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(va(0x8e0000)), 0x1000);
        installed = true;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
inline void tick() {
    if (!installed || GetCurrentThreadId() != thread) return;
    __try {
        auto a = field<uintptr_t>(va(0xa1b4a4), 0);
        if (!a) return;
        auto c = field<uintptr_t>(a, 4);
        if (!c) return;
        auto ci = field<uintptr_t>(c, 4);
        if (!ci) return;
        auto gm = field<uintptr_t>(ci, 0x274);
        if (!gm) return;
        int n = field<int>(gm, 0x8c);
        auto list = field<uintptr_t>(gm, 0x88);
        if (n < 0 || n > 128 || !list) return;
        for (int i = 0; i < n; ++i) {
            auto p = field<uintptr_t>(list, i * 4);
            if (!p || field<uintptr_t>(p, 0) != panel_vt) continue;
            if (page_tick && page_tick(p)) continue;   // OPTMENU13P owns this presentation page
            if (extra_tick && !faulted) extra_tick(p); // Our row's label/check (own fault guard)
            auto checkbox = find(p);
            if (!checkbox) continue;
            if (faulted)
                field<unsigned>(checkbox, 0x48) &= ~2u;
            else
                checked(checkbox);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        note("GUI03 refresh fault");
    }
}
}

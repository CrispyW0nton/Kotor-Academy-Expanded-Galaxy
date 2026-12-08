#pragma once
// Native adapter for the holster core (K2 retail x86 only).
//  name tag "kja_holster01" at Gob+0x64), and a read-only world-pose receipt helper (Part world pose 0x457510 behind
//  MESHCOLL01's code-byte guard) for the one-shot live check that the root Part TRS is honoured.
//  Our own weapon Gob from the factory 0x462320 behind SABER01's code-byte guard (kja_saber01_native::gob_bytes, exact
//  image SHA, game thread only), attached at a body node with CAurBehaviorAttach 0x461670 + scene add 0x46d440 (the SABER01
//  GobOps sequence), root Part TRS at part+8 (xyz) / part+0x14 (wxyz), released with SABER01's three cleanup phases
//  (detach 0x461670(gob,0,0,0), scene removal 0x46d440(gob,0), deleting destructor 0x459d00(gob,1)). A native fault latches
//  the context: an uncertain delete is never retried.
//
//  Part of the KJA adaptation of the kjk engine's holster system (https://github.com/kjk-engine/kjk, commit
//  878bf7c8bce11700118254d05a537e94ab37af14), used with permission of the kjk contributors. The notice below applies to the
//  adapted portions; the native seams are KJA's own.
//
//  MIT License
//
//  Permission is hereby granted, free of charge, to any person obtaining a copy
//  of this software and associated documentation files (the "Software"), to deal
//  in the Software without restriction, including without limitation the rights
//  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
//  copies of the Software, and to permit persons to whom the Software is
//  furnished to do so, subject to the following conditions:
//
//  The above copyright notice and this permission notice shall be included in all
//  copies or substantial portions of the Software.
//
//  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
//  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
//  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
//  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
//  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
//  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
//  SOFTWARE.
#include <cstdint>
#include <cstring>
#include <windows.h>
#include "holster_core_HOLSTER01_v002.h"
#include "first_person_core_FPV01_v002.h"
#include "holster_sockets_HOLSTER01_v002.h"
#include "saber_bind_SABER01_v008.h"
#include "saber_preview_SABER01_v008.h"
#if !defined(KJA_SABER01_NATIVE) || !defined(_M_IX86)
#error "HOLSTER01 native adapter needs the SABER01 native seams (x86 retail)"
#endif
namespace kja_holster01_native {
namespace hc = kja_holster01;
inline kja_saber01_native::Context context; // configured once by holster01_configure (thread + measured image SHA)
inline bool guard() {
    return kja_saber01_native::gob_bytes(context);
}
inline bool gob_vtable(uintptr_t g) {
    if (!g) return false;
    __try {
        return *reinterpret_cast<uintptr_t*>(g) == 0x98b5cc;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// A body Gob subclass must still resolve FindPart / Attach to the qualified Gob functions.
inline bool body_ok(uintptr_t g) {
    if (!g) return false;
    __try {
        if (*reinterpret_cast<uintptr_t*>(g) == 0x98b5cc) return true;
        const auto vt = *reinterpret_cast<uintptr_t*>(g);
        return vt && *reinterpret_cast<uintptr_t*>(vt + 0x10c) == 0x4587f0 &&
               *reinterpret_cast<uintptr_t*>(vt + 0x50) == 0x461670;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool model_name(uintptr_t g, char (&out)[33]) {
    out[0] = 0;
    __try {
        const uintptr_t m = *reinterpret_cast<uintptr_t*>(g + 0x84);
        if (!m) return false;
        std::memcpy(out, reinterpret_cast<const void*>(m + 8), 32);
        out[32] = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out[0] = 0;
        return false;
    }
    return out[0] != 0;
}
using GetName = const char*(__thiscall*)(uintptr_t);
// The body's attachment graph (handler 0x5045e0 entries at +0x1BC/+0x1C0, behaviour +0x10 child / +0x14 parent / +0x18
// attach Part, Part+4 Node -> 0x44b350 name), the FPV01 graph rules with parent indices and hook names kept.
struct Graph {
    static constexpr unsigned capacity = 64;
    uintptr_t gob[capacity]{};
    int parent[capacity]{};
    char hook[capacity][33]{};
    unsigned count = 0;
    int find(uintptr_t g) const {
        for (unsigned i = 0; i < count; ++i)
            if (gob[i] == g) return int(i);
        return -1;
    }
    // Direct child of the body at `name` (rhand / lhand), excluding `skip_a` / `skip_b` (our own holster Gobs).
    int body_child(const char* name, uintptr_t skip_a, uintptr_t skip_b) const {
        for (unsigned i = 1; i < count; ++i)
            if (parent[i] == 0 && gob[i] != skip_a && gob[i] != skip_b && hc::ieq(hook[i], name)) return int(i);
        return -1;
    }
    int child_at(int parent_index, const char* name) const {
        for (unsigned i = 1; i < count; ++i)
            if (parent[i] == parent_index && hc::ieq(hook[i], name)) return int(i);
        return -1;
    }
    bool in_subtree(unsigned i, unsigned root) const {
        for (int at = int(i), guard = 0; at >= 0 && guard < int(capacity); at = parent[at], ++guard)
            if (unsigned(at) == root) return true;
        return false;
    }
};
inline bool graph_raw(uintptr_t body, Graph& g) {
    g.count = 0;
    if (!body) return false;
    g.gob[0] = body;
    g.parent[0] = -1;
    g.hook[0][0] = 0;
    g.count = 1;
    for (unsigned at = 0; at < g.count; ++at) {
        const auto par = g.gob[at];
        const auto entries = *reinterpret_cast<uintptr_t*>(par + 0x1bc);
        const int n = *reinterpret_cast<int*>(par + 0x1c0);
        if (n < 0 || n > 512 || (n && !entries)) return false;
        for (int i = 0; i < n; ++i) {
            const auto e = *reinterpret_cast<uintptr_t*>(entries + i * 4);
            if (!e || *reinterpret_cast<uintptr_t*>(e + 0x20) != 0x5045e0) continue;
            const auto b = *reinterpret_cast<uintptr_t*>(e + 0x24);
            if (!b || *reinterpret_cast<uintptr_t*>(b + 0x14) != par) return false;
            const auto ap = *reinterpret_cast<uintptr_t*>(b + 0x18);
            if (!ap || *reinterpret_cast<uintptr_t*>(ap + 0x40) != par) return false;
            const auto node = *reinterpret_cast<uintptr_t*>(ap + 4);
            if (!node) return false;
            const char* name = reinterpret_cast<GetName>(0x44b350)(node);
            if (!name) return false;
            const auto child = *reinterpret_cast<uintptr_t*>(b + 0x10);
            if (!child) return false;
            if (g.find(child) >= 0 || g.count == Graph::capacity)
                return false; // cycles / overflow: never act on a partial graph
            const unsigned slot = g.count++;
            g.gob[slot] = child;
            g.parent[slot] = int(at);
            strncpy_s(g.hook[slot], name, _TRUNCATE);
        }
    }
    return true;
}
inline bool graph(uintptr_t body, Graph& g) {
    __try {
        return graph_raw(body, g);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g.count = 0;
        return false;
    }
}
// Root identity of a Gob (FPV01's Root rule: root Part at +0x98 owned by the Gob, its Node, visibility byte at
// Part+0x2C).
inline kja_fpv01::Root root(uintptr_t g) {
    kja_fpv01::Root r{};
    __try {
        r.gob = g;
        r.model = *reinterpret_cast<uintptr_t*>(g + 0x84);
        r.part = *reinterpret_cast<uintptr_t*>(g + 0x98);
        if (!r.part || *reinterpret_cast<uintptr_t*>(r.part + 0x40) != g) return {};
        r.node = *reinterpret_cast<uintptr_t*>(r.part + 4);
        r.visible = *reinterpret_cast<uint8_t*>(r.part + 0x2c);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {};
    }
    return r;
}
// The installed lightsabers are a blade-only weapon model whose "ref_hilt" reference node carries the hilt model as a
// child Gob (13l log: w_Lghtsbr_001 -> lghtsbr_blue at ref_hilt). The holster Gob is that hilt model, placed by the
// stow socket composed with ref_hilt's transform in the weapon model (the hand Gob's Part locals from ref_hilt up to,
// not including, its root Part).
inline bool part_named_raw(uintptr_t part, const char* name, int depth, uintptr_t& out) {
    if (!part || depth > 64) return false;
    const uintptr_t node = *reinterpret_cast<uintptr_t*>(part + 4);
    if (node) {
        const char* n = reinterpret_cast<GetName>(0x44b350)(node);
        if (n && hc::ieq(n, name)) {
            out = part;
            return true;
        }
    }
    const uint32_t kids = *reinterpret_cast<uint32_t*>(part + 0x34);
    const uintptr_t arr = *reinterpret_cast<uintptr_t*>(part + 0x30);
    if (kids > 128 || (kids && !arr)) return false;
    for (uint32_t i = 0; i < kids; ++i)
        if (part_named_raw(*reinterpret_cast<uintptr_t*>(arr + i * 4), name, depth + 1, out)) return true;
    return false;
}
inline bool ref_chain(uintptr_t gob, const char* node, hc::TRS& out) {
    out = hc::TRS{};
    __try {
        const uintptr_t root = *reinterpret_cast<uintptr_t*>(gob + 0x98);
        if (!root || *reinterpret_cast<uintptr_t*>(root + 0x40) != gob) return false;
        uintptr_t part = 0;
        if (!part_named_raw(root, node, 0, part) || !part || part == root) return false;
        for (int guard = 0; part && part != root && guard < 64; ++guard) {
            const float* p = reinterpret_cast<const float*>(part + 8);
            const float* q = reinterpret_cast<const float*>(part + 0x14);
            for (int i = 0; i < 3; ++i)
                if (!(p[i] == p[i]) || p[i] > 10.f || p[i] < -10.f) return false;
            const hc::TRS local{{p[0], p[1], p[2]}, hc::unit(hc::Q{q[0], q[1], q[2], q[3]})};
            out = hc::compose(local, out);
            part = *reinterpret_cast<uintptr_t*>(part + 0x3c);
        }
        return part == root;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out = hc::TRS{};
        return false;
    }
}
// World position of a Part (Part world pose 0x457510, the call MESHCOLL01 makes, behind the same 9 code bytes).
// Read-only.
inline bool world_pos(uintptr_t part, float (&p)[3]) {
    __try {
        if (!part ||
            std::memcmp(reinterpret_cast<const void*>(0x457510), "\x55\x8b\xec\x81\xec\x30\x01\x00\x00", 9) != 0)
            return false;
        float q[4]{};
        reinterpret_cast<void(__thiscall*)(uintptr_t, float*, float*)>(0x457510)(part, p, q);
        for (float v : p)
            if (!(v == v) || v > 100000.f || v < -100000.f) return false;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct IO {
    unsigned faults = 0;
    // Identity of every Gob this IO created and has not disposed or dropped (at most 2 live; 4 slots).
    struct Ident {
        uintptr_t gob = 0, part = 0, model = 0;
        bool tag = false;
    };
    Ident ident[4]{};
    unsigned tagged = 0, untagged = 0;
    static bool tag_raw(uintptr_t g) {
        return std::memcmp(reinterpret_cast<const void*>(g + 0x64), "kja_holster01", 14) == 0;
    }
    void remember(uintptr_t g) {
        Ident id{};
        id.gob = g;
        __try {
            id.model = *reinterpret_cast<uintptr_t*>(g + 0x84);
            id.part = *reinterpret_cast<uintptr_t*>(g + 0x98);
            id.tag = tag_raw(g);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            id.part = 0;
        }
        if (id.tag)
            ++tagged;
        else
            ++untagged;
        unsigned at = 4;
        for (unsigned i = 0; i < 4; ++i)
            if (ident[i].gob == g || (!ident[i].gob && at == 4)) at = i;
        if (at == 4) at = 0;
        ident[at] = id;
    }
    void drop(uintptr_t g) {
        for (auto& id : ident)
            if (g && id.gob == g) id = Ident{};
    }
    // Read-only: is `g` still the Gob we created (same root Part and model; same name tag when it had one)?
    bool ours(uintptr_t g) {
        if (!g) return false;
        for (const auto& id : ident)
            if (id.gob == g) {
                if (!id.part) return false;
                __try {
                    return *reinterpret_cast<uintptr_t*>(g + 0x98) == id.part &&
                           *reinterpret_cast<uintptr_t*>(id.part + 0x40) == g &&
                           *reinterpret_cast<uintptr_t*>(g + 0x84) == id.model && (!id.tag || tag_raw(g));
                } __except (EXCEPTION_EXECUTE_HANDLER) {
                    return false;
                }
            }
        return false;
    }
    bool hook_exists(uintptr_t body, const char* hook) {
        if (!guard() || !hook) return false;
        __try {
            return body_ok(body) &&
                   reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, const char*)>(0x4587f0)(body, hook) != 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            context.faulted = true;
            ++faults;
            return false;
        }
    }
    uintptr_t create(const char* model) {
        if (!guard() || !hc::resref_ok(model)) return 0;
        __try {
            const auto g = reinterpret_cast<uintptr_t(__cdecl*)(const char*, const char*, int, int)>(0x462320)(
                model, "kja_holster01", 0, 0);
            if (!gob_vtable(g)) return 0;
            remember(g);
            return g;
        } // a non-Gob result is refused (never attached; leaked rather than guessed at)
        __except (EXCEPTION_EXECUTE_HANDLER) {
            context.faulted = true;
            ++faults;
            return 0;
        }
    }
    bool attach(uintptr_t child, uintptr_t body, const char* hook) {
        if (!guard()) return false;
        __try {
            if (!gob_vtable(child) || !body_ok(body)) return false;
            if (!reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, const char*)>(0x4587f0)(body, hook)) return false;
            const auto behaviour = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uintptr_t, const char*, int)>(
                0x461670)(child, body, hook, 0);
            if (!behaviour || *reinterpret_cast<uintptr_t*>(child + 0x1b4) != behaviour) return false;
            const auto scene = *reinterpret_cast<uintptr_t*>(body + 0x94);
            if (!scene) return false;
            if (!reinterpret_cast<int(__thiscall*)(uintptr_t, uintptr_t)>(0x46d440)(child, scene)) return false;
            // Only the private newly attached Gob is eligible. The same method is qualified by DISM04 for native shadow
            // casters in both hosted campaigns.
            const auto vt = *reinterpret_cast<const uintptr_t*>(child);
            const auto on = *reinterpret_cast<const uintptr_t*>(vt + 0xc0);
            if (on == 0x459870) reinterpret_cast<void(__thiscall*)(uintptr_t)>(on)(child);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            context.faulted = true;
            ++faults;
            return false;
        }
    }
    // Root Part local TRS of our own Gob (K2 order: xyz at part+8, wxyz at part+0x14). Re-applied by the bridge each
    // frame.
    bool place(uintptr_t child, const hc::TRS& t) {
        if (!guard()) return false;
        __try {
            if (!gob_vtable(child)) return false;
            const auto part = *reinterpret_cast<uintptr_t*>(child + 0x98);
            if (!part || *reinterpret_cast<uintptr_t*>(part + 0x40) != child) return false;
            float* p = reinterpret_cast<float*>(part + 8);
            float* q = reinterpret_cast<float*>(part + 0x14);
            p[0] = float(t.p.x);
            p[1] = float(t.p.y);
            p[2] = float(t.p.z);
            q[0] = float(t.q.w);
            q[1] = float(t.q.x);
            q[2] = float(t.q.y);
            q[3] = float(t.q.z);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            context.faulted = true;
            ++faults;
            return false;
        }
    }
    bool placed(uintptr_t child, const hc::TRS& t) { // read-only: does the root Part still carry our TRS?
        __try {
            const auto part = *reinterpret_cast<uintptr_t*>(child + 0x98);
            if (!part || *reinterpret_cast<uintptr_t*>(part + 0x40) != child) return false;
            const float* p = reinterpret_cast<const float*>(part + 8);
            const float* q = reinterpret_cast<const float*>(part + 0x14);
            return p[0] == float(t.p.x) && p[1] == float(t.p.y) && p[2] == float(t.p.z) && q[0] == float(t.q.w) &&
                   q[1] == float(t.q.x) && q[2] == float(t.q.y) && q[3] == float(t.q.z);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    // Read-only: is `child` attached directly under the live `body` (its handler table lists our behaviour)?
    bool listed(uintptr_t body, uintptr_t child) {
        __try {
            const auto entries = *reinterpret_cast<uintptr_t*>(body + 0x1bc);
            const int n = *reinterpret_cast<int*>(body + 0x1c0);
            if (n < 0 || n > 512 || (n && !entries)) return false;
            for (int i = 0; i < n; ++i) {
                const auto e = *reinterpret_cast<uintptr_t*>(entries + i * 4);
                if (!e || *reinterpret_cast<uintptr_t*>(e + 0x20) != 0x5045e0) continue;
                const auto b = *reinterpret_cast<uintptr_t*>(e + 0x24);
                if (b && *reinterpret_cast<uintptr_t*>(b + 0x10) == child &&
                    *reinterpret_cast<uintptr_t*>(b + 0x14) == body)
                    return true;
            }
            return false;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool dispose(uintptr_t child) {
        // SABER01 cleanup gate: exact image + game thread, the guard re-checked with a fresh context so a read fault
        // elsewhere still lets us finish removing our own Gob; a fault inside any phase latches and stops (no retry).
        kja_saber01_native::Context c = context;
        c.enabled = true;
        c.faulted = false;
        if (!kja_saber01_native::gob_bytes(c)) return false;
        __try {
            if (!gob_vtable(child)) return false;
            reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uintptr_t, const char*, int)>(0x461670)(child, 0,
                                                                                                       nullptr, 0);
            reinterpret_cast<int(__thiscall*)(uintptr_t, uintptr_t)>(0x46d440)(child, 0);
            reinterpret_cast<void*(__thiscall*)(uintptr_t, unsigned)>(0x459d00)(child, 1);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            context.faulted = true;
            ++faults;
            return false;
        }
    }
};
} // namespace kja_holster01_native

#pragma once
// Install-time static check of the KNOCK02 scripts, run by the bridge on the bytes that will actually execute (replaces
// KNOCK01's GetFileAttributesW existence check, creature_bridge_CREATURE02_v001.inl:461). Why: kja_kd01_20/25/30.ncs
// were built by a KOTOR file reader, which pushes engine-call arguments first-to-last; retail swkotor2 pops the FIRST
// declared parameter from the top with a typed pop, so ApplyEffectToObject saw a float where nDurationType (int)
// belongs and aborted silently on every call (project VM model ncsvm_INTERACT01_v003 static_check: pc 86 param_type
// nDurationType want I top F). No KNOCK01 knockdown ever landed. This is a narrow C++ port of that model's typed walk:
// every path from pc 13 is explored with a type stack; it understands exactly the instructions and engine routines a
// knockdown script needs and FAILS CLOSED on anything else (unknown opcode, unknown routine, wrong parameter type,
// stack underflow, bad jump, bad header). Pure: no Windows or engine dependency (offline tests:
// tests_CREATURE13M_v001.cpp).
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace kja_ncs02 {
enum Ty : uint8_t { TI = 'I', TF = 'F', TS = 'S', TO = 'O', TE = 'E', TV = 0 };
struct Routine {
    uint16_t id;
    Ty ret;
    uint8_t argc_min, argc_max;
    Ty param[4];
    const char* name;
};
// K2 nwscript.nss (sha b3c05350...) declarations, parameter order as declared (first = top of stack at the call).
inline const Routine* routine(uint16_t id) {
    static const Routine r[] = {
        {49, TI, 1, 1, {TO}, "GetCurrentHitPoints"}, // int GetCurrentHitPoints(object oObject=OBJECT_SELF)
        {113, TE, 1, 1, {TE}, "SupernaturalEffect"}, // effect SupernaturalEffect(effect eEffect)
        {134, TE, 0, 0, {}, "EffectKnockdown"},      // effect EffectKnockdown
        {220, TV, 3, 4, {TI, TE, TO, TF}, "ApplyEffectToObject"}
        // void ApplyEffectToObject(int,effect,object,float fDuration=0.0f)
    };
    for (const auto& x : r)
        if (x.id == id) return &x;
    return nullptr;
}
struct Result {
    bool ok = false;
    int pc = -1;
    const char* why = "not_run";
    const char* routine = "";
    int param = -1;
    char want = 0, top = 0;
    int paths = 0;
};
inline uint32_t be32(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}
inline uint16_t be16(const uint8_t* p) {
    return uint16_t((p[0] << 8) | p[1]);
}
inline Result check(const uint8_t* b, size_t n) {
    Result r{};
    if (!b || n < 15 || n > 4096 || std::memcmp(b, "NCS V1.0", 8) || b[8] != 0x42 || be32(b + 9) != n) {
        r.why = "header";
        r.pc = 0;
        return r;
    }
    struct State {
        int pc;
        uint8_t depth;
        Ty st[16];
        uint8_t calls;
        int ret[4];
    };
    State work[64];
    int nw = 0;
    work[nw++] = State{13, 0, {}, 0, {}};
    struct Seen {
        int pc;
        uint8_t depth;
        uint8_t calls;
        uint32_t types;
    };
    Seen seen[256];
    int ns = 0;
    auto fail = [&](int pc, const char* why) {
        r.ok = false;
        r.pc = pc;
        r.why = why;
        return r;
    };
    while (nw) {
        State s = work[--nw];
        for (int guard = 0; guard < 512; ++guard) {
            const int pc = s.pc;
            uint32_t th = 2166136261u;
            for (int i = 0; i < s.depth; ++i) th = (th ^ s.st[i]) * 16777619u;
            for (int i = 0; i < s.calls; ++i) th = (th ^ uint32_t(s.ret[i])) * 16777619u;
            bool dup = false;
            for (int i = 0; i < ns; ++i)
                if (seen[i].pc == pc && seen[i].depth == s.depth && seen[i].calls == s.calls && seen[i].types == th) {
                    dup = true;
                    break;
                }
            if (dup) break;
            if (ns >= 256) return fail(pc, "state_budget");
            seen[ns++] = Seen{pc, s.depth, s.calls, th};
            if (pc < 13 || size_t(pc) + 2 > n) return fail(pc, "pc_out_of_range");
            const uint8_t op = b[pc], ty = b[pc + 1];
            auto need = [&](size_t k) { return size_t(pc) + k <= n; };
            if (op == 0x04) {
                Ty t = ty == 3 ? TI : ty == 4 ? TF : ty == 6 ? TO : TV;
                if (t == TV) return fail(pc, "unmodelled_const");
                if (!need(6)) return fail(pc, "truncated");
                if (s.depth >= 16) return fail(pc, "stack_overflow");
                s.st[s.depth++] = t;
                s.pc = pc + 6;
                continue;
            }
            if (op == 0x05) { // ACTION routine(be16) argc(u8)
                if (!need(5)) return fail(pc, "truncated");
                const uint16_t id = be16(b + pc + 2);
                const uint8_t argc = b[pc + 4];
                const Routine* R = routine(id);
                if (!R) return fail(pc, "unmodelled_routine");
                r.routine = R->name;
                if (argc < R->argc_min || argc > R->argc_max) return fail(pc, "argc");
                for (int k = 0; k < argc; ++k) {
                    if (!s.depth) return fail(pc, "stack_underflow");
                    const Ty top = s.st[s.depth - 1];
                    if (top != R->param[k]) {
                        r.param = k;
                        r.want = char(R->param[k]);
                        r.top = char(top);
                        return fail(pc, "param_type");
                    }
                    --s.depth;
                }
                if (R->ret != TV) {
                    if (s.depth >= 16) return fail(pc, "stack_overflow");
                    s.st[s.depth++] = R->ret;
                }
                s.pc = pc + 5;
                r.routine = "";
                continue;
            }
            if (op >= 0x0B && op <= 0x10 && ty == 0x20) { // EQUAL/NEQUAL/GEQ/GT/LT/LEQ int,int -> int
                if (s.depth < 2) return fail(pc, "stack_underflow");
                if (s.st[s.depth - 1] != TI || s.st[s.depth - 2] != TI) return fail(pc, "compare_type");
                --s.depth;
                s.st[s.depth - 1] = TI;
                s.pc = pc + 2;
                continue;
            }
            if (op == 0x1D || op == 0x1E || op == 0x1F || op == 0x25) { // JMP / JSR / JZ / JNZ (relative be32)
                if (!need(6)) return fail(pc, "truncated");
                const int target = pc + int32_t(be32(b + pc + 2));
                if (target < 13 || size_t(target) >= n) return fail(pc, "jump_target");
                if (op == 0x1D) {
                    s.pc = target;
                    continue;
                }
                if (op == 0x1E) {
                    if (s.calls >= 4) return fail(pc, "call_depth");
                    s.ret[s.calls++] = pc + 6;
                    s.pc = target;
                    continue;
                }
                if (!s.depth || s.st[s.depth - 1] != TI) return fail(pc, "branch_type");
                --s.depth;
                if (nw >= 64) return fail(pc, "state_budget");
                State t = s;
                t.pc = target;
                work[nw++] = t;
                s.pc = pc + 6;
                continue;
            }
            if (op == 0x20) {
                if (!s.calls) {
                    ++r.paths;
                    break;
                }
                s.pc = s.ret[--s.calls];
                continue;
            }
            if (op == 0x1B) { // MOVSP be32 negative bytes, 4-byte cells
                if (!need(6)) return fail(pc, "truncated");
                const int32_t d = int32_t(be32(b + pc + 2));
                if (d > 0 || d % 4) return fail(pc, "movsp");
                if (-d / 4 > s.depth) return fail(pc, "stack_underflow");
                s.depth = uint8_t(s.depth + d / 4);
                s.pc = pc + 6;
                continue;
            }
            return fail(pc, "unmodelled_opcode");
        }
    }
    if (!r.paths) return fail(13, "no_return");
    r.ok = true;
    r.pc = -1;
    r.why = "ok";
    return r;
}
} // namespace kja_ncs02

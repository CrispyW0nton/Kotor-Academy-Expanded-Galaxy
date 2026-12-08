#pragma once
//   0x00569A67 AIUpdate pump (every 3000 ms while combatState==1, timer +0x570)
//   0x0058F50F CSWSCombatRound::EndCombatRound 0x0058E990 (param_1 != 0 path)
//   0x0059E904 CSWSEffectListHandler::OnRemoveStatusImplementation 0x0059E860 (stun-class status ends)
// The return value is not consumed at any site (C: 0x00569A82, 0x0058F529 overwrite EAX; 0x0059E90C calls a thiscall).
// install verifies all 11 bytes per site (and that rel32 resolves to 0x006FD8D0) before rewriting ONLY the 4 rel32
// bytes to the thunk; restore writes the original rel32 back. Owned oid -> skipped, returns 0; else tail-jump to
// RunScript with the caller's frame untouched.
#include <windows.h>
#include <cstdint>
#include <cstring>
namespace kja_endround_guard {
inline bool (*owned)(uint32_t oid) = nullptr;
inline volatile uint32_t skipped = 0;
// For an owned creature replace accepts (KOTOR I duel ring opponent with Min1HP), the call goes on to RunScript with
// the script argument swapped to kja_duel55_er (k1game/Override): it only signals user event 1003, so the opponent's
// own OnUserDefined end-of-round check runs while JA keeps the body. Other owned creatures: skipped.
inline bool (*replace)(uint32_t oid) = nullptr;
inline volatile uint32_t replaced = 0;
struct ExoStr55 {
    char* text;
    uint32_t length;
}; // CExoString {char*, length}, as testkit ExoStr / copy_name
inline char duel55_name[] = "kja_duel55_er";
inline ExoStr55 duel55_script{duel55_name, 13};
inline ExoStr55* duel55_arg = &duel55_script; // memory operand for the naked thunk
constexpr uintptr_t run_script = 0x6fd8d0;
constexpr uintptr_t sites[3] = {0x569a67, 0x58f50f, 0x59e904};
inline uint32_t original_rel[3]{};
inline bool patched[3]{};
inline uintptr_t target = run_script; // memory operand for the naked jump
extern "C" inline int __cdecl kja_endround_check(uint32_t oid) {
    if (owned && owned(oid)) {
        if (replace && replace(oid)) {
            ++replaced;
            return 2;
        } // Run kja_duel55_er instead
        ++skipped;
        return 1;
    }
    return 0;
}
// Entry: ECX = VM, [esp] = return, [esp+4] = script, [esp+8] = oid, [esp+0xC] = valid.
__declspec(naked) inline void thunk() {
    // clang-format off
    __asm{
        push ecx
        push dword ptr [esp+0Ch] // oid (after push ecx: [esp+4]=ret, [esp+8]=script, [esp+0Ch]=oid)
        call kja_endround_check
        add esp,4
        pop ecx
        test eax,eax
        jz duel55_go // (label name: run_script is the RunScript address constant above)
        cmp eax,2
        jne skip_script
        mov eax,dword ptr [duel55_arg] // Script argument -> kja_duel55_er (VM in ECX is untouched)
        mov dword ptr [esp+4],eax
    duel55_go:
        jmp dword ptr [target]
    skip_script:
        xor eax,eax
        ret 0Ch
    }
    // clang-format on
}
inline bool site_ok(uintptr_t call) {
    static const uint8_t mov[6] = {0x8b, 0x0d, 0xa8, 0xb4, 0xa1, 0x00};
    const uint8_t* p = reinterpret_cast<const uint8_t*>(call);
    if (memcmp(p - 6, mov, 6) || p[0] != 0xe8) return false;
    int32_t rel = 0;
    memcpy(&rel, p + 1, 4);
    return call + 5 + uint32_t(rel) == run_script;
}
inline bool write_rel(uintptr_t call, uint32_t rel) {
    DWORD old = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(call + 1), 4, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(reinterpret_cast<void*>(call + 1), &rel, 4);
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(call + 1), 4, old, &ignored);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(call + 1), 4);
    return true;
}
inline bool installed() {
    return patched[0] && patched[1] && patched[2];
}
// All three or none: every site is verified before the first rewrite.
inline bool install() {
    if (installed()) return true;
    for (uintptr_t s : sites)
        if (!site_ok(s)) return false;
    for (int i = 0; i < 3; ++i) {
        memcpy(&original_rel[i], reinterpret_cast<void*>(sites[i] + 1), 4);
        const uint32_t rel = uint32_t(reinterpret_cast<uintptr_t>(&thunk) - (sites[i] + 5));
        if (!write_rel(sites[i], rel)) {
            for (int j = 0; j < i; ++j)
                if (patched[j]) {
                    write_rel(sites[j], original_rel[j]);
                    patched[j] = false;
                }
            return false;
        }
        patched[i] = true;
    }
    return true;
}
inline void restore() {
    for (int i = 0; i < 3; ++i)
        if (patched[i]) {
            int32_t rel = 0;
            memcpy(&rel, reinterpret_cast<void*>(sites[i] + 1), 4);
            if (sites[i] + 5 + uint32_t(rel) == reinterpret_cast<uintptr_t>(&thunk) &&
                write_rel(sites[i], original_rel[i]))
                patched[i] = false;
        }
}
} // namespace kja_endround_guard

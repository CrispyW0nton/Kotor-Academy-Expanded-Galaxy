// Included inside the existing DEVCON anonymous namespace, after CONSOLE04. Native ACTION handlers, not NCS. No
// bytecode, STORE_STATEALL or script compilation.
namespace mdcomp13s1_native {
namespace N = kja_testkit_native;
struct Pin {
    int slot;
    uintptr_t at;
    const char* bytes;
};
static const Pin pins[] = {
    {22, 0x68cb50, "\x55\x8b\xec\x81\xec\x90\x00\x00"},  // ActionMoveToObject(object,int), default range
    {37, 0x66daf0, "\x55\x8b\xec\x83\xec\x14\x89\x4d"},  // ActionAttack(object,int)
    {316, 0x67a250, "\x55\x8b\xec\x83\xec\x14\x89\x4d"}, // GetAttackTarget(object)
    {361, 0x67a2d0, "\x55\x8b\xec\x83\xec\x10\x89\x4d"}, // GetAttemptedAttackTarget
    {513, 0x67d9f0, "\x55\x8b\xec\x83\xec\x14\x89\x4d"}  // GetGameDifficulty
};
struct Arg {
    bool object;
    uint32_t value;
};
inline Arg o(uint32_t n) {
    return {true, n};
}
inline Arg i(int n) {
    return {false, uint32_t(n)};
}
enum class Ret { None, Int, Object };
inline bool qualified(const N::Vm& vm, int slot) {
    __try {
        for (const auto& p : pins)
            if (p.slot == slot)
                return reinterpret_cast<const uintptr_t*>(vm.table)[slot] == p.at &&
                       memcmp(reinterpret_cast<const void*>(p.at), p.bytes, 8) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return false;
}
// POD-only SEH frame. Context and stack restoration are each attempted after a fault.
inline bool call(const N::Vm& vm, uint32_t self, int slot, const Arg* args, int count, Ret ret, uint32_t& value) {
    value = 0;
    if (kja_mdcomp13s1::quarantined || GetCurrentThreadId() != game_thread || count < 0 || count > 2) return false;
    if (strcmp(measured_exe_sha, EXPECTED_SHA) || !qualified(vm, slot) || !console04_native::code()) return false;
    int depth = -1;
    uint32_t oldmode = 0, oldself = 0;
    bool staged = false, ok = false;
    __try {
        depth = N::depth(vm);
        if (depth != 0 || N::at<int>(vm.in, N::in_level) != -1) return false;
        oldmode = N::at<uint32_t>(vm.cmds, 4);
        oldself = N::at<uint32_t>(vm.cmds, 8);
        staged = true;
        N::at<uint32_t>(vm.cmds, 4) = 1;
        N::at<uint32_t>(vm.cmds, 8) = self;
        ok = true;
        for (int n = count - 1; n >= 0 && ok; --n)
            ok = args[n].object ? N::push_object(vm, args[n].value) : N::push_int(vm, int(args[n].value));
        if (ok) ok = N::run(vm, slot, count) >= 0;
        if (ok && ret == Ret::Object)
            ok = N::pop_object(vm, &value);
        else if (ok && ret == Ret::Int)
            ok = reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(vm.vm, reinterpret_cast<int*>(&value)) !=
                 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        kja_mdcomp13s1::quarantined = true;
    }
    __try {
        if (staged) N::at<uint32_t>(vm.cmds, 4) = oldmode;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        kja_mdcomp13s1::quarantined = true;
    }
    __try {
        if (staged) N::at<uint32_t>(vm.cmds, 8) = oldself;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        kja_mdcomp13s1::quarantined = true;
    }
    N::restore(vm, depth);
    __try {
        if (depth < 0 || N::depth(vm) != depth ||
            (staged && (N::at<uint32_t>(vm.cmds, 4) != oldmode || N::at<uint32_t>(vm.cmds, 8) != oldself))) {
            ok = false;
            kja_mdcomp13s1::quarantined = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        kja_mdcomp13s1::quarantined = true;
    }
    return ok;
}
}

#pragma once
namespace kja_force_ticket139 {
namespace tn = kja_testkit_native;
namespace sg = kja_sabergui_native;
constexpr int get_boolean = 578, set_boolean = 579;

inline bool handlers(const tn::Vm& vm) {
    __try {
        auto table = reinterpret_cast<const uintptr_t*>(vm.table);
        return table[get_boolean] == sg::va(sg::vmaddr::get_number) &&
               table[set_boolean] == sg::va(sg::vmaddr::set_number);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool bit(const tn::Vm& vm, const char* key, bool set, int& value) {
    char bytes[33];
    tn::ExoStr name{};
    tn::copy_name(bytes, key, name);
    const int depth = tn::depth(vm);
    bool ok = false;
    __try {
        if (set) {
            ok = tn::push_int(vm, value) && tn::push_string(vm, &name) && tn::run(vm, set_boolean, 2) >= 0;
        } else {
            using PopInt = int(__thiscall*)(uintptr_t, int*);
            ok = tn::push_string(vm, &name) && tn::run(vm, get_boolean, 1) >= 0 &&
                 reinterpret_cast<PopInt>(sg::va(sg::vmaddr::pop_int))(vm.vm, &value) && (value == 0 || value == 1);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(vm, depth);
    return ok;
}

inline bool acknowledge(const tn::Vm& vm, int token) {
    if (token < 1 || token > 100 || !handlers(vm)) return false;
    int sequence = 0;
    char key[] = "KJAF_T0";
    for (int i = 0; i < 7; ++i) {
        key[6] = char('0' + i);
        int value = 0;
        if (!bit(vm, key, false, value)) return false;
        sequence |= value << i;
    }
    if (token != sequence) return false;
    int flag = 0;
    if (!bit(vm, "KJAF_ACK", false, flag) || flag) return false;
    flag = 1;
    if (!bit(vm, "KJAF_ACK", true, flag)) return false;
    flag = 0;
    return bit(vm, "KJAF_ACK", false, flag) && flag == 1;
}
}

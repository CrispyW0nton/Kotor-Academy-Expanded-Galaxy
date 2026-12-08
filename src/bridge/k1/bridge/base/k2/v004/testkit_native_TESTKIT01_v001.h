// Exact retail K2 1.0.2 Steam (306f3cf9...) only; the bridge already refuses every other EXE before any of this runs.
// Game thread only, at KjaFrame.
//
// Why not the console: retail `giveitem` (0x007ABB20) exists, but like every stock command it first calls the cheat
// gate 0x007AB0D0, which needs EnableCheats=1 in the shared swkotor2.ini and sets the save's CHEATUSED taint
// (server+0x1F2F0). It also creates only one item per call through a client message. So the kit calls the native
// NWScript action handlers directly, exactly as the VM's ACTION opcode does (RunCommand 0x00668FD0).
//   push args in reverse declaration order through the CVirtualMachine stack API ([0x00A1B4A8], thiscall, ret 4).
//   call table[id](cmds, id, argc) (__thiscall, ret 8), pop the return value, then restore the stack size.
// Handlers used (vm_actions_v001.tsv, all live_exe_first8_match=True; each table slot must still hold the stock handler
// or the kit refuses).
//   30 GetItemPossessedBy(object oCreature, string sItemTag) 0x00681050
//   31 CreateItemOnObject(string sTemplate, object oTarget, int nStack, int nHideMessage) 0x0066F480
//   155 GetItemInSlot(int nInventorySlot, object oCreature) 0x00680F20
// None of them reads the implementer's OBJECT_SELF (+0x08) when the object arguments are explicit (decompile). Item
// readback: GetItemByGameObjectID 0x0051C0E0 (thiscall on server = [[0xA1B4A4]+8]); CSWSItem +0x0C base item
// (0x006D5200 lookup in 0x0066F480), +0x298 Charges / +0x29C MaxCharges (item GFF writer 0x00602DD0), +0x2CC stack
// (GetItemStackSize 0x00697170).
#pragma once
#include "testkit_core_TESTKIT01_v001.h"
#include <windows.h>
#include <cstdint>
#include <cstring>

namespace kja_testkit_native {
constexpr uintptr_t vm_global = 0xa1b4a8, app_global = 0xa1b4a4;
constexpr uintptr_t push_int_fn = 0x6fd9c0, push_string_fn = 0x6fda90, push_object_fn = 0x6fdb10,
                    pop_object_fn = 0x6fdaf0;
constexpr uintptr_t stack_resize_fn = 0x6ff450, item_by_id_fn = 0x51c0e0;
constexpr uint32_t invalid_object = 0x7f000000u;
constexpr int id_possessed = 30, id_create = 31, id_in_slot = 155;
constexpr uintptr_t stock_possessed = 0x681050, stock_create = 0x66f480, stock_in_slot = 0x680f20;
// CVirtualMachineInternal: +0x28 recursion level (-1 idle), +0x1AC embedded stack (+0 = entry count), +0x3D4
// CSWVirtualMachineCommands*; commands +0x0C = 877-entry handler table.
constexpr unsigned vm_internal = 0x1c, in_level = 0x28, in_stack = 0x1ac, in_cmds = 0x3d4, cmds_table = 0x0c;
// K2 inventory slots read back after a grant (GetItemInSlot index; the handler converts it to 1<<index).
constexpr int slot_body = 1, slot_left_arm = 7, slot_right_arm = 8, slot_belt = 10;

struct ExoStr {
    char* c;
    uint32_t len;
}; // CExoString {char*, int}; PushString copies it (0x00702E60 -> 0x00733570)
static_assert(sizeof(void*) != 4 || sizeof(ExoStr) == 8, "CExoString layout");
struct Vm {
    uintptr_t vm = 0, in = 0, cmds = 0, table = 0;
};
enum class Open { ok, no_vm, busy, handler, fault };
struct ItemInfo {
    bool valid = false;
    uint32_t id = invalid_object;
    int stack = 0, charges = 0, max_charges = 0, base = -1;
};

template <class T> inline T& at(uintptr_t p, unsigned o) {
    return *reinterpret_cast<T*>(p + o);
}

inline Open open_context(Vm& v) {
    v = Vm{};
    __try {
        v.vm = *reinterpret_cast<uintptr_t*>(vm_global);
        if (!v.vm) return Open::no_vm;
        v.in = at<uintptr_t>(v.vm, vm_internal);
        if (!v.in) return Open::no_vm;
        if (at<int>(v.in, in_level) != -1) return Open::busy;
        v.cmds = at<uintptr_t>(v.in, in_cmds);
        if (!v.cmds) return Open::no_vm;
        v.table = at<uintptr_t>(v.cmds, cmds_table);
        if (!v.table) return Open::no_vm;
        return Open::ok;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        v = Vm{};
        return Open::fault;
    }
}
inline Open open(Vm& v) {
    const auto state = open_context(v);
    if (state != Open::ok) return state;
    __try {
        const uintptr_t* t = reinterpret_cast<const uintptr_t*>(v.table);
        if (t[id_possessed] != stock_possessed || t[id_create] != stock_create || t[id_in_slot] != stock_in_slot)
            return Open::handler;
        return Open::ok;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        v = Vm{};
        return Open::fault;
    }
}
inline int depth(const Vm& v) {
    return at<int>(v.in, in_stack);
}
inline bool push_int(const Vm& v, int x) {
    return reinterpret_cast<int(__thiscall*)(uintptr_t, int)>(push_int_fn)(v.vm, x) != 0;
}
inline bool push_object(const Vm& v, uint32_t x) {
    return reinterpret_cast<int(__thiscall*)(uintptr_t, uint32_t)>(push_object_fn)(v.vm, x) != 0;
}
inline bool push_string(const Vm& v, ExoStr* s) {
    return reinterpret_cast<int(__thiscall*)(uintptr_t, ExoStr*)>(push_string_fn)(v.vm, s) != 0;
}
inline bool pop_object(const Vm& v, uint32_t* x) {
    return reinterpret_cast<int(__thiscall*)(uintptr_t, uint32_t*)>(pop_object_fn)(v.vm, x) != 0;
}
inline int run(const Vm& v, int id, int argc) {
    const uintptr_t h = reinterpret_cast<const uintptr_t*>(v.table)[id];
    return reinterpret_cast<int(__thiscall*)(uintptr_t, int, int)>(h)(v.cmds, id, argc);
}
// Restore the entry count the stack had before our pushes. 0x006FF450 frees popped strings/engine structures and is a
// no-op when the stack is already at or below the size (a nested idle RunScript clears it).
inline void restore(const Vm& v, int size) {
    __try {
        if (size >= 0 && depth(v) > size)
            reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(stack_resize_fn)(v.in + in_stack, size);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
inline void copy_name(char (&buf)[33], const char* s, ExoStr& e) {
    size_t n = 0;
    for (; s && s[n] && n < 32; ++n) buf[n] = s[n];
    buf[n] = 0;
    e.c = buf;
    e.len = uint32_t(n);
}
inline bool item(uint32_t id, ItemInfo& out) {
    out = ItemInfo{};
    if (id == invalid_object || !id) return true; // "none" is a valid answer
    __try {
        const uintptr_t app = *reinterpret_cast<uintptr_t*>(app_global), srv = app ? at<uintptr_t>(app, 8) : 0;
        if (!srv) return false;
        const uintptr_t it = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(item_by_id_fn)(srv, id);
        if (!it) return true;
        out.valid = true;
        out.id = id;
        out.base = at<int>(it, 0x0c);
        out.charges = int(at<uint32_t>(it, 0x298) & 0xff);
        out.max_charges = int(at<uint32_t>(it, 0x29c) & 0xff);
        out.stack = int(at<uint32_t>(it, 0x2cc) & 0xffff);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out = ItemInfo{};
        return false;
    }
}
// Each call: false = VM/ABI fault (stop the kit); true with !info.valid = no such item / not created.
inline bool possessed(const Vm& v, uint32_t creature, const char* tag, ItemInfo& info) {
    info = ItemInfo{};
    char buf[33];
    ExoStr s{};
    copy_name(buf, tag, s);
    const int size = depth(v);
    uint32_t id = invalid_object;
    bool ok = false;
    __try {
        // Pop order = declaration order: oCreature first, so it is pushed last.
        if (push_string(v, &s) && push_object(v, creature) && run(v, id_possessed, 2) >= 0 && pop_object(v, &id))
            ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    restore(v, size);
    return ok && item(id, info);
}
inline bool create(const Vm& v, const char* resref, uint32_t target, int stack, bool hide, ItemInfo& info) {
    info = ItemInfo{};
    char buf[33];
    ExoStr s{};
    copy_name(buf, resref, s);
    const int size = depth(v);
    uint32_t id = invalid_object;
    bool ok = false;
    __try {
        if (push_int(v, hide ? 1 : 0) && push_int(v, stack) && push_object(v, target) && push_string(v, &s) &&
            run(v, id_create, 4) >= 0 && pop_object(v, &id))
            ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    restore(v, size);
    return ok && item(id, info);
}
inline bool in_slot(const Vm& v, int slot, uint32_t creature, uint32_t& id) {
    id = invalid_object;
    const int size = depth(v);
    bool ok = false;
    __try {
        if (push_object(v, creature) && push_int(v, slot) && run(v, id_in_slot, 2) >= 0 && pop_object(v, &id))
            ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    restore(v, size);
    return ok;
}
} // namespace kja_testkit_native

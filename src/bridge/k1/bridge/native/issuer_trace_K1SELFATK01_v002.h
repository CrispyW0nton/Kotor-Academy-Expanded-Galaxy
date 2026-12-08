#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <intrin.h>

// Pinned Steam x86 host. These call sites are owned by this observer alone.
namespace kja_self_attack_native::issuer {
constexpr uint32_t invalid_object = 0x7f000000;
constexpr uint32_t special_spell = 0x40000000;
constexpr uint32_t deferred_spell = 0x10009;           // round record type 9, distinct from object actions
constexpr uint32_t deferred_item_spell = 0x1000a;      // round record type 10
constexpr uintptr_t cast_forward_return_offset = 0x70; // verified in the linked DLL
constexpr unsigned stack_count = 12;

template <class T> inline T read(uintptr_t base, unsigned offset = 0) {
    return *reinterpret_cast<const T*>(base + offset);
}

struct Action {
    uint32_t type = 0, target = invalid_object, spell = UINT32_MAX, flags = 0;
    uint32_t item = invalid_object;
    unsigned self_slots = 0;
};

inline Action object_action(uintptr_t record, uint32_t actor) {
    Action result;
    if (!record || actor == invalid_object) return result;
    const unsigned count = read<uint16_t>(record, 0x6e);
    if (count > 13) return result;
    result.type = read<uint32_t>(record);
    for (unsigned i = 0; i < count; ++i) {
        if (read<uint32_t>(record, 4 + 4 * i) == 3 && read<uint32_t>(record, 0x38 + 4 * i) == actor)
            result.self_slots |= 1u << i;
    }
    // K2 action parameter tag 3 means object ID. Preserve observed secondary object slots, and require the verified
    // target slot for hostile priority.
    unsigned primary = 13;
    switch (result.type) {
        case 0x0c:
        case 0x11:
        case 0x13:
        case 0x18: primary = 0; break;
        case 0x0f:
            primary = 5;
            if (count > 0) result.spell = read<uint32_t>(record, 0x38);
            if (count > 9) result.flags = read<uint32_t>(record, 0x5c);
            break;
        case 0x2e:
            primary = 3;
            if (count > 0 && read<uint32_t>(record, 4) == 3) result.item = read<uint32_t>(record, 0x38);
            break;
    }
    if (primary < count && read<uint32_t>(record, 4 + 4 * primary) == 3)
        result.target = read<uint32_t>(record, 0x38 + 4 * primary);
    return result;
}

inline Action round_action(uintptr_t record) {
    Action result;
    if (!record) return result;
    const auto type = read<uint8_t>(record, 0x10);
    if (type == 10) {
        result.type = deferred_item_spell;
        result.target = read<uint32_t>(record, 0x44);
        result.item = read<uint32_t>(record, 0x64);
        return result;
    }
    if (type != 9) return result;
    result.type = deferred_spell;
    result.target = read<uint32_t>(record, 0x44);
    result.spell = read<uint32_t>(record, 0x24);
    result.flags = read<uint8_t>(record, 0x50);
    if (read<uint32_t>(record, 0x4c)) result.flags |= 0x80000000;
    if (read<uint32_t>(record, 0x54)) result.flags |= special_spell;
    return result;
}

inline uint32_t round_count(uintptr_t round) {
    const auto wrapper = read<uintptr_t>(round, 0xb00);
    const auto list = wrapper ? read<uintptr_t>(wrapper) : 0;
    return list ? read<uint32_t>(list, 8) : UINT32_MAX;
}

struct VmFrame {
    uintptr_t vm;
    const int* ip;
    int code_size;
};
struct Script {
    char name[17]{};
    int ip = -1;
    uint32_t owner = invalid_object;
};
inline VmFrame current_vm{};
inline DWORD thread_id = 0;
inline bool enabled = false;
inline void (*log_line)(const char*, ...) = nullptr;
inline uintptr_t cast_forward_return = 0;
inline uint32_t walk_round_actor = invalid_object;
struct WalkRoundWindow {
    unsigned heads = 0, racial = 0, other = 0;
};
inline WalkRoundWindow walk_round_window;

inline bool on_thread() {
    return enabled && GetCurrentThreadId() == thread_id;
}

inline bool copy_resref(char (&out)[17], const char* raw, unsigned n) {
    if (!raw) return false;
    char value[17]{};
    unsigned i = 0;
    for (; i < n && i < 16 && raw[i]; ++i) {
        const char c = raw[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
            return false;
        value[i] = c;
    }
    if (!i || (n > 16 && i == 16 && raw[16])) return false;
    std::memcpy(out, value, sizeof(value));
    return true;
}

inline Script script_context(VmFrame frame) {
    Script result;
    if (!frame.vm || !frame.ip) return result;
    const int level = read<int>(frame.vm, 0x28);
    const int ip = *frame.ip;
    if (level < 0 || level >= 8 || ip < 0 || ip >= frame.code_size) return result;
    const auto name = frame.vm + 0x44 + 0x28 * level;
    if (!copy_resref(result.name, read<const char*>(name), read<unsigned>(name, 4))) return result;
    result.ip = ip;
    result.owner = read<uint32_t>(frame.vm, 0x18c + 4 * level);
    return result;
}

// RunInstructions is called here for both fresh and resumed scripts. The interpreter updates *ip in place after each
// opcode, including the ACTION dispatch, and its frame record names the innermost active script.
using VmRun = int(__thiscall*)(uintptr_t, int*, const char*, int);
inline VmRun run_instructions = reinterpret_cast<VmRun>(0x6ff9f0);
inline int __fastcall vm_entry(uintptr_t vm, uintptr_t, int* ip, const char* code, int size) {
    if (!on_thread()) return run_instructions(vm, ip, code, size);
    const auto previous = current_vm;
    current_vm = {vm, ip, size};
    int result;
    __try {
        result = run_instructions(vm, ip, code, size);
    } __finally {
        current_vm = previous;
    }
    return result;
}

struct Stack {
    uintptr_t returns[stack_count]{};
    uintptr_t callback_dialog = 0, callback_resref = 0, callback_owner = 0;
    bool condition = false;
};

// /Oy- in the bridge and EBP-based frames at the patched host call sites. Validate each link against the current Win32
// stack bounds.
inline Stack call_stack(const uintptr_t* return_slot) {
    Stack result;
    const auto* tib = reinterpret_cast<const NT_TIB*>(NtCurrentTeb());
    const auto low = reinterpret_cast<uintptr_t>(tib->StackLimit);
    const auto high = reinterpret_cast<uintptr_t>(tib->StackBase);
    result.returns[0] = *return_slot;
    auto frame = return_slot[-1];
    for (unsigned i = 1; i < stack_count; ++i) {
        if (frame < low || frame > high - 16 || (frame & 3u)) break;
        const auto child = result.returns[i - 1];
        if (!result.callback_dialog && (child == 0x6c80e4 || child == 0x6c800c) && frame >= low + 0x2c) {
            result.condition = child == 0x6c800c;
            result.callback_dialog = read<uintptr_t>(frame - (result.condition ? 0x2c : 0x20));
            result.callback_owner = read<uintptr_t>(frame, 8);
            result.callback_resref = read<uintptr_t>(frame, 12);
        }
        result.returns[i] = read<uintptr_t>(frame, 4);
        const auto next = read<uintptr_t>(frame);
        if (!result.returns[i] || next <= frame) break;
        frame = next;
    }
    return result;
}

inline uintptr_t issuer_return(const Stack& stack, uintptr_t cast_forward) {
    const auto parent = stack.returns[1];
    // Skip the spell marshalling frame and ENEMY01's verified forwarding call.
    if (parent >= 0x5648d0 && parent < 0x565f15 && stack.returns[2]) {
        if (stack.returns[2] == cast_forward && stack.returns[3]) return stack.returns[3];
        return stack.returns[2];
    }
    return parent ? parent : stack.returns[0];
}

struct Dialogue {
    uint32_t owner = invalid_object;
    int entry = -1, reply_link = -1, node = -1;
    const char *kind = "-", *origin = "-";
};

inline int node_index(uintptr_t ref, uintptr_t array, unsigned count, unsigned stride, unsigned field) {
    if (!array || ref < array || ref - array < field) return -1;
    const auto delta = ref - array - field;
    if (delta % stride || delta / stride >= count) return -1;
    return int(delta / stride);
}

inline void read_dialogue(Dialogue& out, uintptr_t dialog, const Stack& stack) {
    const auto entries = read<uintptr_t>(dialog, 8);
    const auto entry_count = read<unsigned>(dialog, 4);
    const auto entry = read<unsigned>(dialog, 0x74);
    if (entry < entry_count) out.entry = int(entry);
    out.reply_link = read<int>(dialog, 0x78);
    if (!stack.callback_resref) return;
    if (stack.condition) {
        const auto array = read<uintptr_t>(dialog, 0x18);
        const auto count = read<unsigned>(dialog, 0x14);
        int index = node_index(stack.callback_resref, array, count, 0x64, 0);
        if (index < 0) index = node_index(stack.callback_resref, array, count, 0x64, 0x28);
        if (index >= 0) {
            const auto node = read<unsigned>(array, index * 0x64 + 0x10);
            if (node < entry_count) {
                out.node = int(node);
                out.kind = "entry_condition";
            }
        }
        return;
    }
    const auto replies = read<uintptr_t>(dialog, 0x10);
    const auto reply_count = read<unsigned>(dialog, 0x0c);
    constexpr unsigned action_fields[] = {0x10, 0x34};
    for (const unsigned offset : action_fields) {
        out.node = node_index(stack.callback_resref, entries, entry_count, 0x10c, offset);
        if (out.node >= 0) {
            out.kind = "entry";
            return;
        }
        out.node = node_index(stack.callback_resref, replies, reply_count, 0x110, offset);
        if (out.node >= 0) {
            out.kind = "reply";
            return;
        }
    }
}

inline uintptr_t server() {
    const auto app = read<uintptr_t>(0xa1b4a4);
    return app ? read<uintptr_t>(app, 8) : 0;
}

inline uintptr_t object(uintptr_t server, uint32_t id) {
    using Lookup = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
    using Convert = uintptr_t(__thiscall*)(uintptr_t);
    const auto raw = reinterpret_cast<Lookup>(0x51c0a0)(server, id);
    return raw ? read<Convert>(read<uintptr_t>(raw), 0x10)(raw) : 0;
}

inline void dialogue_context(Dialogue& out, const Stack& stack, uintptr_t actor, uintptr_t srv) {
    if (stack.callback_dialog && stack.callback_owner) {
        out.owner = read<uint32_t>(stack.callback_owner, 4);
        out.origin = "callback";
        read_dialogue(out, stack.callback_dialog, stack);
        return;
    }
    if (!srv) return;
    const auto id = read<uint32_t>(actor, 0x54);
    if (id == invalid_object) return;
    const auto talker = object(srv, id);
    if (!talker || read<uint32_t>(talker, 0x54) != id) return;
    const auto dialog = read<uintptr_t>(talker, 0x34);
    if (!dialog) return;
    out.owner = id;
    out.origin = "participant";
    read_dialogue(out, dialog, stack);
}

inline void module_context(char (&name)[17], uintptr_t srv) {
    if (!srv) return;
    using GetModule = uintptr_t(__thiscall*)(uintptr_t);
    auto mod = reinterpret_cast<GetModule>(0x51bd90)(srv);
    if (!mod) return;
    const char* raw = read<const char*>(mod, 0x5c);
    unsigned len = read<unsigned>(mod, 0x60);
    if (!raw || !len || len > 255) return;
    unsigned start = 0, end = 0;
    for (; end < len && raw[end]; ++end) {
        if (raw[end] == ':' || raw[end] == '/' || raw[end] == '\\') start = end + 1;
    }
    if (end - start > 4 && (!_strnicmp(raw + end - 4, ".mod", 4) || !_strnicmp(raw + end - 4, ".rim", 4))) end -= 4;
    if (end > start) copy_resref(name, raw + start, end - start);
}

struct Key {
    uint32_t actor = 0, action = 0;
    uintptr_t caller = 0;
    Script script;
};
enum class Admission { first, duplicate, full };
template <unsigned Capacity> struct Seen {
    Key keys[Capacity]{};
    unsigned count = 0;
    bool announced = false;

    Admission insert(const Key& key) {
        for (unsigned i = 0; i < count; ++i) {
            const auto& old = keys[i];
            if (old.actor == key.actor && old.action == key.action && old.caller == key.caller &&
                old.script.ip == key.script.ip && !std::strcmp(old.script.name, key.script.name))
                return Admission::duplicate;
        }
        if (count == Capacity) return Admission::full;
        keys[count++] = key;
        return Admission::first;
    }
};
inline Seen<256> routine_seen;
inline Seen<64> hostile_seen;

template <unsigned Capacity> inline bool admit(Seen<Capacity>& seen, const Key& key, const char* kind) {
    const auto result = seen.insert(key);
    if (result == Admission::full && !seen.announced) {
        seen.announced = true;
        log_line("K1SELFATK01 issuer table=%s full cap=%u", kind, Capacity);
    }
    return result == Admission::first;
}

inline void emit(uintptr_t actor, uint32_t id, Action action, const uintptr_t* slot, const char* queue) {
    const auto stack = call_stack(slot);
    const auto caller = issuer_return(stack, cast_forward_return);
    Script script;
    __try {
        script = script_context(current_vm);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    const bool special = action.target == id && (action.flags & special_spell);
    const Key key{id, action.type | (special ? special_spell : 0), caller, script};
    const bool accepted = special || (action.type == 0x0c && action.target == id)
                              ? admit(hostile_seen, key, "weapon_or_special")
                              : admit(routine_seen, key, "other");
    if (!accepted) return;
    Dialogue dialogue;
    char module[17]{};
    uintptr_t srv = 0;
    __try {
        srv = server();
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    __try {
        dialogue_context(dialogue, stack, actor, srv);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    __try {
        module_context(module, srv);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    const auto& ret = stack.returns;
    log_line(
        "K1SELFATK01 source=enqueue queue=%s obj=%08x target=%08x op=%x self_slots=%04x spell=%08x flags=%08x item=%08x "
        "caller=%08x vm=%s ip=%d vm_owner=%08x dlg_owner=%08x dlg_origin=%s dlg_entry=%d dlg_reply_link=%d "
        "dlg_node=%d dlg_kind=%s module=%s stack=%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x",
        queue, id, action.target, action.type, action.self_slots, action.spell, action.flags, action.item,
        uint32_t(caller), script.name[0] ? script.name : "-", script.ip, script.owner, dialogue.owner, dialogue.origin,
        dialogue.entry, dialogue.reply_link, dialogue.node, dialogue.kind, module[0] ? module : "-", uint32_t(ret[0]),
        uint32_t(ret[1]), uint32_t(ret[2]), uint32_t(ret[3]), uint32_t(ret[4]), uint32_t(ret[5]), uint32_t(ret[6]),
        uint32_t(ret[7]), uint32_t(ret[8]), uint32_t(ret[9]), uint32_t(ret[10]), uint32_t(ret[11]));
}

inline void observe_object(uintptr_t list, uintptr_t record, const uintptr_t* slot, const char* queue) {
    if (!on_thread()) return;
    __try {
        const auto actor = list - 0x100;
        const auto id = read<uint32_t>(actor, 4);
        const auto action = object_action(record, id);
        const bool walk_round = id == walk_round_actor && action.type == 0x3f;
        if (walk_round) ++walk_round_window.heads;
        if (action.self_slots || walk_round) emit(actor, id, action, slot, queue);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

using QueuePush = uintptr_t(__thiscall*)(uintptr_t, uintptr_t);
inline QueuePush append = reinterpret_cast<QueuePush>(0x54aa30);
inline QueuePush prepend = reinterpret_cast<QueuePush>(0x54aa10);
__declspec(noinline) inline uintptr_t __fastcall append_entry(uintptr_t list, uintptr_t, uintptr_t record) {
    const auto node = append(list, record);
    if (node) observe_object(list, record, static_cast<const uintptr_t*>(_AddressOfReturnAddress()), "back");
    return node;
}
__declspec(noinline) inline uintptr_t __fastcall prepend_entry(uintptr_t list, uintptr_t, uintptr_t record) {
    const auto node = prepend(list, record);
    if (node) observe_object(list, record, static_cast<const uintptr_t*>(_AddressOfReturnAddress()), "front");
    return node;
}

using RoundPush = void(__thiscall*)(uintptr_t, uintptr_t, int);
inline RoundPush add_round = reinterpret_cast<RoundPush>(0x590270);
__declspec(noinline) inline void __fastcall round_entry(uintptr_t round, uintptr_t, uintptr_t record, int position) {
    uintptr_t actor = 0;
    uint32_t id = invalid_object, count = UINT32_MAX;
    uint32_t witnessed_type = 0;
    Action action;
    if (on_thread()) {
        __try {
            action = round_action(record);
            if (record && (action.type || walk_round_actor != invalid_object)) {
                actor = read<uintptr_t>(round, 0xb04);
                if (actor) {
                    id = read<uint32_t>(actor, 4);
                    const bool is_current = id == walk_round_actor;
                    if (is_current) {
                        witnessed_type = read<uint8_t>(record, 0x10);
                        // Unknown subtypes publish only the type, with no guessed target fields.
                        if (!action.type) action.type = 0x10000u + witnessed_type;
                    }
                    if (is_current || id == action.target) count = round_count(round);
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
    add_round(round, record, position);
    if (count >= 4) return;
    __try {
        if (round_count(round) == count + 1) {
            if (id == walk_round_actor) {
                if (action.type == deferred_spell && action.target == id &&
                    (action.spell == 300 || action.spell == 301))
                    ++walk_round_window.racial;
                else
                    ++walk_round_window.other;
            }
            emit(actor, id, action, static_cast<const uintptr_t*>(_AddressOfReturnAddress()),
                 action.type == deferred_spell        ? "round9"
                 : action.type == deferred_item_spell ? "round10"
                                                      : "walk_round");
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

struct CallSite {
    uintptr_t address, detour;
    uint8_t expected[5];
    DWORD protection = 0;
};

inline bool install_sites(CallSite* sites, unsigned count) {
    for (unsigned i = 0; i < count; ++i) {
        const auto& site = sites[i];
        if (std::memcmp(reinterpret_cast<const void*>(site.address), site.expected, 5)) return false;
    }
    unsigned writable = 0;
    for (; writable < count; ++writable) {
        auto& site = sites[writable];
        if (!VirtualProtect(reinterpret_cast<void*>(site.address), 5, PAGE_EXECUTE_READWRITE, &site.protection)) break;
    }
    bool success = writable == count;
    if (success) {
        for (unsigned i = 0; i < count; ++i) {
            const auto& site = sites[i];
            const uint32_t rel = uint32_t(site.detour - site.address - 5);
            std::memcpy(reinterpret_cast<void*>(site.address + 1), &rel, 4);
        }
        success = FlushInstructionCache(GetCurrentProcess(), nullptr, 0) != FALSE;
        if (!success) {
            for (unsigned i = 0; i < count; ++i)
                std::memcpy(reinterpret_cast<void*>(sites[i].address), sites[i].expected, 5);
            FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
        }
    }
    while (writable) {
        const auto& site = sites[--writable];
        DWORD ignored;
        VirtualProtect(reinterpret_cast<void*>(site.address), 5, site.protection, &ignored);
    }
    return success;
}

inline bool install(DWORD thread, void (*logger)(const char*, ...), uintptr_t cast_gate) {
    if (enabled) return true;
    CallSite sites[] = {
        {0x53fa54, reinterpret_cast<uintptr_t>(&append_entry), {0xe8, 0xd7, 0xaf, 0x00, 0x00}},
        {0x540f04, reinterpret_cast<uintptr_t>(&prepend_entry), {0xe8, 0x07, 0x9b, 0x00, 0x00}},
        {0x5917ca, reinterpret_cast<uintptr_t>(&round_entry), {0xe8, 0xa1, 0xea, 0xff, 0xff}},
        {0x591995, reinterpret_cast<uintptr_t>(&round_entry), {0xe8, 0xd6, 0xe8, 0xff, 0xff}},
        {0x7028e2, reinterpret_cast<uintptr_t>(&vm_entry), {0xe8, 0x09, 0xd1, 0xff, 0xff}},
    };
    if (!install_sites(sites, unsigned(sizeof(sites) / sizeof(sites[0])))) return false;
    thread_id = thread;
    log_line = logger;
    cast_forward_return = cast_gate + cast_forward_return_offset;
    enabled = true;
    return true;
}
}

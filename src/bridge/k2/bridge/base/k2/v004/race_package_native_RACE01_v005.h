#pragma once
// B-min native boundary, disabled until integrator data/HOOKREG/live qualification.
#include "race_package_loader_RACE01_v005.h"
#include "testkit_native_TESTKIT01_v001.h"
#include <cstring>
namespace kja_race_native {
namespace tn = kja_testkit_native;
using namespace kja_race_bmin;
inline constexpr const char* exe_sha = "306f3cf9c45b8d9a086afe10964a3512fc202477d7f8398511b297550990ae51";
struct Gate {
    DWORD thread = 0;
    bool exact = false, ready = false;
};
struct Slot {
    int id;
    uintptr_t address;
    const char* bytes;
};
inline constexpr Slot slots[] = {
    {833, 0x686c80, "\x55\x8b\xec\x83\xec\x6c\x89\x4d"}, {869, 0x686ee0, "\x55\x8b\xec\x83\xec\x2c\x89\x4d"},
    {786, 0x6884b0, "\x55\x8b\xec\x83\xec\x2c\x89\x4d"}, {783, 0x67e1b0, "\x55\x8b\xec\x83\xec\x2c\x89\x4d"},
    {341, 0x67a970, "\x55\x8b\xec\x83\xec\x54\x89\x4d"}, {166, 0x67e730, "\x55\x8b\xec\x83\xec\x24\x89\x4d"},
    {49, 0x67e810, "\x55\x8b\xec\x83\xec\x2c\x89\x4d"},  {50, 0x67e810, "\x55\x8b\xec\x83\xec\x2c\x89\x4d"}};
inline bool context(const Gate& g) {
    return g.ready && g.exact && g.thread && GetCurrentThreadId() == g.thread &&
           GetModuleHandleW(nullptr) == reinterpret_cast<HMODULE>(0x400000);
}
// Own gate; TESTKIT open is deliberately NOT reused (different slots/depth contract).
inline bool open(const Gate& g, tn::Vm& v, int& depth) {
    v = {};
    depth = -1;
    if (!context(g)) return false;
    __try {
        v.vm = *reinterpret_cast<uintptr_t*>(tn::vm_global);
        if (!v.vm) return false;
        v.in = tn::at<uintptr_t>(v.vm, tn::vm_internal);
        if (!v.in) return false;
        depth = tn::depth(v);
        if (tn::at<int>(v.in, tn::in_level) != -1 || depth != 0) return false;
        v.cmds = tn::at<uintptr_t>(v.in, tn::in_cmds);
        if (!v.cmds) return false;
        v.table = tn::at<uintptr_t>(v.cmds, tn::cmds_table);
        if (!v.table) return false;
        for (const auto& s : slots)
            if (reinterpret_cast<uintptr_t*>(v.table)[s.id] != s.address ||
                memcmp(reinterpret_cast<const void*>(s.address), s.bytes, 8) != 0)
                return false;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        v = {};
        return false;
    }
}
inline bool controlled(const Gate& g, uint32_t& id, uintptr_t& creature) {
    id = tn::invalid_object;
    creature = 0;
    if (!context(g)) return false;
    __try {
        const auto app = *reinterpret_cast<uintptr_t*>(tn::app_global);
        const auto server = app ? tn::at<uintptr_t>(app, 8) : 0;
        if (!server) return false;
        id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(server);
        if (!id || id == tn::invalid_object) return false;
        creature = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x51c100)(server, id);
        return creature && tn::at<uint8_t>(creature, 8) == 5;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        creature = 0;
        return false;
    }
}
inline bool actor_matches(const Gate& g, uint32_t expected) {
    uint32_t id = 0;
    uintptr_t c = 0;
    return controlled(g, id, c) && id == expected;
}
inline bool finish_stack(const tn::Vm& v) {
    tn::restore(v, 0);
    __try {
        return tn::depth(v) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool pop_int(const tn::Vm& v, int& result) {
    return reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &result) != 0;
}
// Every call opens a fresh VM and checks the current controlled creature. No cached pointers.
inline bool dispatch(const Gate& g, uint32_t actor, int command, int selector, int amount, int& result) {
    tn::Vm v{};
    int depth = -1;
    result = 0;
    if (!actor_matches(g, actor) || !open(g, v, depth)) return false;
    bool ok = false;
    __try {
        if (command == 833 || command == 869) {
            const int max = command == 833 ? 6 : 8;
            if (selector >= 0 && selector < max && tn::push_int(v, amount) && tn::push_int(v, selector) &&
                tn::push_object(v, actor))
                ok = tn::run(v, command, 3) == 0 && tn::depth(v) == 0;
        } else if (command == 786 || command == 783 || command == 341) {
            if (selector >= 0 && selector <= 32767 && tn::push_object(v, actor) && tn::push_int(v, selector) &&
                tn::run(v, command, 2) == 0)
                ok = command == 786 ? tn::depth(v) == 0 : pop_int(v, result) && tn::depth(v) == 0;
        } else if (command == 49 || command == 50 || command == 166) {
            if (tn::push_object(v, actor) && tn::run(v, command, 1) == 0) ok = pop_int(v, result) && tn::depth(v) == 0;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    const bool cleaned = finish_stack(v);
    return ok && cleaned;
}
struct Values {
    uint32_t actor = 0, area = 0;
    int row = -1, base_hp = 0, fp = 0;
    std::array<int, 6> attributes{};
    std::array<int, 8> skills{};
};
inline bool values(const Gate& g, Values& v) {
    uint32_t id = 0;
    uintptr_t c = 0;
    if (!controlled(g, id, c)) return false;
    __try {
        const auto stats = tn::at<uintptr_t>(c, 0x1198);
        if (!stats) return false;
        v.actor = id;
        v.area = tn::at<uint32_t>(c, 0x90);
        v.row = tn::at<uint16_t>(stats, 0x94);
        for (unsigned i = 0; i < 6; ++i) v.attributes[i] = tn::at<uint8_t>(stats, 0xed + i * 2);
        for (unsigned i = 0; i < 8; ++i)
            v.skills[i] = int(reinterpret_cast<int8_t(__thiscall*)(uintptr_t, uint8_t, uint32_t, int)>(0x6b7bb0)(
                stats, uint8_t(i), 0, 1));
        // CON setter uses current-HP flag=1 (base, excluding temporary HP).
        const auto vt = *reinterpret_cast<uintptr_t*>(c);
        v.base_hp = int(reinterpret_cast<int16_t(__thiscall*)(uintptr_t, int)>(tn::at<uintptr_t>(vt, 0x9c))(c, 1));
        v.fp = int(tn::at<int16_t>(stats, 0x130)) + int(tn::at<int16_t>(stats, 0x132));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Effective native C2DA lookup; no file-system table replacement, no pointer cached.
struct ResRef {
    char name[16]{};
};
struct Exo {
    char* text = nullptr;
    uint32_t size = 0;
};
struct alignas(4) Table {
    unsigned char bytes[0x54]{};
};
inline bool table_read_raw(const Gate& g, const char* res, int row, const char* label, char (&out)[256], int& found) {
    out[0] = 0;
    found = -1;
    if (!context(g) || !res || strlen(res) > 16 || (!label && row < 0)) return false;
    Table t{};
    ResRef name{};
    memcpy(name.name, res, strlen(res));
    bool made = false, ok = false;
    Exo column{const_cast<char*>("label"), 5}, value{};
    const auto self = reinterpret_cast<uintptr_t>(&t);
    __try {
        // ABI / allocator qualification source.
        if (memcmp(reinterpret_cast<const void*>(0x71ad40), "\x55\x8b\xec\x6a\xff\x68\x23\x00\x96\x00", 10) != 0)
            return false;
        const auto returned = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, ResRef, int)>(0x71ad40)(self, name, 0);
        made = true;
        if (returned == self && tn::at<uintptr_t>(self, 8) &&
            reinterpret_cast<int(__thiscall*)(uintptr_t)>(0x71c3d0)(self) && tn::at<int>(self, 0x2c) == 1) {
            const int rows = tn::at<int>(self, 0x24);
            const int col = reinterpret_cast<int(__thiscall*)(uintptr_t, const Exo*)>(0x71aef0)(self, &column);
            if (rows > 0 && rows <= 32768 && col >= 0 && col < tn::at<int>(self, 0x28)) {
                const int first = label ? 0 : row, last = label ? rows : row + 1;
                int matches = 0;
                if (first >= 0 && last <= rows)
                    for (int i = first; i < last; ++i) {
                        reinterpret_cast<bool(__thiscall*)(uintptr_t, int, const Exo*, Exo*)>(0x71b1d0)(
                            self, i, &column, &value);
                        if (value.text && strnlen(value.text, 256) < 256) {
                            if (!label || _stricmp(label, value.text) == 0) {
                                ++matches;
                                found = i;
                                strcpy_s(out, value.text);
                            }
                        }
                        // Clear the owner before invoking the retail destructor: an SEH fault must not retry a free.
                        Exo release = value;
                        value = {};
                        if (release.text) reinterpret_cast<void(__thiscall*)(Exo*)>(0x733780)(&release);
                    }
                ok = matches == 1;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    __try {
        if (value.text) reinterpret_cast<void(__thiscall*)(Exo*)>(0x733780)(&value);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    __try {
        if (made) reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x71ae80)(self);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    if (!ok) {
        out[0] = 0;
        found = -1;
    }
    return ok;
}
inline bool row_label(const Gate& g, const char* table, int row, std::string& label) {
    char out[256]{};
    int found = -1;
    if (!table_read_raw(g, table, row, nullptr, out, found)) return false;
    label = out;
    return true;
}
inline bool label_id(const Gate& g, const char* table, const std::string& label, int& id) {
    char out[256]{};
    return table_read_raw(g, table, -1, label.c_str(), out, id);
}
inline std::string class_variant(const std::string& label) {
    // Measured effective classes.2da labels (no numeric class IDs).
    if (_stricmp(label.c_str(), "JediGuardian") == 0) return "guardian";
    if (_stricmp(label.c_str(), "JediSentinel") == 0) return "sentinel";
    if (_stricmp(label.c_str(), "JediConsular") == 0) return "consular";
    return "";
}
struct NativeApi {
    Gate gate{};
    bool idle(int& d) {
        tn::Vm v{};
        return open(gate, v, d);
    }
    bool call(uint32_t actor, int command, int selector, int amount, int& result) {
        return dispatch(gate, actor, command, selector, amount, result);
    }
    bool read(Snapshot& s) {
        Values v;
        if (!values(gate, v)) return false;
        int klass = -1, level = 0, hp = 0, maxhp = 0;
        if (!call(v.actor, 341, 1, 0, klass) || !call(v.actor, 166, 0, 0, level) || !call(v.actor, 49, 0, 0, hp) ||
            !call(v.actor, 50, 0, 0, maxhp))
            return false;
        std::string cl, label;
        if (klass >= 0 && klass < 255)
            row_label(gate, "classes", klass, cl); // unresolved class stays empty -> skip reason=class
        if (!row_label(gate, "appearance", v.row, label)) return false;
        s = {};
        s.actor = v.actor;
        s.area = v.area;
        s.row = v.row;
        s.label = label;
        s.controlled = actor_matches(gate, v.actor);
        s.variant = class_variant(cl);
        s.level = level;
        s.hp = v.base_hp;
        s.max_hp = maxhp;
        s.fp = v.fp;
        s.attributes = v.attributes;
        s.skills = v.skills;
        return hp >= s.hp && s.controlled; // temp HP cannot justify an unsafe base-HP CON subtraction
    }
};
// Synthetic adapters use the SAME selector/argument routing, without retail invocation.
template <class Api> struct Adapter final : Engine {
    Api& api;
    explicit Adapter(Api& a) : api(a) {}
    bool idle(int& d) override { return api.idle(d); }
    bool snapshot(Snapshot& s) override { return api.read(s); }
    bool has_feat(uint32_t actor, int feat, bool& owned) override {
        owned = false;
        int r = 0;
        const bool ok = api.call(actor, 783, feat, 0, r);
        if (ok) owned = r != 0;
        return ok;
    }
    bool grant(uint32_t actor, int feat) override {
        int r = 0;
        return api.call(actor, 786, feat, 0, r);
    }
    bool adjust(uint32_t actor, bool skill, int index, int delta) override {
        int r = 0;
        return api.call(actor, skill ? 869 : 833, index, delta, r);
    }
};
// Integration is diagnostic-only until the two digest-bound exports are loaded and their current labels/marker
// allocations are qualified. INI alone cannot arm this.
inline Config config{};
inline Data data{};
inline Runtime runtime{};
inline Scheduler scheduler{};
inline NativeApi api{};
inline std::string requested_species;
using Logger = void (*)(const char*);
inline std::wstring runtime_path, binding_path, trust_path;
inline bool bootstrap_attempted = false;
inline void bootstrap_tick(DWORD thread, bool exact, bool loading, Logger log) {
    if (bootstrap_attempted || loading || !thread || GetCurrentThreadId() != thread || !exact) return;
    Gate probe{thread, exact, true};
    if (!context(probe)) return;
    if (config.enabled) {
        tn::Vm vm{};
        int depth = -1;
        if (!open(probe, vm, depth)) return;
    }
    bootstrap_attempted = true;
    auto resolve = [&](const char* table, const std::string& label, int& id) {
        return label_id(probe, table, label, id);
    };
    const auto result =
        exported::bootstrap(runtime_path, binding_path, trust_path, requested_species, config, data, resolve);
    if (log) {
        const auto line = std::string("RACE01-PKG bootstrap result=") + (result.ok ? "ok" : "refused") +
                          " reason=" + result.reason + " species=" + (result.species.empty() ? "none" : result.species);
        log(line.c_str());
    }
}
inline void tick(DWORD thread, bool exact, uint32_t engages_before, uint32_t engages, uint32_t area, uint64_t epoch,
                 const char* module, bool loading, Logger log) {
    bootstrap_tick(thread, exact, loading, log);
    // Observe the owner-provided edge; do not subscribe or infer a missed edge from startup.
    if (!scheduler.pending) scheduler.seen = engages_before;
    const std::string mod = module ? module : "";
    bool dropped = false;
    if (!scheduler.observe(engages, area, epoch, mod, loading, dropped)) {
        if (dropped && log) log("RACE01-PKG skip reason=vm_busy result=refused pending_dropped=1");
        return;
    }
    if (config.enabled && !bootstrap_attempted) return; // retain ENGAGE until the VM-idle bootstrap frame
    api.gate = {thread, exact, config.native_ready};
    if (config.enabled && config.native_ready) {
        int depth = -1;
        if (!api.idle(depth)) return;
    }
    Frame frame{scheduler.epoch, GetCurrentThreadId() == thread, exact, mod};
    Adapter<NativeApi> engine(api);
    const auto result = runtime.apply(config, data, frame, engine);
    scheduler.pending = false;
    if (log) log(format(result).c_str());
}
} // namespace kja_race_native

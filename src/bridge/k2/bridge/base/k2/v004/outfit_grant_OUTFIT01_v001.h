#pragma once
// OUTFIT01a S1. No installed hooks. The integrator owns verified chargen/load identity.
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace kja_outfit_grant {
constexpr uint32_t invalid_object = 0x7f000000u;
inline bool object_valid(uint32_t id) {
    return id != 0 && id != invalid_object;
}
enum class Mode { off, wake, ebonhawk };
inline Mode parse_mode(const char* s) {
    if (s && std::strcmp(s, "wake") == 0) return Mode::wake;
    if (s && std::strcmp(s, "ebonhawk") == 0) return Mode::ebonhawk;
    return Mode::off; // malformed configuration must not grant
}
struct Config {
    bool enabled = false, equip = true;
    Mode mode = Mode::wake;
};
struct Choices {
    uint32_t version = 1;
    uint64_t session_epoch = 0;
    unsigned outfit_id = 0;
    bool valid = false;
};
struct Event {
    bool engage = false, loaded_save = false, protagonist = false, safe = false;
    uint64_t character_epoch = 0;
    uint32_t player = invalid_object;
    const char* module = "";
};
enum class Result {
    ignored,
    waiting,
    refused,
    already_present,
    granted,
    equipped,
    occupied,
    lookup_fault,
    create_fault,
    marker_fault,
    equip_fault
};
inline const char* name(Result r) {
    static const char* names[] = {"ignored",      "waiting",      "refused",    "already_present",
                                  "granted",      "equipped",     "occupied",   "lookup_fault",
                                  "create_fault", "marker_fault", "equip_fault"};
    return names[static_cast<unsigned>(r)];
}
inline bool module_is(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        char x = *a++, y = *b++;
        if (x >= 'A' && x <= 'Z') x = char(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z') y = char(y - 'A' + 'a');
        if (x != y) return false;
    }
    return *a == *b;
}
inline bool target(Mode mode, const char* module) {
    return mode == Mode::wake       ? module_is(module, "101per")
           : mode == Mode::ebonhawk ? module_is(module, "003ebo")
                                    : false;
}
inline bool item_name(unsigned id, char (&out)[17]) {
    out[0] = 0;
    if (id < 1 || id > 255) return false;
    const int n = std::snprintf(out, sizeof out, "kja_a_out_%u", id);
    return n > 0 && n <= 16;
}
// IO contract: open, possessed(pc,tag,outId), body(pc,outId), create(pc,resref,outId), equip_body(pc,item). False is an
// uncertain/faulted operation, never permission to retry.
class Consumer {
    Choices pending_{};
    uint64_t high_epoch_ = 0;
    bool armed_ = false;

public:
    bool armed() const { return armed_; }
    void cancel_or_load() {
        pending_ = Choices{};
        armed_ = false;
    }
    bool commit(const Choices& c) {
        if (c.version != 1 || !c.valid || !c.session_epoch || c.outfit_id < 1 || c.outfit_id > 255 ||
            c.session_epoch <= high_epoch_)
            return false;
        high_epoch_ = c.session_epoch;
        pending_ = c;
        armed_ = true;
        return true;
    }
    template <class IO> Result on_engage(const Config& cfg, const Event& e, IO& io) {
        if (e.loaded_save) {
            cancel_or_load();
            return Result::ignored;
        }
        if (!cfg.enabled || !armed_ || !e.engage) return Result::ignored;
        if (e.character_epoch != pending_.session_epoch) {
            cancel_or_load();
            return Result::refused;
        }
        if (cfg.mode == Mode::off) {
            cancel_or_load();
            return Result::ignored;
        }
        if (!target(cfg.mode, e.module)) return Result::waiting;
        // Only this generation's protagonist may consume the request; a switched party member waits.
        if (!e.protagonist || !object_valid(e.player)) return Result::waiting;
        // At most one transaction attempt at the selected ENGAGE, including fault/uncertain mutation. The caller may
        // defer dispatch until safe, but must never manufacture another ENGAGE.
        armed_ = false;
        if (!e.safe || !io.open()) return Result::refused;
        char tag[17];
        if (!item_name(pending_.outfit_id, tag)) return Result::refused;
        uint32_t found = invalid_object, body = invalid_object;
        if (!io.possessed(e.player, tag, found)) return Result::lookup_fault;
        if (object_valid(found)) return Result::already_present; // never auto-re-equip on reload/reentry
        if (!io.body(e.player, body)) return Result::lookup_fault;
        uint32_t item = invalid_object;
        if (!io.create(e.player, tag, item) || !object_valid(item)) return Result::create_fault;
        // Verify the persistent tag, not just the CreateItem return, before automatic equip.
        if (!io.possessed(e.player, tag, found) || found != item) return Result::marker_fault;
        if (!cfg.equip) return Result::granted;
        if (object_valid(body)) return Result::occupied;
        // Native creation can run scripts. Re-read the slot immediately before the equip.
        if (!io.body(e.player, body)) return Result::lookup_fault;
        if (object_valid(body)) return Result::occupied;
        if (!io.equip_body(e.player, item)) return Result::equip_fault;
        if (!io.body(e.player, body) || body != item) return Result::equip_fault;
        return Result::equipped;
    }
};
// Field adapter for the producer's published contract; no RACE01-UI file is copied or edited.
template <class T> Choices choices_from(const T& c) {
    return {c.version, c.session_epoch, unsigned(c.outfit_id), bool(c.valid)};
}
}

#if defined(_MSC_VER) && defined(_M_IX86) && !defined(OUTFIT01_PURE_ONLY)
#include "testkit_native_TESTKIT01_v001.h"
#include "chargen_wholebody_CHARGEN08_v001.h"
namespace kja_outfit_grant_native {
namespace tn = kja_testkit_native;
// Pristine ret 0xc at 0x5672b6.
constexpr uintptr_t execute_equip = 0x00566650, creature_by_id = 0x0051c100;
constexpr uint32_t body_mask = 2;
struct IO {
    bool exact_exe = false;
    DWORD game_thread = 0;
    bool gate() const { return exact_exe && game_thread && GetCurrentThreadId() == game_thread; }
    bool open() {
        if (!gate()) return false;
        __try {
            static const unsigned char expected[] = {0x55, 0x8b, 0xec, 0x81, 0xec, 0x20, 0x01, 0, 0};
            if (std::memcmp(reinterpret_cast<const void*>(execute_equip), expected, sizeof expected) != 0 &&
                !(kja_wholebody::equip_entry_owned && kja_wholebody::equip_entry_owned()))
                return false;
            tn::Vm vm{};
            return tn::open(vm) == tn::Open::ok;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool possessed(uint32_t pc, const char* tag, uint32_t& id) {
        id = tn::invalid_object;
        if (!gate()) return false;
        __try {
            tn::Vm vm{};
            tn::ItemInfo info{};
            if (tn::open(vm) != tn::Open::ok || !tn::possessed(vm, pc, tag, info)) return false;
            id = info.valid ? info.id : tn::invalid_object;
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool body(uint32_t pc, uint32_t& id) {
        id = tn::invalid_object;
        if (!gate()) return false;
        __try {
            tn::Vm vm{};
            return tn::open(vm) == tn::Open::ok && tn::in_slot(vm, tn::slot_body, pc, id);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool create(uint32_t pc, const char* resref, uint32_t& id) {
        id = tn::invalid_object;
        if (!gate()) return false;
        __try {
            tn::Vm vm{};
            tn::ItemInfo info{};
            if (tn::open(vm) != tn::Open::ok || !tn::create(vm, resref, pc, 1, true, info)) return false;
            id = info.valid ? info.id : tn::invalid_object;
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool equip_body(uint32_t pc, uint32_t item) {
        if (!open() || !kja_outfit_grant::object_valid(pc) || !kja_outfit_grant::object_valid(item)) return false;
        __try {
            tn::Vm vm{};
            uint32_t body_id = tn::invalid_object;
            if (tn::open(vm) != tn::Open::ok || !tn::in_slot(vm, tn::slot_body, pc, body_id) ||
                kja_outfit_grant::object_valid(body_id))
                return false;
            const uintptr_t app = *reinterpret_cast<uintptr_t*>(tn::app_global);
            const uintptr_t server = app ? tn::at<uintptr_t>(app, 8) : 0;
            const uintptr_t creature =
                server ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(creature_by_id)(server, pc) : 0;
            if (!creature) return false;
            // Calls the native action runner (eligibility + ownership + equip + updates), not raw inventory writes.
            const int ok = reinterpret_cast<int(__thiscall*)(uintptr_t, uint32_t, uint32_t, int)>(execute_equip)(
                creature, item, body_mask, 0);
            return ok == 1;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
};
}
#endif

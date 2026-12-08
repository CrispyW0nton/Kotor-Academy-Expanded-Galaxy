#pragma once
#include "transition_abort_core_TRABORT01_v001.h"
#include "transition_abort_pins_TRABORT01_v001.h"
#include "testkit_native_TESTKIT01_v001.h"
#include "race_package_native_RACE01_v005.h"
#include "saber_rebuild_sha_SBR2_v001.h" // pure SHA helper only; never enables SBR2
#include <vector>
namespace kja_trabort_native {
namespace tn = kja_testkit_native;
inline kja_trabort::Driver driver;
inline bool faulted = false;
inline bool handler_refused = false;
inline bool pins() {
    __try {
        for (const auto& p : code_pins)
            if (memcmp(reinterpret_cast<const void*>(p.address), p.bytes, p.size) &&
                !sblive02::acceptsVmPin(p.address, p.bytes, p.size))
                return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
    return true;
}
// Fresh exact-thread/actor/VM identity. Never nest a script or reset another job's stack.
inline bool open(DWORD thread, uint32_t expected, tn::Vm& v, uint32_t& area) {
    v = {};
    area = 0;
    if (faulted || !thread || GetCurrentThreadId() != thread ||
        GetModuleHandleW(nullptr) != reinterpret_cast<HMODULE>(0x400000) || !pins())
        return false;
    __try {
        uint32_t pc = 0;
        uintptr_t creature = 0;
        if (!kja_race_native::controlled({thread, true, true}, pc, creature) || pc != expected) return false;
        area = tn::at<uint32_t>(creature, 0x90);
        if (!area || area == tn::invalid_object) return false;
        v.vm = *reinterpret_cast<uintptr_t*>(tn::vm_global);
        if (!v.vm) return false;
        v.in = tn::at<uintptr_t>(v.vm, tn::vm_internal);
        if (!v.in || tn::at<int>(v.in, tn::in_level) != -1 || tn::depth(v) != 0) return false;
        v.cmds = tn::at<uintptr_t>(v.in, tn::in_cmds);
        if (!v.cmds) return false;
        v.table = tn::at<uintptr_t>(v.cmds, tn::cmds_table);
        if (!v.table) return false;
        for (const auto& p : handlers)
            if (reinterpret_cast<const uintptr_t*>(v.table)[p.id] != p.address ||
                memcmp(reinterpret_cast<const void*>(p.address), p.bytes, 8)) {
                handler_refused = true;
                return false;
            }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
// Same CRes lifetime/allocator boundary as the separately qualified SBR2 reader, with an independent fault state and
// only this repair's six effective resources.
inline bool& resource_fault() {
    return faulted;
}
#include "resource_lease_native_RESLEASE01_v001.inl"
inline bool read(Lease& l, void* bytes, uint32_t size) {
    __try {
        reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t, void*)>(0x711200)(l.resource, size, bytes);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}

inline bool resource_matches(const Resource& r) {
    if (faulted || !r.size || r.size > 65536) return false;
    Lease l;
    bool ok = acquire(l, r);
    if (ok) try {
            std::vector<unsigned char> bytes(r.size);
            ok = read(l, bytes.data(), r.size) && kja_sbr2_resources::sha256_hex(bytes.data(), bytes.size()) == r.sha;
        } catch (...) {
            ok = false;
        }
    const bool closed = close(l);
    return ok && closed && !faulted;
}
// Exact conditional always returns an integer. RunScript's EAX indicates VM execution, while internal+0x1c/+0x20
// contain the conditional type/value.
// 0x7024a6..0x7024c2 stores the result; 0x7024ee returns execution success.
inline bool execute(const tn::Vm& v, uint32_t pc, int& result) {
    result = -101;
    char text[33]{};
    tn::ExoStr name{};
    tn::copy_name(text, "kja_tafix", name);
    __try {
        if (tn::depth(v) != 0 || tn::at<int>(v.in, tn::in_level) != -1) return false;
        const int executed =
            reinterpret_cast<int(__thiscall*)(uintptr_t, tn::ExoStr*, uint32_t, int)>(0x6fd8d0)(v.vm, &name, pc, 1);
        if (executed != 1 || tn::depth(v) != 0 || tn::at<int>(v.in, tn::in_level) != -1 || tn::at<int>(v.in, 0x1c) != 3)
            return false;
        result = tn::at<int>(v.in, 0x20);
        return result >= -6 && result <= 2 && result != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
inline bool frame(DWORD thread, kja_trabort::Input i, void (*log)(const char*, ...)) {
    if (faulted) return false;
    if (!driver.due(i)) return false;
    if (!pins()) {
        driver.finish(-102);
        if (log) log("TRABORT01 refused native code pins; no repair executed");
        return true;
    }
    tn::Vm v{};
    uint32_t area = 0;
    if (!open(thread, i.player, v, area)) {
        if (faulted || handler_refused) {
            driver.finish(-103);
            if (log)
                log("TRABORT01 refused native VM boundary; fault=%d handlers=%d", int(faulted), int(handler_refused));
            return true;
        }
        return false; // idle waits do not consume the attempt
    }
    if (area != i.area) return false;
    for (const auto& r : resources)
        if (!resource_matches(r)) {
            driver.finish(-100);
            if (log) log("TRABORT01 refused effective resource=%s type=%u; no repair executed", r.name, r.type);
            return true;
        }
    // Resource reads do not authorize a stale actor/VM. Refresh immediately.
    tn::Vm fresh{};
    uint32_t current_area = 0;
    if (!open(thread, i.player, fresh, current_area)) {
        if (faulted || handler_refused) {
            driver.finish(-103);
            if (log)
                log("TRABORT01 refused refreshed VM boundary; fault=%d handlers=%d", int(faulted),
                    int(handler_refused));
            return true;
        }
        return false; // busy or actor change remains retryable; native faults do not
    }
    if (fresh.vm != v.vm || fresh.in != v.in || current_area != area) return false;
    int result = -101;
    const bool ok = execute(fresh, i.player, result);
    driver.finish(ok ? result : -101);
    if (log)
        log("TRABORT01 actor=%08x area=%08x result=%d vm_ok=%d state=%s", i.player, area, driver.result, int(ok),
            driver.status == kja_trabort::Status::ready ? "native_pair_selected" : "refused");
    return true;
}
}

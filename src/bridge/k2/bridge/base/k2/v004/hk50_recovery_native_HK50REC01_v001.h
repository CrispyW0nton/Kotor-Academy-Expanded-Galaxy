#pragma once
#include "hk50_recovery_core_HK50REC01_v001.h"
#include "hk50_recovery_pins_HK50REC01_v001.h"
#include "testkit_native_TESTKIT01_v001.h"
#include "race_package_native_RACE01_v005.h"
#include "combat_native_CB01_v001.h"
#include "saber_rebuild_sha_SBR2_v001.h"
#include <vector>
namespace kja_hk50_recovery_native {
namespace tn = kja_testkit_native;
namespace policy = kja_hk50_recovery;
inline policy::Driver driver;
inline bool faulted = false;
inline const char* probe_reason = "not_probed"; // diagnostics only; never authorizes execution
inline uint64_t next_probe = 0;
inline bool& resource_fault() {
    return faulted;
}
#include "resource_lease_native_RESLEASE01_v001.inl"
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
// LoadScripts 0x572fc0 / SaveScripts use CExoString[14] at +0x270, index10=death, index11=user. Accept the native
// length with/without terminator.
inline bool script_is(uintptr_t c, unsigned index, const char* wanted) {
    const auto& s = tn::at<tn::ExoStr>(c, 0x270 + index * 8);
    const size_t n = strlen(wanted);
    return s.c && (s.len == n || s.len == n + 1) && memcmp(s.c, wanted, n) == 0 && s.c[n] == 0;
}
inline bool open(DWORD thread, const policy::Input& i, tn::Vm& v, uintptr_t& hk, policy::Facts& f) {
    v = {};
    hk = 0;
    f = {};
    probe_reason = "native_boundary";
    if (faulted || !policy::usable(i) || !thread || GetCurrentThreadId() != thread ||
        GetModuleHandleW(nullptr) != reinterpret_cast<HMODULE>(0x400000) || !pins())
        return false;
    __try {
        probe_reason = "controlled_actor";
        uint32_t pc = 0;
        uintptr_t creature = 0;
        if (!kja_race_native::controlled({thread, true, true}, pc, creature) || pc != i.player ||
            tn::at<uint32_t>(creature, 0x90) != i.area)
            return false;
        probe_reason = "hk_actor_missing";
        const uintptr_t server = kja_cb_native::server();
        hk = server ? kja_cb_native::creature(server, policy::actor) : 0;
        if (!hk) return false;
        probe_reason = "hk_area_hp_dialogue";
        f.object = policy::actor;
        f.area = tn::at<uint32_t>(hk, 0x90);
        if (f.area != i.area || kja_cb_native::hp(hk) != 1 || tn::at<uint32_t>(hk, 0x54) != 0x7f000000u) return false;
        probe_reason = "original_scripts";
        f.scripts = script_is(hk, 10, "k_def_deathhk50") && script_is(hk, 11, "k_hk50_user");
        if (!f.scripts) return false;
        // Authoritative native whole-list emptiness, not a clearable head or missing0x25 alone.
        probe_reason = "queue_storage";
        if (!tn::at<uintptr_t>(hk, 0x100)) return false;
        probe_reason = "queue_nonempty";
        f.queue_empty = reinterpret_cast<int(__thiscall*)(uintptr_t)>(0x7a1780)(hk + 0x100) == 1;
        if (!f.queue_empty) return false;
        probe_reason = "vm_unavailable";
        v.vm = *reinterpret_cast<uintptr_t*>(tn::vm_global);
        if (!v.vm) return false;
        probe_reason = "vm_not_idle";
        v.in = tn::at<uintptr_t>(v.vm, tn::vm_internal);
        if (!v.in || tn::at<int>(v.in, tn::in_level) != -1 || tn::depth(v) != 0) return false;
        probe_reason = "vm_command_table";
        v.cmds = tn::at<uintptr_t>(v.in, tn::in_cmds);
        if (!v.cmds) return false;
        v.table = tn::at<uintptr_t>(v.cmds, tn::cmds_table);
        if (!v.table) return false;
        probe_reason = "handler_pins";
        for (const auto& p : handlers)
            if (reinterpret_cast<const uintptr_t*>(v.table)[p.id] != p.address ||
                memcmp(reinterpret_cast<const void*>(p.address), p.bytes, 8))
                return false;
        probe_reason = "native_open_ready";
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        probe_reason = "native_open_fault";
        faulted = true;
        return false;
    }
}
inline bool run(const tn::Vm& v, const char* resref, bool conditional, int& result) {
    result = -100;
    char text[33]{};
    tn::ExoStr name{};
    tn::copy_name(text, resref, name);
    __try {
        if (tn::depth(v) != 0 || tn::at<int>(v.in, tn::in_level) != -1) return false;
        const int executed = reinterpret_cast<int(__thiscall*)(uintptr_t, tn::ExoStr*, uint32_t, int)>(0x6fd8d0)(
            v.vm, &name, policy::actor, 1);
        if (executed != 1 || tn::depth(v) != 0 || tn::at<int>(v.in, tn::in_level) != -1) return false;
        if (conditional) {
            if (tn::at<int>(v.in, 0x1c) != 3) return false;
            result = tn::at<int>(v.in, 0x20);
        } else
            result = 1;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
inline bool queued_readback(uint32_t area) {
    __try {
        const uintptr_t server = kja_cb_native::server();
        const uintptr_t c = server ? kja_cb_native::creature(server, policy::actor) : 0;
        return c && tn::at<uint32_t>(c, 0x90) == area && script_is(c, 10, "k_def_deathhk50") &&
               script_is(c, 11, "k_hk50_user") &&
               reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x53f560)(c, 0x25) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
// Called after normal native jobs. Main owns explicit opt-in and fresh load/GUI observations. Callbacks must release
// only this exact owner and never clear its action queue; false/absent callbacks cannot authorize execution.
inline bool frame(DWORD thread, const policy::Input& i, bool (*owned)(uint32_t), bool (*yield_native)(uint32_t),
                  void (*log)(const char*, ...)) {
    if (faulted || !driver.due(i) || !owned || !yield_native) return false;
    if (i.now < next_probe && next_probe - i.now < 1000) return false;
    next_probe = i.now + 250;
    tn::Vm v{};
    uintptr_t hk = 0;
    policy::Facts f{};
    if (!open(thread, i, v, hk, f)) return false;
    for (const auto& r : resources)
        if (!resource_matches(r)) {
            driver.state = policy::State::refused;
            if (log) log("HK50REC01 refused effective resource=%s; no continuation", r.name);
            return true;
        }
    // Reacquire after all resource leases; no pointer or VM state survives that boundary.
    if (!open(thread, i, v, hk, f)) return false;
    int result = -100;
    if (!run(v, "kja_hkr_chk", true, result)) {
        driver.state = policy::State::refused;
        if (log) log("HK50REC01 preflight VM failed; no continuation");
        return true;
    }
    f.preflight = result == 1;
    if (!policy::eligible(i, f)) {
        probe_reason = "preflight_condition_false";
        return false;
    }
    if (owned(policy::actor) && !yield_native(policy::actor)) {
        probe_reason = "owner_yield_refused";
        return false;
    }
    // A release callback is not a fresh native or VM observation.
    if (!open(thread, i, v, hk, f)) return false;
    if (!run(v, "kja_hkr_chk", true, result)) {
        driver.state = policy::State::refused;
        return true;
    }
    f.preflight = result == 1;
    f.native_owner = !owned(policy::actor);
    if (!driver.consume(i, f)) {
        probe_reason = "final_guard_refused";
        return false;
    }
    if (log)
        log("HK50REC01 explicit recovery actor=%08x area=%08x generation=%u; original latch kept; native continuation starting",
            policy::actor, i.area, i.load_generation);
    const bool executed = run(v, "kja_hkr_run", false, result);
    const bool queued = executed && queued_readback(i.area) && !faulted;
    driver.finish(queued);
    if (log)
        log("HK50REC01 actor=%08x executed=%d native_queued_0x25=%d result=%s; no automatic retry", policy::actor,
            int(executed), int(queued), queued ? "countdown_queued" : "refused_or_uncertain");
    return true;
}
}

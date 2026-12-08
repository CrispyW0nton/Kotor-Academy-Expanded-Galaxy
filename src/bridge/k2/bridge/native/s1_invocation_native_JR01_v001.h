#pragma once
// Fixed S1 entry/capture publication for the root-owned shared-site transaction. No installer, site writer, game call,
// resource lookup or replacement authority.
#include "headdispatch_owner_M17_v001.h"
#include "hair_observer_shim_JR01_v001.h"
#include <windows.h>
#include <cstring>
#include "headtex_native_HEADTEX01_v011.h"
#include "headtex_registry_HEADREG01_v001.h"
#include "s1_transaction_core_JR01_v001.h"
namespace kja_s1_invocation {
namespace D = kja_headdispatch_proposal;
namespace O = kja_headdispatch_owner;
namespace S = kja_hair_observer_shim;
inline constexpr uint64_t source_contract = 0x4a52303100030001ull;
inline constexpr char exact_sha[] = "306f3cf9c45b8d9a086afe10964a3512fc202477d7f8398511b297550990ae51";
inline constexpr uint32_t image_base = 0x400000, text_rva = 0x1000, text_bytes = 5785256;
struct EntryPlan {
    uint32_t version = 1, size = sizeof(EntryPlan);
    uint64_t source_revision = source_contract, revision = 0;
    uint32_t site = 0x85b50a, resume = 0x85b50f;
    uintptr_t entry = 0;
    unsigned char before[5]{0x8b, 0x42, 0x78, 0xff, 0xd0}, after[5]{};
    uint32_t shared_sites[3]{0x76d200, 0x85a78c, 0x85d430};
    uint32_t shared_sizes[3]{6, 5, 5};
};
enum class Intent : uint32_t { dry_run = 1, apply = 2 };
// Root supplies these attestations only after its fresh loaded-process, source. The DLL checks exact values/current
// fixed spans but performs no patch itself.
struct Admission {
    uint32_t version = 1, size = sizeof(Admission);
    uint64_t source_revision = source_contract, expected_revision = 0, idempotency_key = 0;
    Intent intent = Intent::dry_run;
    uint32_t process = 0, thread = 0;
    uintptr_t entry = 0;
    bool loaded_exe_verified = false, shared_owner_verified = false, rollback_prepared = false,
         observation_only = false;
    char exe_sha[65]{};
    unsigned char headtex_bytes[3][6]{};
};
struct Status {
    uint32_t version = 1, size = sizeof(Status);
    uint64_t source_revision = source_contract, revision = 0, attempts = 0, delivered = 0, refused = 0, faults = 0;
    bool configured = false, enabled = false, faulted = false, busy = false, full_identity_ready = false,
         model_resolver_ready = false, recovery_ready = false, hair_selection_ready = false;
    D::InvocationObservation last{};
};
struct Runtime {
    O::Owner owner{};
    DWORD thread = 0;
    bool configured = false, exact = false, enabled = false, faulted = false, busy = false, current = false;
    uint64_t revision = 0, last_key = 0, last_expected = 0, serial = 0, last_delivered = 0, attempts = 0, delivered = 0,
             refused = 0, faults = 0;
    D::InvocationObservation active{}, events[64]{};
    bool on_thread() const noexcept { return configured && thread && GetCurrentThreadId() == thread; }
    static bool thread_service(void* p) noexcept { return static_cast<Runtime*>(p)->on_thread(); }
    static bool current_service(void* p, const D::InvocationObservation& e) noexcept {
        const auto& r = *static_cast<Runtime*>(p);
        return r.on_thread() && e.native_thread == r.thread && r.enabled && r.busy && r.current &&
               D::same_invocation(e, r.active);
    }
    static void receive(void* p, const D::InvocationObservation& e) {
        auto& r = *static_cast<Runtime*>(p);
        r.events[(e.serial - 1) % 64] = e;
        r.last_delivered = e.serial;
        ++r.delivered;
    }
    bool configure(DWORD game_thread, const char* measured_sha) {
        if (configured || !game_thread || game_thread != GetCurrentThreadId() || !measured_sha ||
            std::strcmp(measured_sha, exact_sha))
            return false;
        thread = game_thread;
        configured = true;
        exact = true;
        O::InvocationServices services;
        services.context = this;
        services.on_thread = thread_service;
        services.current = current_service;
        if (!owner.configure_invocation(services)) {
            configured = exact = false;
            return false;
        }
        return true;
    }
    void fault() noexcept {
        ++faults;
        faulted = true;
        enabled = false;
        busy = current = false;
        owner.abort_invocation();
    }
    // A bounded POD-only native read. No actor, descriptor, area or head lifetime is guessed.
    static bool capture(const S::Frame* frame, D::InvocationObservation& out, uint64_t sequence,
                        DWORD thread_id) noexcept {
        if (!frame || !sequence || !thread_id) return false;
        __try {
            out = {};
            out.serial = sequence;
            out.native_thread = thread_id;
            out.site_rva = 0x45b50a;
            out.resume_rva = 0x45b50f;
            out.call_slot = 0x78;
            out.origin = D::InvocationOrigin::retained_s1_unclassified;
            out.raw_fe = frame->original_args[1];
            out.raw_model_type = frame->original_args[2];
            std::memcpy(out.native_model.bytes, reinterpret_cast<const void*>(frame->original_args[0]), 16);
            const uint32_t target = *reinterpret_cast<const uint32_t*>(uintptr_t(frame->edx) + 0x78);
            if (target >= image_base + text_rva && target - image_base - text_rva < text_bytes) {
                out.native_call_rva = target - image_base;
                out.native_call_in_exact_text = true;
            }
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    void dispatch(S::Frame* frame) noexcept {
        if (!on_thread() || !enabled || faulted) return;
        ++attempts;
        if (busy) {
            ++refused;
            return;
        }
        if (serial == ~uint64_t(0)) {
            fault();
            return;
        }
        busy = true;
        try {
            D::InvocationObservation event{};
            if (!capture(frame, event, ++serial, thread)) {
                fault();
                return;
            }
            active = event;
            current = true;
            if (!owner.observe_invocation(event)) ++refused;
            if (!owner.api().invocation_observer_qualified) {
                fault();
                return;
            }
            current = busy = false;
            active = {};
        } catch (...) {
            fault();
        }
    }
};
inline Runtime runtime{};
inline void __cdecl precall(S::Frame* frame) {
    __try {
        runtime.dispatch(frame);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        runtime.fault();
    }
}
inline bool plan(EntryPlan* out) {
    if (!out) return false;
    EntryPlan p;
    p.revision = runtime.revision;
    p.entry = reinterpret_cast<uintptr_t>(&S::detour);
    p.after[0] = 0xe9;
    const uint32_t offset = uint32_t(p.entry) - p.site - 5;
    std::memcpy(p.after + 1, &offset, 4);
    *out = p;
    return true;
}
inline bool admission_values(const Admission& a, const EntryPlan& p) noexcept {
    return runtime.on_thread() && runtime.exact && !runtime.faulted && !runtime.busy && a.version == 1 &&
           a.size == sizeof(Admission) && a.source_revision == source_contract &&
           a.expected_revision == runtime.revision && a.idempotency_key && a.process == GetCurrentProcessId() &&
           a.thread == runtime.thread && a.entry == p.entry &&
           (a.intent == Intent::dry_run || a.intent == Intent::apply) && a.loaded_exe_verified &&
           a.shared_owner_verified && a.rollback_prepared && a.observation_only &&
           !std::memcmp(a.exe_sha, exact_sha, sizeof exact_sha);
}
#include "s1_transaction_native_JR01_v001.h"
inline bool current_spans(const Admission& a, const EntryPlan& p) noexcept {
    return shared_owner_current(a, p) && s1_memory.matches(0, false);
}
inline bool arm(const Admission* request) {
    if (!request) return false;
    const Admission a = *request;
    EntryPlan p;
    if (!plan(&p)) return false;
    if (runtime.enabled && a.intent == Intent::apply && a.idempotency_key == runtime.last_key &&
        a.expected_revision == runtime.last_expected) {
        Admission retry = a;
        retry.expected_revision = runtime.revision;
        return admission_values(retry, p) && s1_transaction.installed && current_spans(retry, p) &&
               S::subscriber == precall;
    }
    if (runtime.enabled || !admission_values(a, p) || !shared_owner_current(a, p) ||
        !s1_transaction.preflight(s1_memory) || (S::subscriber && S::subscriber != precall))
        return false;
    if (a.intent == Intent::dry_run) return true;
    if (!runtime.owner.qualify_invocation_observer(true)) return false;
    D::Subscriber sub;
    sub.consumer = D::Consumer::hair;
    sub.context = &runtime;
    sub.observe_invocation = Runtime::receive;
    if (!runtime.owner.subscribe(sub)) {
        runtime.owner.qualify_invocation_observer(false);
        return false;
    }
    // Entry remains pass-through until the single transaction has verified bytes/protection/flush.
    if (!s1_transaction.apply(s1_memory)) {
        runtime.owner.unsubscribe(D::Consumer::hair);
        runtime.owner.qualify_invocation_observer(false);
        runtime.fault();
        transaction_log(
            s1_transaction.poisoned
                ? "JR01 S1 transaction rollback UNVERIFIED; observer off; retain code; root must inspect before continuing"
                : "JR01 S1 transaction refused/rolled back; observer off");
        return false;
    }
    runtime.last_key = a.idempotency_key;
    runtime.last_expected = a.expected_revision;
    ++runtime.revision;
    runtime.enabled = true;
    S::subscriber = precall;
    transaction_log("JR01 S1 single-owner transaction installed; anonymous observation only");
    return true;
}
inline bool stop(uint64_t expected_revision, uint64_t idempotency_key) {
    if (!runtime.on_thread() || runtime.busy || !idempotency_key) return false;
    if (!runtime.enabled && !s1_transaction.installed && runtime.last_key == idempotency_key &&
        runtime.last_expected == expected_revision)
        return true;
    if (expected_revision != runtime.revision || (S::subscriber && S::subscriber != precall)) return false;
    runtime.enabled = false;
    S::subscriber = nullptr;
    const bool unsubscribed = runtime.owner.unsubscribe(D::Consumer::hair),
               withdrawn = runtime.owner.qualify_invocation_observer(false);
    const bool restored = s1_transaction.restore(s1_memory);
    if (!restored || !unsubscribed || !withdrawn) {
        runtime.fault();
        transaction_log("JR01 S1 stop/rollback UNVERIFIED; observer off; code retained; root inspection required");
        return false;
    }
    runtime.last_key = idempotency_key;
    runtime.last_expected = expected_revision;
    ++runtime.revision;
    transaction_log("JR01 S1 single-owner transaction restored original site/protection; observer off");
    return true;
}
inline bool status(Status* out) {
    if (!out || !runtime.on_thread()) return false;
    Status s;
    s.revision = runtime.revision;
    s.attempts = runtime.attempts;
    s.delivered = runtime.delivered;
    s.refused = runtime.refused;
    s.faults = runtime.faults;
    s.configured = runtime.configured;
    s.enabled = runtime.enabled;
    s.faulted = runtime.faulted;
    s.busy = runtime.busy;
    if (runtime.last_delivered) s.last = runtime.events[(runtime.last_delivered - 1) % 64];
    *out = s;
    return true;
}
inline bool read(uint64_t serial, D::InvocationObservation* out) {
    if (!out || !runtime.on_thread() || !serial) return false;
    const auto& e = runtime.events[(serial - 1) % 64];
    if (e.serial != serial) return false;
    *out = e;
    return true;
}
struct RootAPI {
    uint32_t version = 1, size = sizeof(RootAPI);
    uint64_t source_revision = source_contract;
    bool (*entry_plan)(EntryPlan*) = plan;
    bool (*arm_observation)(const Admission*) = arm;
    bool (*stop_observation)(uint64_t, uint64_t) = stop;
    bool (*snapshot)(Status*) = status;
    bool (*read_observation)(uint64_t, D::InvocationObservation*) = read;
};
}
extern "C" {
__declspec(dllexport) inline kja_s1_invocation::RootAPI KjaS1InvocationObserverV1{};
}

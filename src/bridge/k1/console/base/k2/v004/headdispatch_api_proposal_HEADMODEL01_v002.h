#pragma once
// No hook installation, allocation or native calls. ABI 1 is provisional until the dispatcher owner accepts it.
#include <cstdint>
#include <cstring>
#include <type_traits>
namespace kja_headdispatch_proposal {
constexpr uint32_t abi_version = 4; // Exclusive HAIR observer candidate; not deployed ABI.
constexpr uintptr_t resolver_site = 0x0085b50a, resolver_resume = 0x0085b50f;
constexpr unsigned char resolver_bytes[5] = {0x8b, 0x42, 0x78, 0xff, 0xd0};
constexpr const char* reservation = "RES:RT-RE_CG6APPLY_resolver";
constexpr uintptr_t head_post_site = 0x0085a78c, alignment_post_site = 0x0085d430;
struct ResRef {
    union {
        char bytes[16]{};
        uint32_t alignment_words[4];
    };
};
static_assert(sizeof(ResRef) == 16 && std::is_trivially_copyable<ResRef>::value, "native CResRef value");
struct Identity {
    uint32_t creature_id = 0;
    uint64_t area_epoch = 0, head_generation = 0;
};
inline bool same(const Identity& a, const Identity& b) {
    return a.creature_id == b.creature_id && a.area_epoch == b.area_epoch && a.head_generation == b.head_generation;
}
enum class Provenance : uint32_t { unknown = 0, preview_bit0 = 1, game_bit1 = 2 };
inline bool known(Provenance p) {
    return p == Provenance::preview_bit0 || p == Provenance::game_bit1;
}
inline bool valid(const Identity& i) {
    return i.creature_id != 0 && i.area_epoch != 0 && i.head_generation != 0;
}
enum class Consumer : uint32_t { cg6_apply = 1, headmodel = 2, hair = 4 }; // 3 permanently retired; never reuse.
// Fixed owner ordering: CG6 first refusal, HEADMODEL second, HAIR observer last.
inline unsigned rank(Consumer c) {
    return c == Consumer::cg6_apply ? 100u : c == Consumer::headmodel ? 200u : c == Consumer::hair ? 400u : 0xffffffffu;
}
inline bool may_resolve(Consumer c) {
    return c == Consumer::cg6_apply || c == Consumer::headmodel;
}
inline bool may_finalize(Consumer c) {
    return c == Consumer::headmodel;
}
inline bool may_observe_resolve(Consumer c) {
    return c == Consumer::hair;
}
struct ResolveEvent {
    Identity identity{};
    uint64_t serial = 0;
    uint16_t appearance = 0xffff;
    uint8_t descriptor_head = 0xff, model_type = 0;
    Provenance provenance = Provenance::unknown;
    ResRef native_model{};
};
enum class InvocationOrigin : uint32_t { unknown = 0, retained_s1_unclassified = 1 };
struct InvocationObservation {
    uint64_t serial = 0;
    uint32_t native_thread = 0, site_rva = 0, resume_rva = 0, call_slot = 0, native_call_rva = 0;
    uint32_t raw_fe = 0, raw_model_type = 0;
    InvocationOrigin origin = InvocationOrigin::unknown;
    ResRef native_model{};
    // Unknown identity is explicit and cannot be supplied by this capture path.
    Identity identity{};
    bool actor_known = false, area_known = false, head_generation_known = false, native_call_in_exact_text = false;
};
inline bool anonymous(const InvocationObservation& e) {
    return !e.actor_known && !e.area_known && !e.head_generation_known && !e.identity.creature_id &&
           !e.identity.area_epoch && !e.identity.head_generation;
}
inline bool same_invocation(const InvocationObservation& a, const InvocationObservation& b) {
    return a.serial == b.serial && a.native_thread == b.native_thread && a.site_rva == b.site_rva &&
           a.resume_rva == b.resume_rva && a.call_slot == b.call_slot && a.native_call_rva == b.native_call_rva &&
           a.raw_fe == b.raw_fe && a.raw_model_type == b.raw_model_type && a.origin == b.origin &&
           a.native_call_in_exact_text == b.native_call_in_exact_text && anonymous(a) && anonymous(b) &&
           !std::memcmp(a.native_model.bytes, b.native_model.bytes, 16);
}
struct ResolveReply {
    bool replace = false;
    ResRef model{};
};
struct ModelResult {
    ResolveEvent request{};
    ResRef applied_model{};
    bool native_success = false;
};
struct FinalFE {
    Identity identity{};
    uint64_t serial = 0;
    uint16_t appearance = 0xffff;
    Provenance provenance = Provenance::unknown;
    int alignment = 100, tier = 0;
    ResRef applied_model{}, final_applied_fe{};
    bool native_complete = false, effective_ref_known = false;
    // Informational only. They MUST NOT gate delivery.
    bool headtex_enabled = false, headtex_has_row = false, logging_enabled = false;
};
struct CanvasReply {
    bool apply = false, rebuild_required = false;
    ResRef canvas{};
};
struct FinalReply {
    bool rebuild_required = false;
};
enum class ReleaseReason : uint32_t {
    fe_unload,
    full_unload,
    preview_before_rebuild,
    preview_leave,
    area_exit,
    creature_destroy
};
struct ReleaseEvent {
    Identity identity{};
    uint64_t serial = 0;
    ReleaseReason reason = ReleaseReason::fe_unload;
};
struct Subscriber {
    Consumer consumer = Consumer::headmodel;
    void* context = nullptr;
    ResolveReply (*resolve)(void*, const ResolveEvent&) = nullptr;
    void (*model_loaded)(void*, const ModelResult&) = nullptr;
    // HEADMODEL-only pre-final phase, after native + HEADTEX. Owner applies FE, updates final_applied_fe on success,
    // then publishes one immutable event.
    CanvasReply (*finalize_fe)(void*, const FinalFE&) = nullptr;
    FinalReply (*after_final_fe)(void*, const FinalFE&) = nullptr;
    void (*before_release)(void*, const ReleaseEvent&) = nullptr;
    void (*observe_resolve)(void*, const ResolveEvent&) = nullptr; // Read-only HAIR observer; never a ResolveReply.
    void (*observe_invocation)(void*, const InvocationObservation&) = nullptr;
};
// Version/size checked, registration game-thread-only and transactional. No opaque engine pointer is ever passed to or
// retained by a subscriber.
struct OwnerAPI {
    uint32_t version = abi_version, size = sizeof(OwnerAPI);
    void* owner = nullptr;
    bool (*subscribe)(void*, const Subscriber&) = nullptr;
    bool (*unsubscribe)(void*, Consumer) = nullptr; // drain release before removal
    bool resolver_qualified = false, final_fe_qualified = false, release_qualified = false;
    bool recovery_qualified = false;          // native model + painted texture before presentation
    bool resolver_observer_qualified = false; // Separate from model replacement/final/release readiness.
    bool (*observe_resolve)(void*, const ResolveEvent&) = nullptr;
    void (*observer_fault)(void*) noexcept = nullptr;
    bool invocation_observer_qualified = false;
    bool (*observe_invocation)(void*, const InvocationObservation&) = nullptr;
};
inline bool compatible(const OwnerAPI& a) {
    return a.version == abi_version && a.size == sizeof(OwnerAPI) && a.owner && a.subscribe && a.unsubscribe &&
           a.resolver_qualified && a.final_fe_qualified && a.release_qualified;
}
inline bool observer_compatible(const OwnerAPI& a) {
    return a.version == abi_version && a.size == sizeof(OwnerAPI) && a.owner && a.subscribe && a.unsubscribe &&
           a.resolver_observer_qualified && a.observe_resolve && a.observer_fault;
}
inline bool invocation_compatible(const OwnerAPI& a) {
    return a.version == abi_version && a.size == sizeof(OwnerAPI) && a.owner && a.subscribe && a.unsubscribe &&
           a.invocation_observer_qualified && a.observe_invocation && a.observer_fault;
}
} // namespace kja_headdispatch_proposal

#pragma once
// Pure transaction used by the retail adapter and the injected-fault fixture. IO catches engine SEH at each individual
// boundary, before returning here.
namespace kja_chargen6 {
#ifdef _WIN32
// No C++ owners on this SEH frame. The same boundary is used by NativeIO and tests.
inline bool invoke_seh(bool (*call)(void*), void* context, unsigned long& code) {
    code = 0;
    __try {
        return call(context);
    } __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
#endif
// Optional observation runs before restore, while the failed state still exists.
template <class IO, class Descriptor, class State>
inline auto failed_apply_event(IO& io, const Descriptor& d, bool changed, const State& before, int)
    -> decltype(io.failed_apply(d, changed, before), void()) {
    io.failed_apply(d, changed, before);
}
template <class IO, class Descriptor, class State>
inline void failed_apply_event(IO&, const Descriptor&, bool, const State&, long) {}
// A retail adapter may compare its native-derived descriptor fields by policy. Older/pure IOs, and NativeIO's B-type
// branch, retain exact byte equality.
template <class IO, class Descriptor>
inline auto applied_descriptor_equal(IO& io, const Descriptor& desired, const Descriptor& actual, int)
    -> decltype(io.descriptor_matches(desired, actual), bool()) {
    return io.descriptor_matches(desired, actual);
}
template <class IO, class Descriptor>
inline bool applied_descriptor_equal(IO&, const Descriptor& desired, const Descriptor& actual, long) {
    return actual == desired;
}
template <class State> struct AppearanceTransaction {
    State good{};
    State owner{};
    bool owner_valid = false;
    bool valid = false, blocked = false, active = false;
    unsigned rollbacks = 0;

    template <class IO> bool restore(IO& io, const State& target) {
        State now;
        if (!io.snapshot(now) || !target.identity.same(now.identity)) return false;
        // Engine caches the requested row before all construction has finished. Invalidate that cache so restoring the
        // same row really rebuilds FF.
        if (!io.force_rebuild()) return false;
        if (!io.apply_raw(target.descriptor)) return false;
        if (!io.write_appearance(target.appearance) || !io.set_portrait(target.portrait_id)) return false;
        State after;
        return io.snapshot(after) && target.identity.same(after.identity) &&
               applied_descriptor_equal(io, target.descriptor, after.descriptor, 0) &&
               after.appearance == target.appearance && after.portrait_id == target.portrait_id && io.models_present();
    }

    template <class IO, class Descriptor> bool apply(IO& io, const Descriptor& desired) {
        if (active) return false;
        State before;
        if (!io.snapshot(before)) {
            blocked = true;
            return false;
        }
        if (owner_valid &&
            (owner.identity.creature != before.identity.creature || owner.identity.stats != before.identity.stats ||
             owner.identity.actor != before.identity.actor)) {
            valid = false;
            blocked = false;
        }
        owner = before;
        owner_valid = true;
        if (valid && !good.identity.same(before.identity)) {
            const bool replacement = good.identity.creature != before.identity.creature ||
                                     good.identity.stats != before.identity.stats ||
                                     good.identity.actor != before.identity.actor;
            valid = false;
            if (replacement) blocked = false;
        }
        if (blocked) return false;
        if (io.models_present()) {
            good = before;
            valid = true;
        }
        // Refuse before mutation if no validated rollback target exists.
        if (!valid) {
            blocked = true;
            return false;
        }
        active = true;
        // "changed" is successful native application/completion, not a byte delta. Same-row reapplication is valid;
        // native failure must still roll back.
        const bool changed = io.apply_raw(desired);
        State after;
        const bool ok = changed && io.snapshot(after) && before.identity.same(after.identity) &&
                        applied_descriptor_equal(io, desired, after.descriptor, 0) && io.models_present();
        if (ok) {
            good = after;
            active = false;
            return true;
        }
        failed_apply_event(io, desired, changed, before, 0);
        ++rollbacks;
        const bool recovered = restore(io, good);
        active = false;
        blocked = !recovered;
        return false;
    }
};
}

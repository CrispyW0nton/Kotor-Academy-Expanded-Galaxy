// Intentionally no include guard: instantiated inside each independent native reader namespace. No standard includes or
// native calls in this policy core.
namespace lease_core {
struct Lease {
    uintptr_t storage = 0, manager = 0, resource = 0;
    bool constructed = false, borrowed = false, reference_owned = false, demanded = false;
    bool uncertain = false, quarantined = false, closed = false;
};
struct Counts {
    uint32_t demands = 0, references = 0;
    bool attached = false;
};
template <class Ops> bool retain(Lease& l, Ops& ops) {
    if (!l.quarantined) {
        l.quarantined = true;
        ops.quarantine(l);
    }
    return false;
}
template <class Ops> bool close(Lease& l, Ops& ops) {
    if (l.quarantined) return false;
    if (l.closed) return true;
    if (l.uncertain) return retain(l, ops);
    Counts before{}, after{};
    if (l.demanded) {
        if (!ops.counts(l, before) || !before.demands) return retain(l, ops);
        // No retries after a call that might have partially executed.
        if (!ops.release_demand(l)) return retain(l, ops);
        l.demanded = false;
        if (!ops.counts(l, after) || after.demands + 1 != before.demands) return retain(l, ops);
    }
    if (l.reference_owned) {
        if (!ops.counts(l, before) || !before.references) return retain(l, ops);
        if (!ops.release_reference(l)) return retain(l, ops);
        l.reference_owned = false;
        if (!ops.counts(l, after) || after.references + 1 != before.references) return retain(l, ops);
    }
    if (l.resource) {
        if (!ops.counts(l, after)) return retain(l, ops);
        if (l.borrowed) {
            // Native zero-reference resources can still have legitimate demand owners. Those remain engine-owned; our single
            // demand/reference is already gone.
            if (!after.references && !after.demands) {
                if (after.attached || !ops.destroy_borrowed(l)) return retain(l, ops);
            }
            l.resource = 0;
            l.borrowed = false;
        } else if (l.constructed) {
            // We cannot hand our allocation to another native owner or free it while still attached to a resource key. Retain it
            // until process exit on doubt.
            if (after.references || after.demands || after.attached) return retain(l, ops);
            if (!ops.destroy_constructed(l)) return retain(l, ops);
            l.constructed = false;
            l.resource = 0;
        }
    }
    if (l.storage) {
        if (!ops.free_storage(l)) return retain(l, ops);
        l.storage = 0;
    }
    l.closed = true;
    return true;
}
}

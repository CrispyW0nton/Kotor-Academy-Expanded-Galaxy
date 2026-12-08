#pragma once
#include <cstdint>
// Pointer values are identity tokens only. IO must resolve a CURRENT tree before every write. This helper never
// dereferences an address retained from a draw.
namespace kja_fpv02 {
inline bool requested = false;
inline unsigned hook_seen = 0;
inline bool available() {
    return requested && (hook_seen & 3u) == 3u;
}
inline bool pass_available(bool shadow) {
    return available() && (!shadow || (hook_seen & 12u) == 12u);
}
enum class Pass { draw, shadow };
struct Owner {
    uintptr_t module = 0, gob = 0, model = 0, root = 0;
    uint32_t actor = 0, area = 0, epoch = 0, generation = 0;
    bool same(const Owner& b) const {
        return module == b.module && gob == b.gob && model == b.model && root == b.root && actor == b.actor &&
               area == b.area && epoch == b.epoch && generation == b.generation;
    }
};
struct Part {
    uintptr_t address = 0, node = 0, parent = 0, children = 0, vtable = 0;
    uint32_t count = 0;
    uint8_t visible = 0;
    bool same(const Part& b) const {
        return address && address == b.address && node == b.node && parent == b.parent && children == b.children &&
               vtable == b.vtable && count == b.count;
    }
};
// Require a rendered arm with an unbroken chain of visible instance parts.
template <class Tree> bool fp365_visible(const Tree& tree, unsigned i) {
    while (i < tree.count) {
        const auto& p = tree.nodes[i].part;
        if (!p.visible) return false;
        if (!p.parent) return i == 0;
        unsigned next = i;
        while (next && tree.nodes[next - 1].part.address != p.parent) --next;
        if (!next) return false;
        i = next - 1;
    }
    return false;
}
struct Snapshot {
    Owner owner{};
    Part root{}, torso{}, left{}, right{}, cape{};
    bool arms = false;
};
// Snapshot nodes are in validated parent-before-child order in both body readers.
template <class SnapshotT> bool visible_arm(const SnapshotT& s, unsigned i) {
    while (i < s.count) {
        const auto& part = s.nodes[i].part;
        if (!part.visible) return false;
        if (!part.parent) return i == 0;
        unsigned parent = i;
        while (parent && s.nodes[parent - 1].part.address != part.parent) --parent;
        if (!parent) return false;
        i = parent - 1;
    }
    return false;
}
struct Transaction {
    Owner owner{};
    Part target{}, second{};
    uintptr_t call_frame = 0;
    bool torso = false, masked = false, second_masked = false;
    void clear() { *this = {}; }
    bool active() const { return call_frame != 0; }
    // Root/arms are never made visible. A zero written by native code before this call stays zero. An unqualified body
    // keeps its native visibility.
    template <class IO> bool begin(Pass pass, uintptr_t bp, const Snapshot& s, IO& io, bool full_body = false) {
        if (!s.arms || !s.root.visible || (!s.left.visible && !s.right.visible)) return false;
        if (active() || !bp || !s.owner.module || !s.owner.gob || !s.root.address) return false;
        if (!s.arms || (!s.left.visible && !s.right.visible)) return false;
        if (pass == Pass::shadow) {
            owner = s.owner;
            target = s.root;
            call_frame = bp;
            return true;
        }
        if (!s.root.visible) return true;
        // FPALL: a qualified three/four-leaf legacy body needs no visibility writes in full-body mode. Preserve any
        // existing native invisibility.
        if (pass == Pass::draw && s.arms && full_body) return true;
        const bool select_torso = pass == Pass::draw && s.arms;
        // IO may alias the caller's snapshot; retain the observed values BEFORE the first mutation, including the
        // general fixture/adapter contract.
        const auto p = select_torso ? s.torso : s.root;
        const auto extra = select_torso ? s.cape : Part{};
        const auto owner_before = s.owner;
        if (!p.address) return false;
        if (extra.address && (extra.address == p.address || extra.address == s.root.address ||
                              extra.address == s.left.address || extra.address == s.right.address))
            return false;
        if (!p.visible && (!extra.address || !extra.visible)) return true;
        owner = owner_before;
        target = p;
        second = extra;
        call_frame = bp;
        torso = select_torso;
        if (p.visible) {
            if (!io.write_if(owner_before, p, p.visible, 0)) {
                clear();
                return false;
            }
            masked = true;
        }
        if (extra.address && extra.visible) {
            if (!io.write_if(owner_before, extra, extra.visible, 0)) {
                // IO must freshly resolve identity, including rollback. If that write cannot complete, retain the first
                // mask for the end hook.
                if (masked && io.write_if(owner_before, p, 0, p.visible)) masked = false;
                if (!masked) clear();
                return false;
            }
            second_masked = true;
        }
        return true;
    }
    // A nested unrelated return cannot release an outer transaction. A newer visible byte wins. Same-value/ABA writes
    // by an unknown concurrent writer cannot be observed from a byte; native pass ordering is a required gate.
    template <class IO> bool end(uintptr_t bp, const Snapshot& current, IO& io) {
        if (!active() || bp != call_frame) return false;
        const Transaction old = *this;
        clear();
        const auto& p = old.torso ? current.torso : current.root;
        if (!old.owner.same(current.owner)) return false;
        bool ok = true;
        if (old.masked && (!old.target.same(p) || !io.write_if(current.owner, p, 0, old.target.visible))) ok = false;
        // A conflict on one leaf must not strand the other unchanged leaf.
        if (old.second_masked &&
            (!old.second.same(current.cape) || !io.write_if(current.owner, current.cape, 0, old.second.visible)))
            ok = false;
        return ok;
    }
};
}

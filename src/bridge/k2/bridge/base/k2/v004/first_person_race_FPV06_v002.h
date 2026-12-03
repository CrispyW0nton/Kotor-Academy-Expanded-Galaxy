#pragma once
// BODY01-F S2: visibility transaction core; native IO is a separately gated adapter.
// Retains the v001 race policy. No address is dereferenced here, no camera or
// native state is accessed, and the default Gates refuses every begin.
#include "first_person_race_FPV06_v001.h"
#include "first_person_visibility_FPV02_v001.h"
#include <cstring>
#include <utility>

namespace kja_fpv06_tx {
using Owner = kja_fpv02::Owner;
using Part = kja_fpv02::Part;
using Pass = kja_fpv02::Pass;
constexpr unsigned capacity = 128;
struct Node {
    Part part{};
    char name[65]{};
    bool rendered = false;
    uint8_t reserved_children = 0; // FPJOINT01: fpj_ leaf children skipped by the walk (still in part.count)
};
// A fresh, complete preorder tree, including non-rendering bones. Names are
// copied, never borrowed from native storage. Owner fields include area, model,
// equipment/ownership epoch and generation. IO must invalidate them on reuse.
struct Snapshot {
    Owner owner{};
    char model[33]{};
    Node nodes[capacity]{};
    unsigned count = 0;
    float eye_height_m = 0;
    bool eye_same_generation = false;
    uint64_t module_generation = 0, cache_generation = 0;
    uint32_t equipment_revision = 0;
    uintptr_t creature = 0, scene = 0;
};
struct Gates {
    bool enabled = false, first_person = false, exact_exe = false;
    bool game_thread = false, pose_qualified = false, both_pass_hooks = false;
    // Native same-value/ABA visibility writes cannot be detected from a byte.
    // This gate requires qualified ordering with FPV02, DISM and both passes.
    bool exclusive_visibility_writer = false;
    bool allowed() const {
        return enabled && first_person && exact_exe && game_thread &&
            pose_qualified && both_pass_hooks && exclusive_visibility_writer;
    }
};
inline bool text(const char* s, unsigned n) {
    return s[0] && std::memchr(s, 0, n) != nullptr;
}
inline bool valid(const Snapshot& s) {
    if (!s.owner.module || !s.owner.gob || !s.owner.model || !s.owner.root ||
        !text(s.model, sizeof(s.model)) || !s.count || s.count > capacity ||
        s.nodes[0].part.address != s.owner.root || s.nodes[0].part.parent) return false;
    unsigned children[capacity]{};
    for (unsigned i = 0; i < s.count; ++i) {
        const auto& n = s.nodes[i]; const auto& p = n.part;
        if (!p.address || !p.node || !p.vtable || !text(n.name, sizeof(n.name)) ||
            p.count >= capacity || (p.count && !p.children)) return false;
        for (unsigned j = 0; j < i; ++j)
            if (p.address == s.nodes[j].part.address || p.node == s.nodes[j].part.node ||
                kja_fpv06::ieq(n.name, s.nodes[j].name)) return false;
        if (i) {
            unsigned parent = i;
            for (unsigned j = 0; j < i; ++j)
                if (s.nodes[j].part.address == p.parent) { parent = j; break; }
            if (parent == i) return false; // orphan, cycle or non-preorder input
            ++children[parent];
        }
    }
    for (unsigned i = 0; i < s.count; ++i)
        if (children[i] + s.nodes[i].reserved_children != s.nodes[i].part.count) return false; // FPJOINT01
    return true;
}
inline bool same_tree(const Snapshot& a, const Snapshot& b) {
    if (!valid(b) || !a.owner.same(b.owner) || a.module_generation != b.module_generation ||
        a.cache_generation != b.cache_generation || a.equipment_revision != b.equipment_revision ||
        a.creature != b.creature || a.scene != b.scene || a.count != b.count ||
        std::strcmp(a.model, b.model)) return false;
    for (unsigned i = 0; i < a.count; ++i)
        if (!a.nodes[i].part.same(b.nodes[i].part) ||
            std::strcmp(a.nodes[i].name, b.nodes[i].name) ||
            a.nodes[i].rendered != b.nodes[i].rendered) return false;
    return true;
}
enum class Begin { refused, active, rolled_back, pending_restore, abandoned };
enum class Finish { inactive, wrong_frame, restored, conflict, pending, abandoned };

class Transaction {
    Snapshot saved_{};
    bool pending_[capacity]{};
    uintptr_t frame_ = 0;
    Pass pass_ = Pass::draw;
    unsigned pending_count_ = 0;
    bool conflict_ = false;
    void clear() { saved_ = {}; frame_ = 0; pending_count_ = 0; conflict_ = false;
        for (auto& x : pending_) x = false; }
    template<class IO> Finish restore(IO& io) {
        // Restore independently in reverse order; one conflicting leaf must not
        // prevent another leaf from restoring. Transient IO failure is retained.
        for (unsigned i = saved_.count; i-- > 0;) {
            if (!pending_[i]) continue;
            Snapshot now{};
            if (!io.resolve(now)) continue;
            if (!same_tree(saved_, now)) { clear(); return Finish::abandoned; }
            const auto& p = now.nodes[i].part;
            if (p.visible != 0) {
                pending_[i] = false; --pending_count_; conflict_ = true;
            } else if (io.compare_write(now, p, 0, saved_.nodes[i].part.visible)) {
                pending_[i] = false; --pending_count_;
            }
        }
        if (pending_count_) return Finish::pending;
        const auto result = conflict_ ? Finish::conflict : Finish::restored;
        clear(); return result;
    }
public:
    Transaction() = default;
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;
    bool active() const { return frame_ != 0; }
    unsigned pending_count() const { return pending_count_; }
    // A fresh controlled-body identity may prove the old lifetime is gone even
    // when its new appearance cannot be admitted. Never follow old pointers.
    bool abandon_changed(const Owner& current,uintptr_t creature,uintptr_t scene,
                         uint64_t module_generation,uint64_t cache_generation,uint32_t equipment_revision){
        if(!active()||!current.module||!current.gob||!current.model||!current.root||!creature||!scene)return false;
        if(saved_.owner.same(current)&&saved_.creature==creature&&saved_.scene==scene&&
            saved_.module_generation==module_generation&&saved_.cache_generation==cache_generation&&
            saved_.equipment_revision==equipment_revision)return false;
        clear();return true;
    }
    // IO contract: noexcept resolve copies a complete CURRENT tree; noexcept
    // compare_write revalidates that same tree/owner on the game thread under
    // SEH, checks the expected byte, and changes exactly one per-instance byte.
    // false MUST mean no write occurred. Never write shared MDL render flags.
    // The production implementation and native pass ordering remain NOT-RUN.
    template<class IO> Begin begin(const Gates& gates, Pass pass, uintptr_t frame, IO& io) {
        static_assert(noexcept(io.resolve(std::declval<Snapshot&>())), "resolve must contain faults");
        static_assert(noexcept(io.compare_write(std::declval<const Snapshot&>(),
            std::declval<const Part&>(), uint8_t{}, uint8_t{})), "write must contain faults");
        if (active() || !frame || !gates.allowed()) return Begin::refused;
        Snapshot first{};
        if (!io.resolve(first) || !valid(first)) return Begin::refused;
        kja_fpv06::Mesh meshes[capacity]{};
        for (unsigned i = 0; i < first.count; ++i)
            meshes[i] = {first.nodes[i].name, first.nodes[i].rendered};
        const auto plan = kja_fpv06::plan(true, first.model, meshes, first.count,
            first.eye_height_m, first.eye_same_generation);
        if (plan.result != kja_fpv06::Result::ready) return Begin::refused;
        bool arm_visible=false;
        for(unsigned j=0;j<plan.shown&&!arm_visible;++j)
            arm_visible=kja_fpv02::visible_arm(first,plan.show[j]);
        if(!arm_visible)return Begin::refused;
        bool selected[capacity]{};
        // The optional shadow bracket never suppresses the native caster.
        if (pass == Pass::draw) {
            for (unsigned j = 0; j < plan.hidden; ++j) {
                const auto i = plan.hide[j];
                // Masking a branch could also hide preserved arms or fur.
                if (i == 0 || first.nodes[i].part.count) return Begin::refused;
                selected[i] = true;
            }
        }
        bool visible_arm=false;
        for(unsigned j=0;j<plan.shown&&!visible_arm;++j){
            const auto i=plan.show[j];const auto* name=first.nodes[i].name;
            visible_arm=(kja_fpv06::ieq(name,"LArm")||kja_fpv06::ieq(name,"RArm"))&&kja_fpv02::fp365_visible(first,i);
        }
        if(!visible_arm)return Begin::refused;
        saved_ = first; frame_ = frame; pass_ = pass;
        // Even a no-write pass owns its return frame so nested calls cannot
        // acquire it. A pre-existing invisible root stays invisible.
        if (!first.nodes[0].part.visible) return Begin::active;
        for (unsigned i = 0; i < first.count; ++i) {
            if (!selected[i] || !first.nodes[i].part.visible) continue;
            Snapshot now{};
            if (!io.resolve(now) || !same_tree(first, now) ||
                now.nodes[i].part.visible != first.nodes[i].part.visible ||
                !io.compare_write(now, now.nodes[i].part, first.nodes[i].part.visible, 0)) {
                const auto r = restore(io);
                return r == Finish::pending ? Begin::pending_restore :
                    r == Finish::abandoned ? Begin::abandoned : Begin::rolled_back;
            }
            pending_[i] = true; ++pending_count_;
        }
        return Begin::active;
    }
    template<class IO> Finish end(Pass pass, uintptr_t frame, IO& io) {
        if (!active()) return Finish::inactive;
        if (pass != pass_ || frame != frame_) return Finish::wrong_frame;
        return restore(io);
    }
    // Pause, camera exit, fault, area or appearance release must call this even
    // with enable=false. No new transaction is allowed while restoration is pending.
    template<class IO> Finish release(IO& io) {
        return active() ? restore(io) : Finish::inactive;
    }
};
} // namespace kja_fpv06_tx

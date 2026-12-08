#pragma once
#include "fp_joint_FPJOINT01_v001.h" // Reserved fpj_ joints, skipped by every lookup walker
// Native-layout reader shared by production and the x86 fake-memory fixture. Reader contains faults; only compare_write
// writes, always Part+2c, never Node.
#include "first_person_wookiee_layout_FPV06_v001.h"
namespace kja_fpv06_native {
using Snapshot = kja_fpv06_tx::Snapshot;
struct Context {
    kja_fpv02::Owner owner{};
    uintptr_t creature = 0, scene = 0;
    uint64_t module_generation = 0, cache_generation = 0;
    uint32_t equipment_revision = 0;
    bool paused = false;
    bool same(const Context& b) const {
        return owner.same(b.owner) && creature == b.creature && scene == b.scene &&
               module_generation == b.module_generation && cache_generation == b.cache_generation &&
               equipment_revision == b.equipment_revision;
    }
};
inline void stamp(Snapshot& s, const Context& c) {
    s.owner = c.owner;
    s.creature = c.creature;
    s.scene = c.scene;
    s.module_generation = c.module_generation;
    s.cache_generation = c.cache_generation;
    s.equipment_revision = c.equipment_revision;
}
inline bool stamped(const Snapshot& s, const Context& c) {
    return s.owner.same(c.owner) && s.creature == c.creature && s.scene == c.scene &&
           s.module_generation == c.module_generation && s.cache_generation == c.cache_generation &&
           s.equipment_revision == c.equipment_revision;
}
inline bool trs(const kja_pose::PartTRS& p, kja_pose::T& t) {
    double q = 0;
    for (float x : p.p)
        if (!std::isfinite(x) || std::abs(x) > 100000.f) return false;
    for (float x : p.q) {
        if (!std::isfinite(x)) return false;
        q += double(x) * x;
    }
    if (std::abs(q - 1.) > .02 || !std::isfinite(p.scale) || p.scale <= 0 || p.scale > 10) return false;
    t = kja_pose::from_native(p);
    return true;
}
template <class Reader> struct IO {
    Reader& reader;
    template <class T> bool at(uintptr_t p, unsigned offset, T& out) noexcept {
        return p >= 0x10000 && p + offset >= p && reader.read(p + offset, &out, sizeof(out));
    }
    bool resolve(Snapshot& s) noexcept {
        s = {};
        Context c{}, last{};
        if (!reader.context(c) || !c.creature || !c.scene) return false;
        stamp(s, c);
        if (!reader.read(c.owner.model + 8, s.model, 32)) return false;
        s.model[32] = 0;
        const Body* b = find(s.model);
        if (!b) return false;
        uintptr_t todo[128]{c.owner.root};
        int parents[128]{-1};
        unsigned pending = 1;
        kja_pose::T model[128]{};
        double scales[128]{};
        while (pending) {
            const unsigned k = --pending;
            const auto p = todo[k];
            const int parent = parents[k];
            {
                uintptr_t fn_ = 0, fp_ = 0;
                uint32_t fc_ = 1;
                char fs_[65]{}; // An fpj_ leaf is skipped before it takes a table index
                if (p && at(p, 4, fn_) && fn_ && at(p, 0x34, fc_) && !fc_ && reader.name(fn_, fs_, sizeof(fs_)) &&
                    kja_fpj::reserved(fs_)) {
                    if (parent < 0 || !at(p, 0x3c, fp_) || fp_ != s.nodes[parent].part.address) return false;
                    ++s.nodes[parent].reserved_children;
                    continue;
                }
            }
            if (!p || s.count >= b->count) return false;
            const unsigned i = s.count++;
            auto& n = s.nodes[i];
            auto& a = n.part;
            a.address = p;
            uintptr_t gob = 0, asmesh = 0;
            if (!at(p, 0, a.vtable) || !at(p, 4, a.node) || !at(p, 0x3c, a.parent) || !at(p, 0x30, a.children) ||
                !at(p, 0x34, a.count) || !at(p, 0x2c, a.visible) || !at(p, 0x40, gob) || gob != c.owner.gob ||
                !a.node || !a.vtable || a.count >= 128 || pending + a.count > 128 || (a.count && !a.children) ||
                parent != b->nodes[i].parent || a.parent != (parent < 0 ? 0 : s.nodes[parent].part.address))
                return false;
            for (unsigned j = 0; j < i; ++j)
                if (s.nodes[j].part.address == p || s.nodes[j].part.node == a.node) return false;
            if (!reader.name(a.node, n.name, sizeof(n.name)) ||
                !kja_fpv06::ieq(n.name, i ? b->nodes[i].name : b->model) || !at(a.vtable, 0x2c, asmesh))
                return false;
            if (asmesh == 0x458940) {
                uint8_t render = 0;
                if (!at(a.node, 0x189, render)) return false;
                n.rendered = render != 0;
            } else if (asmesh != 0x4558a0)
                return false;
            if (n.rendered != b->nodes[i].rendered) return false;
            // Static Node rest data admits this exact measured rig, even while pause clears the pose cache.
            kja_pose::PartTRS rest{};
            rest.scale = 1;
            if (!reader.read(a.node + 0x10, &rest, 7 * sizeof(float))) return false;
            kja_pose::T rt{};
            if (!trs(rest, rt)) return false;
            const auto* expected = b->nodes[i].rest;
            for (unsigned j = 0; j < 9; ++j)
                if (std::abs(rt.r[j] - expected[j]) > 2e-5) return false;
            if (std::abs(rt.p.x - expected[9]) > 2e-5 || std::abs(rt.p.y - expected[10]) > 2e-5 ||
                std::abs(rt.p.z - expected[11]) > 2e-5)
                return false;
            kja_pose::PartTRS local{};
            kja_pose::T lt{};
            if (!reader.read(p + 8, &local, sizeof(local)) || !trs(local, lt)) return false;
            scales[i] = local.scale;
            if (parent >= 0) {
                lt.p = lt.p * scales[parent];
                model[i] = kja_pose::mul(model[parent], lt);
                scales[i] *= scales[parent];
            } else
                model[i] = lt;
            if (!std::isfinite(scales[i]) || scales[i] > .1e4) return false;
            for (unsigned j = a.count; j > 0; --j) {
                uintptr_t child = 0;
                if (!at(a.children, (j - 1) * 4, child)) return false;
                todo[pending] = child;
                parents[pending++] = int(i);
            }
        }
        if (s.count != b->count || !kja_fpv06_tx::valid(s) || !reader.qualified(c, s, *b)) return false;
        kja_pose::PartTRS gob{};
        kja_pose::T world{};
        if (!reader.read(c.owner.gob + 0xa4, gob.p, 3 * sizeof(float)) ||
            !reader.read(c.owner.gob + 0xb0, gob.q, 4 * sizeof(float)) || !at(c.owner.gob, 0x1e0, gob.scale) ||
            !trs(gob, world) || std::abs(gob.scale - 1.f) > .001f)
            return false;
        const auto eyes = (model[b->left_eye].p + model[b->right_eye].p) * (.5 * double(gob.scale));
        const auto eye_world = world.p + kja_pose::rotate(world, eyes);
        // Native Gob origin is the current actor's visual feet reference; no camera write is made.
        s.eye_height_m = float(eye_world.z - world.p.z);
        if (!std::isfinite(s.eye_height_m) || s.eye_height_m < .5f || s.eye_height_m > 3.f) return false;
        if (!reader.context(last) || !c.same(last)) return false;
        s.eye_same_generation = true;
        return true;
    }
    bool compare_write(const Snapshot& expected, const kja_fpv02::Part& part, uint8_t from, uint8_t to) noexcept {
        Snapshot now{};
        if (!resolve(now) || !kja_fpv06_tx::same_tree(expected, now)) return false;
        for (unsigned i = 0; i < now.count; ++i)
            if (part.same(now.nodes[i].part)) return reader.byte_if(now.nodes[i].part.address + 0x2c, from, to);
        return false;
    }
};
}

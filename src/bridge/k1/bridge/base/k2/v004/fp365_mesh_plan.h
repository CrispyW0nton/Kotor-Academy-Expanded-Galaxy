#pragma once
#include "first_person_native_layout_FP1_v002.h"

// The ordered child slots are witnesses, not owning pointers. Begin and return each start at the current controlled
// root. No positive pose or visibility result survives a pass. Dynamic FPUNI rows and reserved joints use normal IO.
namespace kja_fp365 {
using namespace kja_fp1_native;
struct MeshPlan {
    Snapshot layout{};
    uint8_t child_slot[128]{}, policy[128]{}, name_bytes[128]{};
    float rest[128][7]{};
    uintptr_t map = 0;
    uint64_t pack_generation = 0;
    unsigned options = 0;
    bool paused = false, bound = false;

    template <class IO> bool bind(IO& io, const Snapshot& s, uintptr_t current_map, unsigned flags, uint64_t pack = 0) {
        bound = false;
        const auto* b = s.selected_body;
        if (!b || b != find(s.model) || !s.eye_same_generation || b->count != s.count) return false;
        Context c{};
        if (!io.reader.context(c) || !stamped(s, c)) return false;
        unsigned children[128]{};
        for (unsigned i = 0; i < s.count; ++i) {
            const auto& p = s.nodes[i].part;
            const auto& node = b->nodes[i];
            if (s.nodes[i].reserved_children || !kja_fp1::ieq(s.nodes[i].name, node.name) ||
                !io.reader.read(p.node + 0x10, rest[i], sizeof(rest[i])))
                return false;
            if (i) child_slot[i] = static_cast<uint8_t>(children[node.parent]++);
            name_bytes[i] = static_cast<uint8_t>(strlen(s.nodes[i].name) + 1);
            const bool hide = kja_fp1_tx::draw_hidden(node);
            if (hide && (!i || p.count)) return false;
            policy[i] = (node.rendered && node.role == 1 && !hide ? 1 : 0) | (hide ? 2 : 0) |
                        (kja_fpall::hidden(hide, node.name, true) ? 4 : 0);
        }
        layout = s;
        paused = c.paused;
        map = current_map;
        options = flags;
        pack_generation = pack;
        bound = true;
        return true;
    }

    template <class IO>
    bool refresh(IO& io, Snapshot& s, uintptr_t current_map, unsigned flags, uint64_t pack = 0) const {
        if (!bound || current_map != map || flags != options || pack != pack_generation) return false;
        Context c{}, last{};
        if (!io.reader.context(c) || !stamped(layout, c) || c.paused != paused) return false;
        char model[33]{};
        if (!io.reader.read(c.owner.model + 8, model, 32) || strcmp(model, layout.model)) return false;
        s = layout;
        const auto& b = *s.selected_body; // bind accepts only process-lifetime compiled rows
        double scale[128]{};
        for (unsigned i = 0; i < s.count; ++i) {
            const auto& p = layout.nodes[i].part;
            uintptr_t part = c.owner.root;
            const int parent = b.nodes[i].parent;
            if (i && !io.at(s.nodes[parent].part.children, 4u * child_slot[i], part)) return false;
            if (part != p.address) return false;
            // Read this instance only after following its verified parent slot.
            struct LivePart {
                uintptr_t vt, node;
                kja_pose::PartTRS local;
                uint32_t spare;
                uint8_t visible, pad[3];
                uintptr_t children;
                uint32_t count, unused;
                uintptr_t parent, gob;
            };
            static_assert(offsetof(LivePart, visible) == 0x2c && offsetof(LivePart, gob) == 0x40,
                          "retail x86 Part layout");
            LivePart live{};
            uintptr_t asmesh = 0;
            if (!io.reader.read(part, &live, sizeof(live)) || live.vt != p.vtable || live.node != p.node ||
                live.children != p.children || live.count != p.count || live.parent != p.parent ||
                live.gob != c.owner.gob || !io.at(live.vt, 0x2c, asmesh))
                return false;
            uint8_t rendered = 0;
            if (asmesh == 0x458940) {
                if (!io.at(live.node, 0x189, rendered)) return false;
            } else if (asmesh != 0x4558a0)
                return false;
            float raw[7];
            if ((rendered != 0) != s.nodes[i].rendered ||
                !io.reader.same_name(live.node, s.nodes[i].name, name_bytes[i]) ||
                !io.reader.read(live.node + 0x10, raw, sizeof(raw)) || memcmp(raw, rest[i], sizeof(raw)))
                return false;
            s.nodes[i].part.visible = live.visible;
            const auto& local = live.local;
            for (float v : local.p)
                if (!std::isfinite(v) || std::abs(v) > 100000.f) return false;
            double norm = 0;
            for (float v : local.q) norm += double(v) * v;
            if (!std::isfinite(norm) || std::abs(norm - 1.) > .02 || !std::isfinite(local.scale) || local.scale <= 0 ||
                local.scale > 10)
                return false;
            scale[i] = local.scale * (i ? scale[parent] : 1.);
            if (scale[i] > 1000.) return false;
        }
        return io.reader.qualified(c, s, b) && io.reader.context(last) && c.same(last) && c.paused == last.paused;
    }

    // No callbacks or engine calls between this pass's completed validation and these compare-writes. The outer native
    // bracket calls refresh again at end.
    bool visible_arms(const Snapshot& s) const {
        for (unsigned i = 0; i < s.count; ++i)
            if (policy[i] & 1) {
                int n = int(i);
                while (n >= 0 && s.nodes[n].part.visible) n = s.selected_body->nodes[n].parent;
                if (n < 0) return true;
            }
        return false;
    }
};
}

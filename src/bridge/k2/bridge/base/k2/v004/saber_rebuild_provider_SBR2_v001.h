#pragma once
#include "saber_rebuild_bridge_SBR2_v001.h"
namespace kja_sbr2_provider {
using kja_sbr2::State;
struct Frame {
    kja_sbr2::Snapshot quest;
    int tx = 0;
    kja_sabergui::Design seed;
    std::array<int, 10> crystals{};
};
inline const std::vector<std::pair<const char*, const char*>>& schema() {
    static const std::vector<std::pair<const char*, const char*>> rows = {{"KJA_SBR_FORM", "Number"},
                                                                          {"KJA_SBR_APPLIED", "Number"},
                                                                          {"KJA_ATS2_PHASE", "Number"},
                                                                          {"003EBO_PC_Hilt", "Number"},
                                                                          {"003EBO_PC_Lightsaber", "Number"},
                                                                          {"KJA_ATS2_EPOCH", "Number"},
                                                                          {"KJA_SBR_HILT1", "String"},
                                                                          {"KJA_SBR_HILT2", "String"},
                                                                          {"KJA_S2_ACCEPTED", "Boolean"},
                                                                          {"KJA_SBR2_ENABLED", "Number"},
                                                                          {"KJA_SBR2_STATE", "Number"},
                                                                          {"KJA_SBR2_TYPE", "Number"},
                                                                          {"KJA_SBR2_H1", "Number"},
                                                                          {"KJA_SBR2_H2", "Number"},
                                                                          {"KJA_SBR2_COL1", "Number"},
                                                                          {"KJA_SBR2_COL2", "Number"},
                                                                          {"KJA_SBR2_SAME", "Number"},
                                                                          {"KJA_SBR2_ASKED", "Boolean"},
                                                                          {"KJA_SBR_EARLY", "Number"},
                                                                          {"KJA_SBR_TYPE", "Number"},
                                                                          {"KJA_SBR_H1", "Number"},
                                                                          {"KJA_SBR_H2", "Number"},
                                                                          {"KJA_SBR_COL1", "Number"},
                                                                          {"KJA_SBR_COL2", "Number"},
                                                                          {"KJA_S2_TX", "Number"},
                                                                          {"KJA_S2_SCHEMA", "Number"},
                                                                          {"KJA_S2_OLDN", "Number"},
                                                                          {"KJA_S2_OLD1", "Number"},
                                                                          {"KJA_S2_OLD2", "Number"},
                                                                          {"KJA_S2_NEWT", "Number"},
                                                                          {"KJA_S2_NEW1", "Number"},
                                                                          {"KJA_S2_NEW2", "Number"},
                                                                          {"KJA_S2_P1", "Number"},
                                                                          {"KJA_S2_P2", "Number"},
                                                                          {"KJA_S2_P3", "Number"},
                                                                          {"KJA_S2_C1", "Number"},
                                                                          {"KJA_S2_C2", "Number"},
                                                                          {"000_Lightsaber_Built", "Boolean"}};
    return rows;
}
template <class Reader> bool schema_matches(Reader& r) {
    int rows = 0, cols = 0, ni = -1, ti = -1;
    if (!r.shape(rows, cols) || rows < 1 || rows > 65535 || !r.column_index("Name", ni) ||
        !r.column_index("Type", ti) || ni == ti)
        return false;
    auto lower = [](std::string s) {
        for (auto& c : s)
            if (c >= 'A' && c <= 'Z') c = char(c + 32);
        return s;
    };
    std::vector<bool> found(schema().size(), false);
    for (int row = 0; row < rows; ++row) {
        std::string n, t;
        if (!r.cell(row, "Name", n)) return false;
        for (size_t i = 0; i < schema().size(); ++i)
            if (lower(n) == lower(schema()[i].first)) {
                if (found[i] || !r.cell(row, "Type", t) || lower(t) != lower(schema()[i].second)) return false;
                found[i] = true;
            }
    }
    return std::all_of(found.begin(), found.end(), [](bool x) { return x; });
}
inline bool colours_available(const std::array<int, 10>& inventory, const kja_sabergui::Design& d) {
    std::array<int, 10> need{};
    const int n = d.type == kja_sabergui::Type::two_lightsabers ? 2 : 1;
    for (int h = 0; h < n; ++h) {
        const int c = d.colour[h];
        if (c < 0 || c >= 10) return false;
        ++need[size_t(c)];
    }
    for (int c = 0; c < 10; ++c)
        if (need[c] && !(c == 2 && inventory[c] == 0) && inventory[c] < need[c]) return false;
    return true;
}
enum class Tick { none, refused, opened, waiting, staged, cancelled, finalizing, cleaning, fault };
// Scheduling logic is also exercised against fault-injecting test IO. The only dispatch targets below are the two
// package-pinned scripts, one per idle turn.
class Driver {
    uint64_t next_ticket_ = 0;
    bool have_draft_ = false;
    kja_sbr2_route::Result draft_{};

public:
    void loaded(kja_sbr2_route::Route& route) {
        route.invalidate();
        have_draft_ = false;
        draft_ = {};
    }
    template <class IO> Tick step(IO& io, kja_sbr2_route::Route& route, const kja_sabergui::Catalog& cat) {
        const Frame f = io.frame();
        const auto& s = f.quest;
        if (!s.valid || !s.enabled) return Tick::refused;
        if (s.state == State::idle || s.state == State::closed) return Tick::none;
        if (s.state == State::committed || s.state == State::built) {
            have_draft_ = false;
            route.invalidate();
            if (f.tx < 0 || f.tx > 7) return Tick::refused;
            if (f.tx < 7) return io.script("kja_s2finish", s.pc) ? Tick::finalizing : Tick::fault;
            if (!s.carrier_owned) return Tick::none; // waiting for approved closing dialogue, no repeated dispatch
            return io.script("kja_s2clean", s.pc) ? Tick::cleaning : Tick::fault;
        }
        if (s.state == State::cancelled) {
            have_draft_ = false;
            route.invalidate();
            if (f.tx != 0) return Tick::refused;
            return io.script("kja_s2clean", s.pc) ? Tick::cleaning : Tick::fault;
        }
        if (!have_draft_) have_draft_ = route.take(s.load_generation, s.pc, draft_);
        if (have_draft_) {
            // The native panel is already closed when its accepted result arrives here. Inventory may have changed before this
            // idle tick. Retaining that result forever would strand state3 with no panel available to press Back on. Only the
            // pre-debit transaction can cancel; apply_preview_result still checks exact generation/PC/carrier ownership before
            // writing state5.
            if (draft_.outcome == kja_sbr2_route::Outcome::accepted) {
                if (f.tx != 0) return Tick::refused;
                if (!s.parts || !colours_available(f.crystals, draft_.design))
                    draft_.outcome = kja_sbr2_route::Outcome::cancelled;
            }
            const auto r = kja_sbr2::apply_preview_result(io, cat, draft_);
            if (r == kja_sbr2::Result::staged) {
                have_draft_ = false;
                return Tick::staged;
            }
            if (r == kja_sbr2::Result::cancelled) {
                have_draft_ = false;
                return Tick::cancelled;
            }
            if (r == kja_sbr2::Result::stale_session) {
                have_draft_ = false;
                return Tick::refused;
            }
            return Tick::fault; // retain memory draft on uncertain write, re-read before retry
        }
        if (route.pending()) return Tick::waiting;
        if (f.tx != 0 || kja_sbr2::eligibility(s) != kja_sbr2::Result::ready) return Tick::refused;
        kja_sbr2::Editor editor(cat);
        if (editor.open(io, f.seed) != kja_sbr2::Result::ready) return Tick::fault;
        auto opened = io.read_snapshot();
        if (!kja_sbr2::same_session(s, opened) || opened.state != State::editing) return Tick::fault;
        kja_sbr2_route::Request r;
        r.ticket = ++next_ticket_;
        r.load_generation = s.load_generation;
        r.pc = s.pc;
        r.carrier = s.carrier;
        r.enabled = true;
        r.preflight = true;
        r.state = 3;
        r.seed = editor.controls()->current();
        r.restrict_crystals = true;
        r.crystals = f.crystals;
        // A free green blade is the approved default only when no green crystal exists.
        if (!colours_available(r.crystals, r.seed)) {
            r.seed.colour = {{2, 2}};
            if (!colours_available(r.crystals, r.seed)) {
                r.seed.type = kja_sabergui::Type::lightsaber;
                r.seed.hilt = {{0, 0}};
            }
        }
        if (!route.arm(r)) return Tick::fault;
        uintptr_t owner = 0;
        if (!io.show(r.carrier, r.pc, owner) || !route.bind_owner(owner)) {
            route.invalidate();
            return kja_sbr2::verified(io, "KJA_SBR2_STATE", 5) ? Tick::cancelled : Tick::fault;
        }
        return Tick::opened;
    }
};
} // namespace kja_sbr2_provider

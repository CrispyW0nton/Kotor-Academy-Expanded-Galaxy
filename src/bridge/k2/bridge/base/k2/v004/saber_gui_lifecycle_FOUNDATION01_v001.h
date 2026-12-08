#pragma once
#include "saber_lifecycle_adapter_FOUNDATION01_v001.h"
#include "saber_gui_choices_FOUNDATION01_v001.h"

namespace kja_saber_gui_lifecycle {
namespace cc = kja_chargen_choices;
namespace life = kja_chargen_lifecycle;
enum class Read { absent, accepted, refused };
using ReadDesign = Read (*)(void*, cc::SaberDesign&);

// This is the producer for the existing GUI, not another choice consumer. It must precede the single Saber consumer's
// pre-arm callback. The exact final epoch comes from the RACE owner after native final-character validation.
template <class Consumer> class Producer {
    kja_saber_lifecycle::Binding<Consumer>& sink_;
    life::Lifecycle* owner_ = nullptr;
    void* context_ = nullptr;
    ReadDesign read_ = nullptr;
    bool bound_ = false;
    static bool pre(void* p, const life::FinalSnapshot& final, cc::ChargenChoices& draft) {
        auto& s = *static_cast<Producer*>(p);
        if (!s.bound_ || !s.sink_.ready() || !s.read_ || !final.epoch || draft.session_epoch != final.epoch)
            return false;
        // Never replace a different field owner or invent a default design.
        if (draft.saber.valid) return true;
        cc::SaberDesign design;
        const auto state = s.read_(s.context_, design);
        if (state == Read::absent) return true;
        return state == Read::accepted && s.sink_.stage_external(final.epoch, design);
    }

public:
    explicit Producer(kja_saber_lifecycle::Binding<Consumer>& sink) : sink_(sink) {}
    bool attach(life::Lifecycle& owner, void* context, ReadDesign read) {
        if (!read || !owner.qualified() || owner.owner().armed()) return false;
        if (owner_ && (owner_ != &owner || context_ != context || read_ != read)) return false;
        if (!owner.add_pre_arm(this, pre, cc::Consumer::saber)) return false;
        owner_ = &owner;
        context_ = context;
        read_ = read;
        bound_ = true;
        return true;
    }
};
}

#pragma once
// Include after the sole RACE native owner. Uses its final validator, ENGAGE, save-load and VM-idle contracts; no
// independent hook or frame grant loop.
#include "outfit_lifecycle_adapter_OUTFIT01_v001.h"
#if defined(_MSC_VER) && defined(_M_IX86)
namespace kja_outfit_lifecycle_native {
namespace life = kja_chargen_lifecycle;
inline kja_outfit_lifecycle::Qualification qualification{};
class Integration {
    bool requested_ = false, configured_ = false;
    uint64_t serial_ = 0;
    kja_outfit_grant_native::Service& service_ = kja_outfit_grant_native::service;
    kja_outfit_lifecycle::Binding<kja_outfit_grant_native::Service> binding_{service_};
    bool accepted() const {
        return qualification.accepted && qualification.serial == serial_ &&
               qualification.contract == kja_outfit_lifecycle::Contract::c010_owner_polled && kja_chargen5::on_thread();
    }
    static bool pre(void* p, const life::FinalSnapshot&, kja_chargen_choices::ChargenChoices&) {
        auto& s = *static_cast<Integration*>(p);
        if (s.accepted()) return true;
        s.binding_.revoke();
        return false;
    }
    static void before(void* p, const life::EngageContext&) {
        auto& s = *static_cast<Integration*>(p);
        if (!s.accepted()) s.binding_.revoke();
    }
    static bool bind(void* p, life::Lifecycle& owner) {
        auto& s = *static_cast<Integration*>(p);
        if (!s.requested_ || !s.accepted() || !owner.qualified() || owner.owner().armed()) return false;
        // Qualification checks precede the consumer's callbacks. Revocation cancels prepared state before any native
        // inventory action can occur.
        return owner.add_pre_arm(&s, pre, kja_chargen_choices::Consumer::outfit) &&
               owner.add_before_engage(&s, before) &&
               s.binding_.attach(owner, qualification, s.service_.configuration());
    }

public:
    bool request(const wchar_t* ini, DWORD thread, bool exact, void (*log)(const char*)) {
        if (requested_) return true;
        if (!exact || !qualification.accepted || !qualification.serial ||
            qualification.contract != kja_outfit_lifecycle::Contract::c010_owner_polled)
            return false;
        if (!configured_) {
            if (!service_.configure(ini, thread, exact, log)) return false;
            configured_ = true;
        }
        const auto& cfg = service_.configuration();
        if (!cfg.enabled || cfg.mode != kja_outfit_grant::Mode::wake) return false;
        binding_.log = log;
        serial_ = qualification.serial;
        if (!kja_chargen5::add_lifecycle_binder(kja_chargen_choices::Consumer::outfit, this, bind)) return false;
        requested_ = true;
        return true;
    }
};
inline bool request(const wchar_t* ini, DWORD thread, bool exact, void (*log)(const char*)) {
    if (GetPrivateProfileIntW(L"kja", L"outfit01_lifecycle", 0, ini) == 0) return true;
    static Integration integration;
    const bool ok = integration.request(ini, thread, exact, log);
    if (!ok && log) log("FOUNDATION01 outfit lifecycle refused: qualification/configuration/owner");
    return ok;
}
}
#endif

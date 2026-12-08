#pragma once
// The bridge calls request after installing that GUI. This adds no hook and does not replace the separate SBR2 campaign
// provider.
#include "saber_bind_SABER01_v008.h"
#include "saber_gui_lifecycle_FOUNDATION01_v001.h"

#if defined(_MSC_VER) && defined(_M_IX86)
namespace kja_saber_gui_lifecycle_native {
namespace native = kja_saber01_native;
namespace gui = kja_sabergui_native;
namespace life = kja_chargen_lifecycle;
// Issued only by the integrator after the current effective table/resource and lifecycle fixtures. No INI bit, source
// hash or constructor creates acceptance.
inline kja_saber_lifecycle::Qualification qualification{};
inline bool legacy_writer(void*) {
    return gui::cfg.apply_globals || gui::cfg.apply_grant || gui::apply_pending();
}
inline kja_saber_gui_lifecycle::Read read_design(void*, kja_chargen_choices::SaberDesign& out) {
    out = {};
    if (!kja_chargen5::on_thread() || !gui::installed || gui::faulted || legacy_writer(nullptr))
        return kja_saber_gui_lifecycle::Read::refused;
    if (!gui::g_design_ok) return kja_saber_gui_lifecycle::Read::absent;
    return kja_saber_gui_choices::export_design(gui::effective_catalog(), gui::g_design, out)
               ? kja_saber_gui_lifecycle::Read::accepted
               : kja_saber_gui_lifecycle::Read::refused;
}
class Integration {
    native::NativeServices& services_;
    kja_saber_lifecycle::Binding<kja_saber01::Consumer> sink_;
    kja_saber_gui_lifecycle::Producer<kja_saber01::Consumer> producer_;
    bool requested_ = false, loaded_ = false, preview_ = false;
    uint64_t qualified_serial_ = 0;
    void (*log_)(const char*) = nullptr;
    static bool competing_or_revoked(void* p) {
        auto& s = *static_cast<Integration*>(p);
        return legacy_writer(nullptr) || !qualification.accepted || qualification.serial != s.qualified_serial_ ||
               !gui::installed || gui::faulted || !kja_chargen5::on_thread();
    }
    static bool bind_thunk(void* p, life::Lifecycle& l) {
        try {
            return p && static_cast<Integration*>(p)->bind(l);
        } catch (...) {
            return false;
        }
    }

public:
    Integration() : services_(native::native_services()), sink_(services_.consumer), producer_(sink_) {}
    bool request(bool enabled, DWORD thread, const char* measured_sha, void (*log)(const char*)) {
        if (!enabled) return true;
        if (requested_) return log_ == log;
        log_ = log;
        if (!qualification.accepted || !qualification.serial || !gui::installed || gui::faulted ||
            legacy_writer(nullptr) || native::integration_data.stock.empty() || !native::integration_data.labels ||
            !native::integration_data.label_count) {
            if (log_) log_("FOUNDATION01 saber GUI lifecycle refused: qualification/resources/GUI/legacy writer");
            return false;
        }
        services_.context.configure(thread, measured_sha, true);
        if (!services_.context.allowed()) return false;
        services_.consumer.enabled = false;
        // This route persists the design only. No default saber is granted here.
        services_.consumer.playtest = kja_saber01::GrantMode::off;
        if (!kja_chargen5::add_lifecycle_binder(kja_chargen_choices::Consumer::saber, this, bind_thunk)) return false;
        qualified_serial_ = qualification.serial;
        requested_ = true;
        return true;
    }
    bool bind(life::Lifecycle& l) {
        if (!requested_ || !l.qualified() || l.owner().armed() || !qualification.accepted || !qualification.serial ||
            legacy_writer(nullptr))
            return false;
        if (!loaded_) {
            if (!services_.load(native::integration_data.labels, native::integration_data.label_count, log_))
                return false;
            loaded_ = true;
        }
        if (!preview_) {
            if (!services_.services.preview_release_bind(&services_, l)) return false;
            preview_ = true;
        }
        // Ordering is required: producer stages this GUI's final accepted design, then the existing sink copies it into
        // the outgoing tuple.
        if (!producer_.attach(l, nullptr, read_design) || !sink_.attach(l, qualification, this, competing_or_revoked))
            return false;
        services_.consumer.log = log_;
        services_.consumer.enabled = true;
        if (log_) log_("FOUNDATION01 saber GUI lifecycle bound: producer=to_choice consumer=RACE legacy=off grant=off");
        return true;
    }
};
inline Integration& integration() {
    static Integration i;
    return i;
}
inline bool request(const wchar_t* ini, DWORD thread, const char* sha, void (*log)(const char*)) {
    const bool enabled = GetPrivateProfileIntW(L"kja", L"saber01_gui_lifecycle", 0, ini) != 0;
    // Off has no construction/registration side effects.
    return !enabled || integration().request(true, thread, sha, log);
}
}
#endif

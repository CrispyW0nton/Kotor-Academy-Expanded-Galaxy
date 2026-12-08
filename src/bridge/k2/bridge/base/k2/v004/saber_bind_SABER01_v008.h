#pragma once
// SABER01b S4. No CHARGEN native include here. No hook, scene model, install or automatic activation.
#if defined(_MSC_VER) && defined(_M_IX86) && !defined(KJA_SABER01_NATIVE)
#define KJA_SABER01_NATIVE 1
#endif
#include "chargen_axis_saber_SABER01_v008.h"
#include <cwchar>
namespace kja_saber01 {
struct SaberServices {
    Catalog* catalog = nullptr;
    Consumer* consumer = nullptr;
    DesignSlot* slot = nullptr;
    Axes* axes = nullptr;
    kja_chargen_choices::ExtraAxisHost* host = nullptr;
    void* context = nullptr;
    bool (*load)(void*, const TableLabel*, size_t, void (*)(const char*)) = nullptr;
    bool (*preview_release_bind)(void*, kja_chargen_lifecycle::Lifecycle&) = nullptr;
};
struct SaberRegistration {
    bool enabled = false, register_axes = false, register_prearm = true;
    SaberServices* services = nullptr;
    const TableLabel* labels = nullptr;
    size_t label_count = 0;
    void (*log)(const char*) = nullptr;
};
class SaberBinding {
    SaberRegistration config_{};
    bool requested_ = false, loaded_ = false, preview_ = false, invalidated_ = false, prearm_ = false, axes_ = false,
         subscribed_ = false, active_ = false;
    kja_chargen_lifecycle::Lifecycle* owner_ = nullptr;
    mutable std::string last_refusal_;
    bool refuse(const char* why) const {
        if (last_refusal_ == why) return false;
        last_refusal_ = why;
        if (config_.log) {
            char b[128];
            std::snprintf(b, sizeof b, "SABER01b bind refused reason=%s", why);
            config_.log(b);
        }
        return false;
    }
    static bool bind_thunk(void* p, kja_chargen_lifecycle::Lifecycle& l) {
        try {
            return p && static_cast<SaberBinding*>(p)->bind(l);
        } catch (...) {
            return false;
        }
    }

public:
    using AddBinder = bool (*)(kja_chargen_choices::Consumer, void*,
                               bool (*)(void*, kja_chargen_lifecycle::Lifecycle&));
    bool request(const SaberRegistration& c, AddBinder add) {
        if (!c.enabled) return true; // key off: literally no registration and no state change
        if (requested_)
            return c.services == config_.services && c.register_axes == config_.register_axes &&
                   c.register_prearm == config_.register_prearm && c.labels == config_.labels &&
                   c.label_count == config_.label_count && c.log == config_.log;
        config_ = c;
        if (c.register_axes == c.register_prearm) return refuse("field_owners");
        auto* s = c.services;
        if (!add || !s || !s->catalog || !s->consumer || !s->slot || !s->axes || !s->host || !s->load ||
            !s->preview_release_bind)
            return refuse("services");
        s->consumer->enabled = false;
        s->axes->enabled = false;
        s->slot->enabled = false;
        if (!add(kja_chargen_choices::Consumer::saber, this, bind_thunk)) return refuse("binder");
        requested_ = true;
        return true;
    }
    bool active() const { return active_; }
    bool bind(kja_chargen_lifecycle::Lifecycle& l) {
        if (!requested_ || !l.qualified() || l.owner().armed()) return false;
        if (owner_ && owner_ != &l) return refuse("owner_changed");
        owner_ = &l;
        if (active_) return true;
        auto& s = *config_.services;
        // Owner APIs have no unsubscribe. Successful substeps are remembered and incomplete registrations stay inert
        // until the final subscription succeeds. Invalidation/release are always safe; they can never acquire or
        // persist.
        if (!loaded_) {
            if (!s.load(s.context, config_.labels, config_.label_count, config_.log)) return refuse("catalog");
            loaded_ = true;
        }
        if (!invalidated_) {
            if (!l.add_invalidate(s.slot, DesignSlot::invalidated)) return refuse("invalidate_capacity");
            invalidated_ = true;
        }
        if (!preview_) {
            if (!s.preview_release_bind(s.context, l)) return refuse("preview_capacity");
            preview_ = true;
        }
        if (config_.register_prearm && !prearm_) {
            if (!l.add_pre_arm(s.slot, DesignSlot::pre_arm, kja_chargen_choices::Consumer::saber))
                return refuse("prearm_capacity");
            prearm_ = true;
        }
        if (config_.register_axes && !axes_) {
            if (s.axes->first_axis() < 0 && !s.axes->register_into(*s.host)) return refuse("axes_capacity");
            axes_ = true;
        }
        if (!subscribed_) {
            if (!l.owner().subscribe(kja_chargen_choices::Consumer::saber, s.consumer, Consumer::deliver))
                return refuse("sink");
            subscribed_ = true;
        }
        s.consumer->log = config_.log;
        s.slot->log = config_.log;
        last_refusal_.clear();
        active_ = true;
        s.consumer->enabled = true;
        s.axes->enabled = config_.register_axes;
        s.slot->enabled = config_.register_prearm;
        if (config_.log)
            config_.log(config_.register_axes ? "SABER01b bind registered axes=1 prearm=0 preview=release"
                                              : "SABER01b bind registered axes=0 prearm=1 preview=release");
        return true;
    }
};
} // namespace kja_saber01

#if defined(KJA_SABER01_NATIVE) && defined(_MSC_VER) && defined(_M_IX86)
namespace kja_saber01_native {
// No private retail table is embedded in this public header.
struct IntegrationData {
    std::vector<kja_saber01::StockTemplateRow> stock;
    const kja_saber01::TableLabel* labels = nullptr;
    size_t label_count = 0;
};
inline IntegrationData integration_data;
inline bool current_player(void*, uint32_t& id) {
    id = tn::invalid_object;
    if (!kja_chargen5::on_thread()) return false;
    const auto* e = kja_chargen5::current_engage();
    if (!e || !e->session_epoch || !e->token || e->module != "101per" || e->loaded_save || !e->protagonist ||
        !e->safe || !e->player_id || e->player_id == tn::invalid_object)
        return false;
    id = e->player_id;
    return true;
}
class NativeServices {
    kja_saber01::PreviewLifecycle<GobOps> releases_;
    void (*log_)(const char*) = nullptr;
    static bool load_thunk(void* p, const kja_saber01::TableLabel* labels, size_t count, void (*log)(const char*)) {
        return static_cast<NativeServices*>(p)->load(labels, count, log);
    }
    static bool preview_thunk(void* p, kja_chargen_lifecycle::Lifecycle& l) {
        auto& s = *static_cast<NativeServices*>(p);
        return s.releases_.bind(l) && l.add_before_rebuild(&s, release_rebuild_log) &&
               l.add_invalidate(&s, release_invalidate_log);
    }
    static void release_rebuild_log(void* p, const kja_chargen_choices::PreviewContext&) {
        static_cast<NativeServices*>(p)->release_log("before_rebuild");
    }
    static void release_invalidate_log(void* p, const char* reason) {
        static_cast<NativeServices*>(p)->release_log(reason);
    }
    void release_log(const char* reason) {
        if (log_) {
            char b[192];
            std::snprintf(b, sizeof b, "SABER01b preview release reason=%s live=%u", reason ? reason : "unknown",
                          unsigned(io.outstanding()));
            log_(b);
        }
    }

public:
    Context context;
    kja_saber01::StockTemplates stock;
    kja_saber01::Catalog catalog;
    kja_saber01::ConvertedTemplates converted;
    Backend backend;
    TemplateBackendBinding templates;
    kja_saber01::VerifiedPersistence<Backend> persistence;
    kja_saber01::Consumer consumer;
    kja_saber01::DesignSlot slot;
    PreviewOwner preview_owner;
    GobOps ops;
    kja_saber01::GobPreviewIO<GobOps> io;
    kja_saber01::Preview preview;
    kja_saber01::Axes axes;
    kja_saber01::SaberServices services;
    NativeServices()
        : releases_(preview, io),
          converted(catalog, [this](const char* n, uint16_t t) { return native_exists(context, n, t); }),
          backend{context}, templates(context, stock, converted, current_player, nullptr), persistence(backend),
          consumer(catalog, persistence), slot(catalog, kja_chargen5::race_lifecycle),
          ops(context, stock, preview_owner), io(ops), preview(io), axes(catalog) {
        slot.enabled = false;
        services = {&catalog, &consumer, &slot, &axes, &kja_chargen5::race_extra_axes, this, load_thunk, preview_thunk};
        // release-only: no preview acquisition driver, no coverage claim or scene calls
    }
    bool load(const kja_saber01::TableLabel* labels, size_t count, void (*log)(const char*)) {
        bool saved = false, idle = false;
        if (!context.allowed() || !kja_chargen5::qualified() || kja_chargen5::race_extra_axes.active() ||
            !kja_chargen5::lifecycle_probe(saved, idle) || saved || !idle || !stock.load(integration_data.stock, true))
            return false;
        log_ = log;
        backend.log = log;
        persistence.log = log;
        catalog.bind_resources(stock, [this](const char* n, uint16_t t) { return native_exists(context, n, t); });
        kja_saber01::TableLabels accepted(labels, count);
        kja_saber01::CatalogRead status;
        const bool ok = load_catalog(context, accepted, catalog, status, true);
        if (log) {
            char b[256];
            std::snprintf(
                b, sizeof b, "SABER01b catalog state=%u rows=%d accepted=%d missing_assets=%d missing_labels=%d",
                unsigned(status.state), status.rows, status.accepted, status.missing_assets, status.missing_labels);
            log(b);
        }
        return ok && templates.bind(backend);
    }
};
// Both objects are process-lifetime. No native engine call occurs in construction.
inline NativeServices& native_services() {
    static NativeServices s;
    return s;
}
inline kja_saber01::SaberBinding& binding() {
    static kja_saber01::SaberBinding b;
    return b;
}
inline kja_saber01::SaberRegistration registration_from_ini(const wchar_t* ini, bool axes, DWORD thread,
                                                            const char* sha, void (*log)(const char*)) {
    kja_saber01::SaberRegistration r;
    r.enabled = GetPrivateProfileIntW(L"kja", L"saber01_enable", 0, ini) != 0;
    r.register_axes = axes;
    r.register_prearm = !axes;
    r.log = log;
    if (!r.enabled) return r;
    auto& s = native_services();
    s.context.configure(thread, sha, true);
    wchar_t mode[16]{};
    GetPrivateProfileStringW(L"kja", L"saber01_playtest_grant", L"off", mode, 16, ini);
    s.consumer.playtest = std::wcscmp(mode, L"wake") == 0 ? kja_saber01::GrantMode::wake : kja_saber01::GrantMode::off;
    r.services = &s.services;
    r.labels = integration_data.labels;
    r.label_count = integration_data.label_count;
    return r;
}
} // namespace kja_saber01_native
namespace kja_saber01 {
inline bool register_saber01(const SaberRegistration& r) {
    return kja_saber01_native::binding().request(r, kja_chargen5::add_lifecycle_binder);
}
}
#endif

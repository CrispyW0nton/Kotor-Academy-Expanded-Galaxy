#pragma once
// OUTFIT01a S2. No lifecycle hooks or automatic native dispatch.
#include "outfit_grant_OUTFIT01_v002.h"

namespace kja_outfit_grant {
enum class Check { good, missing, mismatch, fault };
struct ItemShape {
    int base = -1;
    unsigned model = 0, body = 0, texture = 0, stack = 0;
};
inline bool fallback_shape(const ItemShape& s) {
    return s.base == 85 && s.model == 1 && s.body == 2 && s.texture == 1 && s.stack == 1;
}
// S1's four legacy fixture items only. Z/family IDs require a separate qualified resolver path.
inline bool fallback_id(unsigned id) {
    return id >= 1 && id <= 4;
}
enum class Outcome {
    ignored,
    waiting,
    refused,
    present,
    granted,
    equipped,
    occupied,
    lookup_fault,
    template_missing,
    template_fault,
    create_fault,
    marker_fault,
    item_mismatch,
    item_fault,
    equip_fault,
    cancelled,
    exception
};
inline const char* name(Outcome r) {
    static const char* n[] = {"ignored",      "waiting",      "refused",       "present",          "granted",
                              "equipped",     "occupied",     "lookup_fault",  "template_missing", "template_fault",
                              "create_fault", "marker_fault", "item_mismatch", "item_fault",       "equip_fault",
                              "cancelled",    "exception"};
    return unsigned(r) < sizeof(n) / sizeof(*n) ? n[unsigned(r)] : "invalid";
}
struct Receipt {
    Outcome outcome = Outcome::ignored;
    uint64_t epoch = 0;
    uint32_t player = invalid_object, item = invalid_object, body = invalid_object;
    unsigned outfit = 0;
    bool attempted = false, created = false, marker = false, qualified = false, equip_attempted = false;
};
// Persistence success is independent from equip success: a later slot-read fault must not erase the confirmed marker or
// tell the producer to repeat creation.
class VerifiedConsumer {
    Choices pending_{};
    uint64_t high_epoch_ = 0, revision_ = 0;
    bool armed_ = false, processing_ = false;

public:
    VerifiedConsumer() = default;
    VerifiedConsumer(const VerifiedConsumer&) = delete;
    VerifiedConsumer& operator=(const VerifiedConsumer&) = delete;
    bool armed() const { return armed_; }
    void cancel_or_load() {
        pending_ = Choices{};
        armed_ = false;
        ++revision_;
    }
    bool commit(const Choices& c) {
        if (processing_ || c.version != 1 || !c.valid || !c.session_epoch || c.session_epoch <= high_epoch_ ||
            !fallback_id(c.outfit_id))
            return false;
        pending_ = c;
        high_epoch_ = c.session_epoch;
        ++revision_;
        armed_ = true;
        return true;
    }
    template <class IO> Receipt on_engage(const Config& cfg, const Event& e, IO& io) {
        Receipt r;
        r.epoch = pending_.session_epoch;
        r.outfit = pending_.outfit_id;
        r.player = e.player;
        auto done = [&](Outcome result) {
            r.outcome = result;
            return r;
        };
        if (e.loaded_save) {
            cancel_or_load();
            return r;
        }
        if (processing_ || !armed_ || !e.engage) return r;
        if (!cfg.enabled || cfg.mode == Mode::off) {
            cancel_or_load();
            return r;
        }
        if (e.character_epoch != pending_.session_epoch) {
            cancel_or_load();
            return done(Outcome::refused);
        }
        if (!target(cfg.mode, e.module)) return done(Outcome::waiting);
        if (!e.protagonist || !object_valid(e.player)) return done(Outcome::waiting);
        armed_ = false;
        r.attempted = true;
        if (!e.safe) return done(Outcome::refused);
        processing_ = true;
        struct Guard {
            bool& value;
            ~Guard() { value = false; }
        } guard{processing_};
        const uint64_t revision = revision_;
        auto current = [&]() { return revision == revision_; };
        try {
            if (!io.open()) return done(Outcome::refused);
            char tag[17]{};
            if (!item_name(r.outfit, tag)) return done(Outcome::refused);
            if (!io.possessed(e.player, tag, r.item)) return done(Outcome::lookup_fault);
            if (!current()) return done(Outcome::cancelled);
            if (object_valid(r.item)) {
                r.marker = true;
                return done(Outcome::present);
            }
            if (!io.body(e.player, r.body)) return done(Outcome::lookup_fault);
            if (!current()) return done(Outcome::cancelled);
            const auto exists = io.template_exists(tag);
            if (!current()) return done(Outcome::cancelled);
            if (exists != Check::good)
                return done(exists == Check::missing ? Outcome::template_missing : Outcome::template_fault);
            if (!io.create(e.player, tag, r.item) || !object_valid(r.item)) return done(Outcome::create_fault);
            r.created = true;
            if (!current()) return done(Outcome::cancelled);
            uint32_t marker = invalid_object;
            if (!io.possessed(e.player, tag, marker) || marker != r.item) return done(Outcome::marker_fault);
            r.marker = true;
            if (!current()) return done(Outcome::cancelled);
            ItemShape shape;
            if (!io.item_shape(r.item, shape)) return done(Outcome::item_fault);
            if (!current()) return done(Outcome::cancelled);
            if (!fallback_shape(shape)) return done(Outcome::item_mismatch);
            r.qualified = true;
            if (!cfg.equip) return done(Outcome::granted);
            // Do not equip if occupied either before creation or after its scripts.
            if (object_valid(r.body)) return done(Outcome::occupied);
            if (!io.body(e.player, r.body)) return done(Outcome::lookup_fault);
            if (!current()) return done(Outcome::cancelled);
            if (object_valid(r.body)) return done(Outcome::occupied);
            r.equip_attempted = true;
            if (!io.equip_body(e.player, r.item)) return done(Outcome::equip_fault);
            if (!current()) return done(Outcome::cancelled);
            if (!io.body(e.player, r.body) || r.body != r.item) return done(Outcome::equip_fault);
            if (!current()) return done(Outcome::cancelled);
            return done(Outcome::equipped);
        } catch (...) {
            return done(Outcome::exception);
        }
    }
};
inline void format_receipt(const Receipt& r, char (&out)[384]) {
    std::snprintf(
        out, sizeof(out),
        "OUTFIT01 grant epoch=%llu pc=%08x id=%u result=%s attempted=%u created=%u item=%08x marker=%u qualified=%u equip_attempted=%u body=%08x C010-CUT=PARTIAL",
        static_cast<unsigned long long>(r.epoch), r.player, r.outfit, name(r.outcome), unsigned(r.attempted),
        unsigned(r.created), r.item, unsigned(r.marker), unsigned(r.qualified), unsigned(r.equip_attempted), r.body);
}
template <class IO> class VerifiedSink {
    IO& io_;
    Event event_{};
    char module_[17]{};
    bool prepared_ = false;

public:
    Config config;
    VerifiedConsumer consumer;
    Receipt last;
    explicit VerifiedSink(IO& io) : io_(io) {}
    VerifiedSink(const VerifiedSink&) = delete;
    VerifiedSink& operator=(const VerifiedSink&) = delete;
    // Call immediately before producer.engage; clear immediately afterward. The copy owns its module text. It never
    // stores a native pointer.
    bool prepare(const Event& e) {
        clear_event();
        if (!e.module) return false;
        const size_t n = std::strlen(e.module);
        if (!n || n > 16) return false;
        std::memcpy(module_, e.module, n + 1);
        event_ = e;
        event_.module = module_;
        prepared_ = true;
        return true;
    }
    void clear_event() {
        prepared_ = false;
        event_ = Event{};
        module_[0] = 0;
    }
    void cancel_or_load() {
        consumer.cancel_or_load();
        clear_event();
        last = Receipt{};
    }
    static bool receive(void* context, const kja_chargen_choices::ChargenChoices& choices) {
        if (!context) return false;
        auto& s = *static_cast<VerifiedSink*>(context);
        s.last = Receipt{};
        if (!s.prepared_ || !s.event_.engage || s.event_.loaded_save ||
            s.event_.character_epoch != choices.session_epoch || !s.config.enabled || s.config.mode == Mode::off) {
            s.consumer.cancel_or_load();
            return false;
        }
        if (!s.consumer.commit(choices_from(choices))) return false;
        s.last = s.consumer.on_engage(s.config, s.event_, s.io_);
        return s.last.marker;
    }
    Receipt subsequent_engage(const Event& e) {
        last = consumer.on_engage(config, e, io_);
        return last;
    }
};
}

#if defined(_MSC_VER) && defined(_M_IX86) && !defined(OUTFIT01_PURE_ONLY)
namespace kja_outfit_grant_native {
// Reuses the proven native VM route; only the fallback qualification is new.
struct VerifiedIO : IO {
    bool context() const { return gate() && GetModuleHandleW(nullptr) == reinterpret_cast<HMODULE>(0x400000); }
    bool open() { return context() && IO::open(); }
    bool possessed(uint32_t pc, const char* tag, uint32_t& id) { return context() && IO::possessed(pc, tag, id); }
    bool body(uint32_t pc, uint32_t& id) { return context() && IO::body(pc, id); }
    bool create(uint32_t pc, const char* tag, uint32_t& id) { return context() && IO::create(pc, tag, id); }
    bool equip_body(uint32_t pc, uint32_t id) { return context() && IO::equip_body(pc, id); }
    kja_outfit_grant::Check template_exists(const char* tag) {
        using kja_outfit_grant::Check;
        if (!context() || !tag) return Check::fault;
        char ref[16]{};
        const size_t n = strnlen(tag, 17);
        if (!n || n > 16) return Check::fault;
        memcpy(ref, tag, n);
        __try {
            if (memcmp(reinterpret_cast<const void*>(0x711ed0), "\x55\x8b\xec\x83\xec\x10", 6) != 0)
                return Check::fault;
            const auto manager = *reinterpret_cast<uintptr_t*>(0xa1b490);
            if (!manager) return Check::fault;
            const int exists = reinterpret_cast<int(__thiscall*)(uintptr_t, const void*, uint32_t, int*)>(0x711ed0)(
                manager, ref, 2025, nullptr);
            return exists ? Check::good : Check::missing;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return Check::fault;
        }
    }
    bool item_shape(uint32_t id, kja_outfit_grant::ItemShape& out) {
        out = {};
        if (!context() || !kja_outfit_grant::object_valid(id)) return false;
        __try {
            const auto app = *reinterpret_cast<uintptr_t*>(tn::app_global);
            const auto server = app ? tn::at<uintptr_t>(app, 8) : 0;
            const auto item =
                server ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(tn::item_by_id_fn)(server, id)
                       : 0;
            if (!item) return false;
            out.base = tn::at<int>(item, 0xc);
            out.model = tn::at<uint8_t>(item, 0x2a4);
            out.body = tn::at<uint8_t>(item, 0x2a5);
            out.texture = tn::at<uint8_t>(item, 0x2a6);
            out.stack = unsigned(tn::at<uint32_t>(item, 0x2cc) & 0xffffu);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            out = {};
            return false;
        }
    }
};
}
#endif

#if defined(_MSC_VER) && defined(_M_IX86) && !defined(OUTFIT01_PURE_ONLY)
namespace kja_outfit_grant_native {
using GrantLogger = void (*)(const char*);
class Service {
    VerifiedIO io_;
    kja_outfit_grant::VerifiedSink<VerifiedIO> sink_{io_};
    GrantLogger log_ = nullptr;
    bool configured_ = false, subscribed_ = false, lifecycle_ = false;
    void log_receipt() const {
        if (log_ && sink_.last.outcome != kja_outfit_grant::Outcome::ignored) {
            char text[384];
            kja_outfit_grant::format_receipt(sink_.last, text);
            log_(text);
        }
    }
    static bool receive(void* context, const kja_chargen_choices::ChargenChoices& choices) {
        if (!context) return false;
        auto& s = *static_cast<Service*>(context);
        if (!s.lifecycle_ || !s.io_.context()) return false;
        const bool marker = kja_outfit_grant::VerifiedSink<VerifiedIO>::receive(&s.sink_, choices);
        s.log_receipt();
        return marker;
    }

public:
    Service() = default;
    Service(const Service&) = delete;
    Service& operator=(const Service&) = delete;
    const kja_outfit_grant::Config& configuration() const { return sink_.config; }
    // Only after bridge exact_exe accepted. This reads configuration and logs; it never loads resources, registers a
    // hook, arms choices or calls the VM.
    bool configure(const wchar_t* ini, DWORD thread, bool exact, GrantLogger logger) {
        if (configured_ || !ini || !thread || GetCurrentThreadId() != thread) return false;
        configured_ = true;
        io_.game_thread = thread;
        io_.exact_exe = exact;
        log_ = logger;
        sink_.config.enabled = GetPrivateProfileIntW(L"kja", L"outfit01_enable", 0, ini) == 1;
        sink_.config.equip = GetPrivateProfileIntW(L"kja", L"chargen_outfit_equip", 1, ini) == 1;
        wchar_t mode[32]{};
        GetPrivateProfileStringW(L"kja", L"chargen_outfit_grant", L"wake", mode, 32, ini);
        sink_.config.mode =
            wcscmp(mode, L"wake") == 0
                ? kja_outfit_grant::Mode::wake
                : (wcscmp(mode, L"ebonhawk") == 0 ? kja_outfit_grant::Mode::ebonhawk : kja_outfit_grant::Mode::off);
        status();
        return true;
    }
    // Sole future activation seam. The shared lifecycle owner supplies accepted provenance/load/menu/abort
    // qualification; no INI or module name supplies it. This session's integration patch deliberately never calls this
    // method.
    bool subscribe(kja_chargen_choices::ChoiceHandoff& owner, bool lifecycle_accepted) {
        if (!configured_ || subscribed_ || !lifecycle_accepted || !io_.context() || !sink_.config.enabled) return false;
        if (!owner.subscribe(kja_chargen_choices::Consumer::outfit, this, &Service::receive)) return false;
        subscribed_ = true;
        lifecycle_ = true;
        return true;
    }
    bool prepare(const kja_outfit_grant::Event& event) {
        if (!lifecycle_ || !io_.context()) return false;
        return sink_.prepare(event);
    }
    void after_dispatch() { sink_.clear_event(); }
    void cancel_or_load() { sink_.cancel_or_load(); }
    void subsequent_engage(const kja_outfit_grant::Event& event) {
        if (!lifecycle_ || !io_.context()) return;
        sink_.subsequent_engage(event);
        log_receipt();
    }
    void status() const {
        if (!log_ || GetCurrentThreadId() != io_.game_thread) return;
        char text[256];
        std::snprintf(
            text, sizeof(text),
            "OUTFIT01 status requested=%u lifecycle=%s subscribed=%u pending=%u resolver=NOT-RUN C010-CUT=PARTIAL",
            unsigned(sink_.config.enabled), lifecycle_ ? "qualified" : "NOT-RUN", unsigned(subscribed_),
            unsigned(sink_.consumer.armed()));
        log_(text);
    }
};
inline Service service;
}
#endif

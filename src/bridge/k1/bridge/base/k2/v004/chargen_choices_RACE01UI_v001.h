#pragma once
// UI S1 public contract. Pure, process-local C++17; NOT a save or wire format. Provider and consumer objects must
// outlive their registrations. Game thread only.
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <limits>

namespace kja_chargen_choices {
constexpr uint32_t choices_version = 1;
constexpr int row_axis_count = 8, max_extra_axes = 8, max_extra_values = 4096;
using RowChoice = std::array<uint8_t, row_axis_count>;
enum class SaberForm : uint8_t { single = 0, dual = 1, staff = 2 };
struct SaberDesign {
    SaberForm form = SaberForm::single;
    std::string hilt1, hilt2;         // stable consumer catalog keys, not model pointers
    uint8_t colour1 = 0, colour2 = 0; // native crystal colour slots 0..9
    bool valid = false;               // absent saber provider must not grant a default saber
};
struct ChargenChoices {
    uint32_t version = choices_version;
    uint64_t session_epoch = 0;
    std::string variant;    // stable package variant key; empty = race default
    uint32_t outfit_id = 0; // 0 = no explicit grant; consumer owns allocation
    SaberDesign saber;
    bool valid = false;
};
inline bool valid_key(const std::string& s, bool empty = false) {
    if (s.empty()) return empty;
    if (s.size() > 64) return false;
    for (char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}
inline bool well_formed(const ChargenChoices& c) {
    if (c.version != choices_version || !c.session_epoch || !valid_key(c.variant, true)) return false;
    if (!c.saber.valid) return true;
    return unsigned(c.saber.form) <= unsigned(SaberForm::staff) && c.saber.colour1 <= 9 && c.saber.colour2 <= 9 &&
           valid_key(c.saber.hilt1) && valid_key(c.saber.hilt2, c.saber.form != SaberForm::dual);
}
enum class PreviewEvent { update, leave };
struct PreviewContext {
    RowChoice row_choice{};
    uint64_t session_epoch = 0;
    int appearance_row = -1, focused_axis = -1;
    bool body = false;
    PreviewEvent event = PreviewEvent::update;
    // No engine pointers: native adapters re-resolve the current preview on each call.
};
struct ExtraAxisProvider {
    virtual ~ExtraAxisProvider() = default;
    virtual const char* key() const = 0;
    virtual const char* label() const = 0;
    // Called before name/current/set/commit. May cache the row's domain, not change the appearance row.
    virtual int count(const RowChoice& row_choice) = 0; // 0 hidden; 1 visible, arrows disabled
    virtual std::string name(int value) const = 0;
    virtual int current() const = 0;
    virtual bool set(int value) = 0;
    virtual bool body_framing() const { return false; }
    virtual void on_preview(const PreviewContext&) {}
    // Called at the start of each portrait session, including for hidden axes.
    virtual void reset() = 0;
    // Write only this provider's fields. Return false to refuse accepting the panel.
    virtual bool commit(ChargenChoices& choices) const = 0;
};

class ExtraAxisHost {
    std::array<ExtraAxisProvider*, max_extra_axes> providers_{};
    std::array<int, max_extra_axes> counts_{};
    int size_ = 0;
    bool active_ = false, healthy_ = true;
    PreviewContext last_{};

public:
    bool add(ExtraAxisProvider& p) {
        if (active_ || size_ == max_extra_axes || !p.key() || !p.label() || !*p.label() || !valid_key(p.key()))
            return false;
        for (int i = 0; i < size_; ++i)
            if (std::string(providers_[i]->key()) == p.key()) return false;
        providers_[size_++] = &p;
        return true;
    }
    int size() const { return size_; }
    bool active() const { return active_; }
    ExtraAxisProvider* provider(int axis) const {
        const int i = axis - row_axis_count;
        return i >= 0 && i < size_ ? providers_[i] : nullptr;
    }
    int count(int axis) const {
        const int i = axis - row_axis_count;
        return i >= 0 && i < size_ ? counts_[i] : 0;
    }
    bool visible(int axis) const { return count(axis) > 0; }
    bool live(int axis) const { return count(axis) > 1; }
    bool body(int axis) const {
        auto p = provider(axis);
        return p && visible(axis) && p->body_framing();
    }
    bool sync(const RowChoice& row) {
        if (!active_) return false;
        last_.row_choice = row;
        healthy_ = true;
        for (int i = 0; i < size_; ++i) {
            auto& p = *providers_[i];
            const int n = p.count(row);
            if (n < 0 || n > max_extra_values) {
                counts_[i] = 0;
                healthy_ = false;
                continue;
            }
            counts_[i] = n;
            if (n && (p.current() < 0 || p.current() >= n)) {
                if (!p.set(0) || p.current() != 0) healthy_ = false;
            }
        }
        return healthy_;
    }
    bool begin(uint64_t epoch, const RowChoice& row) {
        end();
        if (!epoch) return false;
        for (int i = 0; i < size_; ++i) providers_[i]->reset();
        active_ = true;
        last_ = PreviewContext{};
        last_.session_epoch = epoch;
        return sync(row);
    }
    std::vector<int> axes() const {
        std::vector<int> v;
        if (active_)
            for (int i = 0; i < size_; ++i)
                if (counts_[i]) v.push_back(row_axis_count + i);
        return v;
    }
    bool step(int axis, int dir, const RowChoice& row) {
        if ((dir != -1 && dir != 1) || !sync(row) || !live(axis)) return false;
        auto p = provider(axis);
        const int old = p->current(), n = count(axis), next = (old + dir + n) % n;
        if (!p->set(next) || p->current() != next) {
            p->set(old);
            return false;
        }
        // Earlier providers (e.g. Form) can change later providers' visibility (Hilt 2).
        return sync(row);
    }
    std::string option_text(int axis) const {
        auto p = provider(axis);
        return p && visible(axis) ? p->label() : "";
    }
    std::string value_text(int axis) const {
        auto p = provider(axis);
        return p && visible(axis) ? p->name(p->current()) : "";
    }
    void preview(PreviewContext ctx) {
        if (!active_) return;
        ctx.session_epoch = last_.session_epoch;
        ctx.event = PreviewEvent::update;
        last_ = ctx;
        // Hidden providers also receive updates so they can remove now-invalid attachments.
        for (int i = 0; i < size_; ++i) providers_[i]->on_preview(ctx);
    }
    bool commit(ChargenChoices& result) {
        result = ChargenChoices{};
        if (!sync(last_.row_choice)) return false;
        ChargenChoices draft;
        draft.session_epoch = last_.session_epoch;
        for (int i = 0; i < size_; ++i)
            if (counts_[i] && !providers_[i]->commit(draft)) return false;
        // Providers cannot replace the host's version/epoch or publish early.
        draft.version = choices_version;
        draft.session_epoch = last_.session_epoch;
        draft.valid = true;
        if (!well_formed(draft)) return false;
        result = draft;
        return true;
    }
    void end() {
        if (active_) {
            active_ = false;
            last_.event = PreviewEvent::leave;
            for (int i = 0; i < size_; ++i) providers_[i]->on_preview(last_);
        }
        counts_.fill(0);
    }
};

// Pure lifecycle seam. The integrator must supply a nonzero *game provenance* token at finish and invalidate on EVERY
// load/new-game/return-to-menu. MODRT module epochs are not provenance. Until a verified load boundary is wired, the
// native adapter MUST NOT call finish/engage.
enum class Consumer : uint8_t { race = 0, outfit = 1, saber = 2 };
using ConsumerFn = bool (*)(void*, const ChargenChoices&); // true only after own persistent marker succeeded
struct Delivery {
    bool handed = false;
    uint8_t attempted = 0, succeeded = 0;
    ChargenChoices choices;
};
class ChoiceHandoff {
    uint64_t next_epoch_ = 0, epoch_ = 0, provenance_ = 0;
    bool armed_ = false;
    ChargenChoices staged_{};
    struct Sink {
        void* context = nullptr;
        ConsumerFn fn = nullptr;
    };
    std::array<Sink, 3> sinks_{};

public:
    uint64_t begin() {
        invalidate();
        if (next_epoch_ == std::numeric_limits<uint64_t>::max()) return 0;
        epoch_ = ++next_epoch_;
        return epoch_;
    }
    uint64_t epoch() const { return epoch_; }
    const ChargenChoices& staged() const { return staged_; }
    bool armed() const { return armed_; }
    void invalidate() {
        staged_ = ChargenChoices{};
        epoch_ = provenance_ = 0;
        armed_ = false;
    }
    bool stage(const ChargenChoices& c) {
        if (!epoch_ || armed_ || !c.valid || c.session_epoch != epoch_ || !well_formed(c)) return false;
        staged_ = c;
        return true;
    }
    bool finish(uint64_t epoch, uint64_t new_game_provenance) {
        if (!new_game_provenance || !epoch || epoch != epoch_ || !staged_.valid || armed_) return false;
        provenance_ = new_game_provenance;
        armed_ = true;
        return true;
    }
    bool subscribe(Consumer kind, void* context, ConsumerFn fn) {
        const auto i = unsigned(kind);
        if (i >= sinks_.size() || armed_ || !fn) return false;
        // A consumer owns its slot for this producer's lifetime. There is no unsubscribe contract; silently replacing a
        // live owner loses its invalidation/transaction state and permits competing item writers.
        if (sinks_[i].fn) return sinks_[i].context == context && sinks_[i].fn == fn;
        sinks_[i] = {context, fn};
        return true;
    }
    Delivery engage(const std::string& module, uint64_t game_provenance, bool first_engage, bool loaded_save) {
        Delivery d;
        if (loaded_save || (armed_ && game_provenance != provenance_)) {
            invalidate();
            return d;
        }
        if (!armed_ || !first_engage || module != "101per") return d;
        d.handed = true;
        d.choices = staged_;
        const auto sinks = sinks_;
        invalidate(); // consume BEFORE callbacks, including reentrant ones
        for (unsigned i = 0; i < sinks.size(); ++i)
            if (sinks[i].fn) {
                d.attempted |= uint8_t(1u << i);
                if (sinks[i].fn(sinks[i].context, d.choices)) d.succeeded |= uint8_t(1u << i);
            }
        return d;
    }
};
} // namespace kja_chargen_choices

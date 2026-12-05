// Shared presentation adapter for the REDFLASH01 v002 JA event consumer.
#pragma once
#include "kja_redflash_present_REDFLASH01_v002.h"
#include <cstdlib>

namespace kja_redcue {
using namespace kja_redflash;

enum class Voice : unsigned { Original, A, B, C };
enum class Curve : unsigned { Auto, Normal, Fast };

struct Settings {
    Voice voice = Voice::A;
    bool original_visual = true;
    Curve curve = Curve::Auto;
    Tick fast_max_lead_ms = 800;
    ::kja_redflash::Vec color{1.0f, 0.15f, 0.22f};
    float intensity = 0.85f;
    float world_gain = 0.85f;
    float center_gain = 0.18f;
};

// Pass JA's cvar string accessor. An absent or invalid cvar keeps its default.
template<class Read>
Settings settings(Read read) {
    const auto number = [&](const char* name, float fallback, float min, float max) {
        const char* value = read(name);
        if (!value || !*value) return fallback;
        char* end = nullptr;
        const float parsed = std::strtof(value, &end);
        if (end == value || *end || !std::isfinite(parsed)) return fallback;
        return clamp(parsed, min, max);
    };
    Settings result;
    result.voice = Voice(unsigned(number("kja_redcue_audition", 1, 0, 3)));
    result.original_visual = number("kja_redcue_visual", 1, 0, 1) == 1;
    result.curve = Curve(unsigned(number("kja_redcue_curve", 0, 0, 2)));
    result.fast_max_lead_ms = Tick(number("kja_redcue_fast_max_lead_ms", 800, 550, 1200));
    result.color = {
        number("kja_redcue_red", 1, 0.65f, 1),
        number("kja_redcue_green", 0.15f, 0, 0.35f),
        number("kja_redcue_blue", 0.22f, 0, 0.45f),
    };
    result.intensity = number("kja_redcue_intensity", 0.85f, 0.25f, 1);
    result.world_gain = number("kja_redcue_gain", 0.85f, 0.1f, 1);
    result.center_gain = number("kja_redcue_center_gain", 0.18f, 0, 0.30f);
    return result;
}

struct Envelope { float flare = 0, rim = 0, radius_scale = 1; };

inline float smooth(float x) {
    const float t = clamp(x, 0, 1);
    return t * t * (3 - 2 * t);
}

inline Envelope envelope(Tick age, Tick lead, Curve curve) {
    const bool fast = curve == Curve::Fast;
    const float flare_ms = fast ? 86.0f : 132.0f;
    const float rise_ms = fast ? 35.0f : 62.0f;
    const float release_ms = fast ? 62.0f : 116.0f;
    const float remaining = float(lead) - float(age);
    const float flash_phase = clamp(float(age) / flare_ms, 0, 1);
    const float flare = (1 - smooth(flash_phase)) * (0.75f + 0.25f * smooth(float(age) / 15));
    const float attack = 0.34f + 0.66f * smooth(float(age) / rise_ms);
    const float settle = 1 - 0.26f * smooth((float(age) - rise_ms) / 155);
    const float release = 0.22f + 0.78f * smooth(remaining / release_ms);
    return {flare, attack * settle * release, 0.82f + 0.46f * flash_phase};
}

inline constexpr const char* GlintShader = "kja/redcue02/glint_v001";
inline constexpr int WarningPriority = 1;

struct VoicePair { const char* world; const char* center; };

inline VoicePair paths(Voice voice) {
    switch (voice) {
        case Voice::Original:
            return {"sound/kja/redcue02/ring_world_v001.wav", "sound/kja/redcue02/ring_center_v001.wav"};
        case Voice::B:
            return {"sound/kja/redcue02/red_b_v001.wav", "sound/kja/redcue02/red_b_v001.wav"};
        case Voice::C:
            return {"sound/kja/redcue02/red_c_v001.wav", "sound/kja/redcue02/red_c_v001.wav"};
        default:
            return {"sound/kja/redcue02/red_a_v001.wav", "sound/kja/redcue02/red_a_v001.wav"};
    }
}

struct SoundStart {
    Key key{};
    ::kja_redflash::Vec world_origin{}; // Metres in the admitted host frame.
    VoicePair asset{};
    float world_gain = 0;
    float center_gain = 0;
    int priority = WarningPriority;
};

struct Frame {
    WarningDraw guide{}; // Existing footprint and direction commands.
    ::kja_redflash::Vec tint{};
    ::kja_redflash::Vec glint_origin{};
    float glint_amount = 0;
    float glint_radius_m = 0;
    float rim_amount = 0;
    bool original_visual = false;
};

struct Backend {
    void* context = nullptr;
    Tick (*clock)(void*) = nullptr; // Same unpaused clock supplied to Service.
    bool (*compositor_ready)(void*) = nullptr;
    bool (*sound_ready)(void*, const VoicePair&) = nullptr; // Exact paths and reserved voice capacity.
    bool (*start)(void*, const SoundStart&) = nullptr; // Lease both layers atomically or roll back.
    void (*stop)(void*, const Key&) = nullptr; // Release this voice pair only, even after its tail.
};

class Binding {
public:
    Binding(Backend backend, Events downstream) : backend_(backend), downstream_(downstream) {}

    // Combine this with all of the existing owner gates, before Service::begin.
    bool ready() const {
        return downstream_.enqueue && backend_.clock && backend_.compositor_ready &&
               backend_.sound_ready && backend_.start && backend_.stop &&
               backend_.compositor_ready(backend_.context) &&
               backend_.sound_ready(backend_.context, paths(Voice::A));
    }

    void tune(Settings settings) { next_ = settings; }
    Events events() { return {this, notify, enqueue}; }

    // The owner checks this immediately after begin, and cancels that same key
    // on failure. A backend refusal can never silently admit a warning.
    bool presented(const Key& key) const { return active_ && move_.key == key; }

    Frame frame(const Warning& warning, Tick now, ::kja_redflash::Vec center, ::kja_redflash::Vec limb, CameraPoint projection) const {
        if (!active_ || !warning.move || !(warning.move->key == move_.key) || now < armed_at_ ||
            now - armed_at_ > move_.lead_ms + PhaseSlackMs || !backend_.compositor_ready(backend_.context))
            return {};
        Frame frame{};
        frame.guide = layout(warning, center, limb, projection);
        if (!frame.guide.active || !live_.original_visual) return frame;
        const auto profile = live_.curve == Curve::Auto
            ? (move_.lead_ms <= live_.fast_max_lead_ms ? Curve::Fast : Curve::Normal)
            : live_.curve;
        const Tick age = now - armed_at_;
        const auto curve = envelope(age, move_.lead_ms, profile);
        frame.original_visual = true;
        frame.tint = live_.color;
        frame.glint_origin = move_.emitter; // Locked at the accepted start.
        frame.glint_amount = curve.flare * live_.intensity;
        frame.glint_radius_m = frame.guide.limb_radius * curve.radius_scale;
        frame.rim_amount = curve.rim * live_.intensity;
        return frame;
    }

    // On peer/epoch teardown call Service::reset first, then reset this latch.
    void reset() {
        stop();
        last_ = {};
    }

private:
    static bool enqueue(void* context, const Request& request) {
        auto& self = *static_cast<Binding*>(context);
        return self.downstream_.enqueue && self.downstream_.enqueue(self.downstream_.ctx, request);
    }

    static void notify(void* context, Event event, const Begin& move) {
        auto& self = *static_cast<Binding*>(context);
        if (event == Event::Warning) {
            self.begin(move);
        } else {
            if (event == Event::Clear && self.active_ && self.move_.key == move.key) self.stop();
            if (self.downstream_.notify) self.downstream_.notify(self.downstream_.ctx, event, move);
        }
    }

    void begin(const Begin& move) {
        if (!move.key.valid() || active_ || !ready() ||
            (last_.epoch == move.key.epoch && move.key.serial <= last_.serial)) return;
        last_ = move.key;
        live_ = next_;
        auto selected = paths(live_.voice);
        if (!backend_.sound_ready(backend_.context, selected)) selected = paths(Voice::A);
        const auto now = backend_.clock(backend_.context);
        const SoundStart start{move.key, move.emitter, selected,
                               live_.world_gain, live_.center_gain, WarningPriority};
        if (!backend_.start(backend_.context, start)) return;
        move_ = move;
        armed_at_ = now;
        active_ = true;
    }

    void stop() {
        if (!active_) return;
        active_ = false;
        backend_.stop(backend_.context, move_.key);
    }

    Backend backend_{};
    Events downstream_{};
    Settings next_{}, live_{};
    Key last_{};
    Begin move_{};
    Tick armed_at_ = 0;
    bool active_ = false;
};
} // namespace kja_redcue

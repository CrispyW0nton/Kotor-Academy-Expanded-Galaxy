#pragma once
#include <cstdint>
#include <cstring>

// Classification and observation limits shared by the native adapter and fixture.
namespace kja_judgment294 {
constexpr uint32_t invalid = 0x7f000000u;
constexpr unsigned cast_limit = 96;
constexpr unsigned observation_ms = 1800;

struct Power {
    unsigned visual;
    const char* script;
    const char* model;
};
inline Power power(uint32_t row) {
    switch (row) {
        case 308: return {9140, "kj_judge146", "fd_shock_dur"};
        case 309: return {9141, "kj_judge146", "fd_lightn_dur"};
        case 330: return {9160, "m_imp_fpaligned", "fd_storm_dur"};
        case 320: return {2061, "kjfd_cast", "v_fstorm_dur"};
        case 43: return {2066, "m_imp_fpaligned", "v_fshock_dur"};
        case 35: return {2037, "m_imp_fpaligned", "v_lightns_dur"};
        case 25: return {2061, "m_imp_fpaligned", "v_fstorm_dur"};
        default: return {};
    }
}

enum class Draw { other, beam, destruction, repulse };
inline Draw classify(const char* tag, const char* model) {
    if (std::strcmp(tag, "fxbeam") == 0) return Draw::beam;
    if (std::strcmp(model, "kjfd_destroy") == 0) return Draw::destruction;
    if (std::strcmp(model, "kjf_repulse") == 0) return Draw::repulse;
    return Draw::other;
}

struct Identity {
    uintptr_t gob = 0, model = 0, root = 0;
    explicit operator bool() const { return gob && model && root; }
    bool operator==(const Identity& other) const {
        return gob == other.gob && model == other.model && root == other.root;
    }
};

struct CastWindow {
    static constexpr unsigned old_limit = 24, draw_limit = 16, frames_per_beam = 3;
    Identity body{}, old[old_limit]{};
    uintptr_t scene = 0;
    uint32_t seq = 0, row = 0, actor = invalid, aim = invalid, area = invalid;
    uint64_t until = 0;
    bool ambiguous = false;
    unsigned old_count = 0, draw_count = 0, beam_frames = 0, constructions = 0;
    bool destruction_drawn = false, repulse_drawn = false, saturated = false;
    struct DrawSample {
        Identity object{};
        uint32_t frame = 0;
        unsigned samples = 0;
    } seen[draw_limit]{};

    bool active(uint64_t now) const { return seq && now < until; }
    bool exclude(Identity object) {
        if (old_count == old_limit) return false;
        old[old_count++] = object;
        return true;
    }
    bool accepts(uint64_t now, uint32_t current_area, Identity current_body, uintptr_t current_scene,
                 uintptr_t parent) const {
        return active(now) && !ambiguous && area == current_area && body && body == current_body &&
               parent == body.gob && scene && scene == current_scene;
    }
    bool first_frames(Identity object, uint32_t frame) {
        if (!object || ambiguous) return false;
        for (unsigned i = 0; i < old_count; ++i) {
            // A reused address cannot disambiguate a surviving prior beam.
            if (old[i].gob == object.gob) return false;
        }
        for (unsigned i = 0; i < draw_count; ++i) {
            auto& previous = seen[i];
            if (previous.object.gob != object.gob) continue;
            if (!(previous.object == object) || previous.frame == frame || previous.samples == frames_per_beam)
                return false;
            previous.frame = frame;
            ++previous.samples;
            ++beam_frames;
            return true;
        }
        if (draw_count == draw_limit) {
            saturated = true;
            return false;
        }
        seen[draw_count++] = {object, frame, 1};
        ++beam_frames;
        return true;
    }
};
}

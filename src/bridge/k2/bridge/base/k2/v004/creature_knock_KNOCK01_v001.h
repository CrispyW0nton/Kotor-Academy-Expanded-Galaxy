#pragma once
// Pure rules shared by the native strike path and its offline checks.
namespace kja_knock01 {
inline bool large(const kja_cr02::Creature& c) {
    switch (c.profile) {
        case KJA_CR_P_ZAKKEG:
        case KJA_CR_P_BOMA:
        case KJA_CR_P_RANCOR:
        case KJA_CR_P_OBERON:
        case KJA_CR_P_DREXL:
        case KJA_CR_P_DREXL_ALPHA:
        case KJA_CR_P_BORHEK:
        case KJA_CR_P_OBERON135:
        case KJA_CR_P_OBERON_F: break;
        default: return false;
    }
    // Match the adult body's actual CREATURE02 hull as well as its profile. Small overrides cannot inherit it.
    return std::isfinite(c.scale) && c.scale > 0 && std::isfinite(c.hull_r) && std::isfinite(c.hull_h) &&
           c.hull_r >= .8f && c.hull_h >= 2.f;
}
inline unsigned duration(const kja_cr02::Creature& c, const kja_cr02::Attack& a) {
    if (!large(c) || a.route != kja_cr02::Route::Claw || a.kind == kja_cr02::Kind::Cone || a.id == "breath" ||
        a.strength < 2 || a.reaction == 1)
        return 0;
    const bool heavy = a.reaction == 2 || a.red || a.id == "gore";
    return !heavy ? 0u : a.strength >= 4 ? 3000u : a.strength == 3 ? 2500u : 2000u;
}
struct Recovery {
    double after = 0;
    bool was_down = false;
    void start(double now, unsigned ms) {
        after = now + ms + 2500.;
        was_down = true;
    } // get-up allowance + immunity
    void observe(double now, bool down) {
        if (was_down && !down) after = std::max(after, now + 1500.);
        was_down = down;
    }
    bool allow(double now, bool down) const { return !down && now >= after; }
};
struct Victim {
    uint32_t host = 0, area = 0, id = 0, gen = 0;
    Recovery recovery;
};
}

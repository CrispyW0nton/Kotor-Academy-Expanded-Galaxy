#pragma once

// Included after the existing kjfp_wire.h on both sides. Its layout and mutex stay unchanged.
namespace ff01 {
enum : unsigned { Request = 24, Contact = 25, Grasp = 20, Destruction = 21 };

inline unsigned ticket(unsigned payload) {
    return payload / 64;
}
inline unsigned value(unsigned payload) {
    return payload % 64;
}

inline bool payload_valid(unsigned kind, unsigned payload) {
    const auto n = value(payload);
    const auto t = ticket(payload);
    if (kind == kjfp::slam) return t > 0 && t <= 100 && n >= 17 && n <= 18;
    if (kind == kjfp::hurl) return t > 0 && t <= 100 && n >= 7 && n <= 32;
    if (kind == Destruction) return t > 60 && t <= 120 && n >= 33 && n <= 35;
    if (t) return false;
    if (kind == kjfp::pull || kind == kjfp::repulse) return n >= 17 && n <= 18;
    if (kind == kjfp::judge) return n >= 17 && n <= 19;
    if (kind == kjfp::flame || kind == Grasp) return n == 16;
    return false;
}

inline float rock_scale(unsigned amount) {
    return .45f + .8f * (float(amount) - 7.f) / 25.f;
}

inline bool confirm(const kjfp::State& before, const kjfp::Event& request) {
    auto& c = kjfp::channel();
    if (!c.lock()) return false;
    auto& s = *c.p;
    const bool same = kjfp::fresh(s) && s.pid == before.pid && s.area == before.area && s.player == before.player &&
                      s.cast == request.cast && request.actor == s.player;
    if (same) kjfp::post(s, request.actor, request.target, request.kind, request.tier, Contact);
    c.unlock();
    return same;
}
}

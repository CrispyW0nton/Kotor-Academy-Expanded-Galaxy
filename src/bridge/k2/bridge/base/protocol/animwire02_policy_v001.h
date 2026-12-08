#pragma once
#include <cmath>
#include <cstdint>

namespace kja_animwire02 {
enum class Move : uint32_t { none, strfl, strfr, bkwk, bkrn, jmps, jmpa, jmpl, dodgl, dodgr, dodgb, crch };
constexpr uint32_t moveShift = 12, moveMask = 15u << moveShift;
constexpr uint32_t playerMoveShift = 20;
// The release field has this meaning only in an OWNED grant.
constexpr uint32_t grantModelMask = 0xffu, grantHit = 1u << 8;
constexpr uint32_t grantSerialShift = 9, maxSerial = (1u << 23) - 1;
inline uint32_t moveBits(Move move) {
    return uint32_t(move) << moveShift;
}
inline Move moveFrom(uint32_t flags) {
    const auto move = Move((flags & moveMask) >> moveShift);
    return move <= Move::crch ? move : Move::none;
}

inline Move planar(float forward, float right, bool run) {
    if (!std::isfinite(forward) || !std::isfinite(right)) return Move::none;
    if (std::fabs(right) >= .20f && std::fabs(right) > std::fabs(forward)) return right < 0 ? Move::strfl : Move::strfr;
    if (forward <= -.20f) return run ? Move::bkrn : Move::bkwk;
    return Move::none;
}

struct Model {
    const char* name;
    const char* provider;
    float scale;
    float clearance[4];
    int hitMs[4];
    int lengthMs[4];
    unsigned short movementMs[11];
    const char* movementAliases[11];
};

inline unsigned choose(const Model& model, float traceMetres) {
    if (!std::isfinite(traceMetres) || !(traceMetres >= 0.f) || !std::isfinite(model.scale) || !(model.scale > 0.f))
        return 0;
    for (unsigned i = 0; i < 4; ++i)
        if (model.hitMs[i] > 0 && model.clearance[i] * model.scale + .10f <= traceMetres) return i + 1;
    return 0;
}

inline constexpr const char* movementNames[] = {"kja_mv_strfl", "kja_mv_strfr", "kja_mv_bkwk", "kja_mv_bkrn",
                                                "kja_mv_jmps",  "kja_mv_jmpa",  "kja_mv_jmpl", "kja_mv_dodgl",
                                                "kja_mv_dodgr", "kja_mv_dodgb", "kja_mv_crch"};
inline const char* movementClip(const Model& model, unsigned index) {
    return model.movementAliases[index] ? model.movementAliases[index] : movementNames[index];
}
inline bool oneShot(Move move) {
    return move == Move::jmps || move == Move::jmpl || (move >= Move::dodgl && move <= Move::dodgb);
}
}

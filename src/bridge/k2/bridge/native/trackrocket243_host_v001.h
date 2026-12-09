#pragma once
#include "trackrocket243_wire_v001.h"

namespace trackrocket243 {
inline bool hostEnabled = false;
inline bool hostedK1 = false;
inline uint16_t trackingFeat = 0xffffu;
inline void configure(const wchar_t* ini, bool k1) {
    hostEnabled = GetPrivateProfileIntW(L"trackrocket243", L"enabled", 1, ini) != 0;
    hostedK1 = k1;
    const auto row = GetPrivateProfileIntW(L"trackrocket243", L"feat", 0xffffu, ini);
    trackingFeat = row < 0xffffu ? static_cast<uint16_t>(row) : 0xffffu;
    if (hostEnabled) channel().open(true);
}
inline bool trained(uintptr_t stats) {
    return hostEnabled && stats && trackingFeat != 0xffffu && kja_blaster_native::has(stats, trackingFeat);
}
inline bool currentIdentity(kja_enemy::Runtime& rt, Identity who) {
    return who && (who.id == rt.player ? !who.generation : who.generation && rt.generation(who.id) == who.generation);
}
// Tall hostiles the burst reaches up their height (installed by bhgear02_host::configure; null = off).
inline unsigned (*tallVictims)(float, float, float, float, uint32_t*, float*, unsigned) = nullptr;
inline void applyBlast(kja_enemy::Runtime& rt, const Blast& event) {
    if (!rt.live() || event.area != rt.area || !currentIdentity(rt, event.source)) return;
    unsigned settled = 0;
    Blast distinct{};
    distinct.source = event.source;
    uint32_t tallIds[8]{};
    float tallFraction[8]{};
    const unsigned tall = tallVictims ? tallVictims(event.impact.x, event.impact.y, event.impact.z, blastRadius,
                                                    tallIds, tallFraction, 8u)
                                      : 0u;
    for (unsigned i = 0; i < event.count + tall; ++i) {
        const bool extra = i >= event.count;
        const auto victim =
            extra ? Identity{tallIds[i - event.count], static_cast<uint32_t>(rt.generation(tallIds[i - event.count]))}
                  : event.victims[i];
        const float fraction = extra ? tallFraction[i - event.count] : event.fraction[i];
        if (!currentIdentity(rt, victim) || !distinct.add(victim, fraction)) continue;
        const int damage = minorFragDamage(hostedK1, fraction);
        if (calokit01_native::nativeImpact(event.source.id, victim.id, event.area, calokit01_native::Rocket, true,
                                           nullptr, event.cue, false, 0, damage, !hostedK1, 0, nullptr, true))
            ++settled;
    }
    log("TRACKROCKET243 area host=%u cue=%u serial=%u source=%08x cast=%u candidates=%u tall=%u settled=%u point=%.2f,%.2f,%.2f",
        event.host, event.cue, event.serial, event.source.id, event.cast, event.count, tall, settled,
        double(event.impact.x), double(event.impact.y), double(event.impact.z));
}
}

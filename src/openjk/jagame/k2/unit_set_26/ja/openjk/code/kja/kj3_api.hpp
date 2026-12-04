// FORCEPOW03 SP integration points. Snapshot and ownership are supplied by the campaign host.
// All callbacks operate on the simulation/main thread. Null callbacks preserve stock behavior.
#pragma once
namespace kj3sp {
struct Api {
    // Must identify the actor generation and exclude caster, party, buffed, neutral and friendly actors.
    // Return unmodified msec without active JKA Meditation. Track fractional ms per actor generation.
    int (*actorStep)(gentity_t*,int);
    // True only when the whole original impact was synchronously transferred or already disposed.
    bool (*catchImpact)(gentity_t*,gentity_t*,const trace_t*);
    // Read only published active fields; return false at the end of enumeration.
    bool (*dome)(unsigned index,float centerJA[3],float* radiusJA);
    // Only the active caster; return false with reduced motion or insufficient transform history.
    bool (*echo)(gentity_t*,unsigned ageMs,float priorOriginJA[3]);
    // Called while the original gear exchange lease is held. The provider must
    // either queue the same paid payload locally or leave its original impact intact.
    // It must not acquire the gear mapping or resolve damage in this callback.
    bool (*wristRocketImpact)(unsigned long pid,unsigned long epoch,unsigned long area,
        unsigned long profile,unsigned long paidAction,gentity_t* shooter,
        gentity_t* target,const float position[3],float lifeSeconds,float stepSeconds);
};
inline Api& api(){static Api a={};return a;}
}

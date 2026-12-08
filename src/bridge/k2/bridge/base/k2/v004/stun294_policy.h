// The Calo v4 records stay byte-identical. This record travels on its own mapping.
#pragma once
#include <cstdint>

namespace stun294 {
using std::uint32_t;
using std::uint64_t;
constexpr unsigned tellMs = 420, offerMs = 1100;
enum class Stage : uint32_t { idle, request, reserved, accepted, armed, hit, miss, cancel, done };
enum class Verdict : uint32_t { blocked, noEffect, saved, immune, applied };
struct Identity {
    uint32_t host = 0, session = 0, area = 0, actor = 0, generation = 0, epoch = 0, revision = 0;
    uint32_t target = 0, targetGen = 0, cue = 0, flight = 0;
    bool same(const Identity& b) const {
        return host && session && area && actor && generation && epoch && target && target != actor && cue &&
               host == b.host && session == b.session && area == b.area && actor == b.actor &&
               generation == b.generation && epoch == b.epoch && revision == b.revision && target == b.target &&
               targetGen == b.targetGen && cue == b.cue && flight == b.flight;
    }
};
#pragma pack(push, 8)
struct Message {
    volatile uint32_t seq = 0;
    Stage stage = Stage::idle;
    uint64_t qpc = 0;
    Identity id{};
    uint32_t token = 0, item = 0;
    uint64_t sample = 0, effect = 0;
    Verdict verdict = Verdict::blocked;
    uint32_t frame = 0, tellAge = 0, marker = 0;
    bool matches(const Message& b) const {
        return id.same(b.id) && token && token == b.token && item && item == b.item;
    }
};
#pragma pack(pop)
static_assert(sizeof(Message) == 104, "Stun294 paired record");

inline uint32_t next(uint32_t n) {
    return n == UINT32_MAX ? 1u : n + 1u;
}
inline bool active(Stage s) {
    return s == Stage::reserved || s == Stage::armed;
}
inline bool confirmed(const Message& m) {
    return m.stage == Stage::done && m.verdict == Verdict::applied && m.effect != 0;
}
inline Verdict classify(bool resolved, int will, bool stunned, uint64_t before, uint64_t after) {
    if (!resolved) return Verdict::noEffect;
    if (will == 1) return Verdict::saved;
    if (will == 2) return Verdict::immune;
    return will == 0 && stunned && !before && after ? Verdict::applied : Verdict::noEffect;
}
// Latch the terminal before entering either native call. A failed or uncertain decrement consumes the attempt too. The
// caller has already validated the beam.
template <class Debit, class Apply> bool settle(Message& reply, const Message& contact, Debit debit, Apply apply) {
    if (reply.stage != Stage::armed || contact.stage != Stage::hit || !reply.matches(contact)) return false;
    reply.stage = Stage::done;
    reply.verdict = Verdict::blocked;
    reply.effect = 0;
    if (debit()) reply.verdict = apply(reply.effect);
    return true;
}
}

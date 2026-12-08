#include "aj328_wire.h"
// Included after the pinned VM lookup. Called only from existing game-thread hooks.
namespace aj308_observe {
using kja_heal01::get;
inline aj308::Creations observations;
inline uint32_t& invoking = kja_heal01::aj308Invoking;

inline aj308::Caster context(uint32_t id) {
    const auto& s = combat_stream.state;
    if (!kja_slamheld_vm::ready || !kja_slamheld_vm::live_selected() || !kja_heal01::observing() ||
        s.combat_mode != KJA_COMBAT_ACTION || !(s.flags & KJA_CB_ENABLED) || !aj308::object(id))
        return {};
    const auto c = kja_heal01::creature(id);
    if (!c || get<uint32_t>(c, 4) != id || get<uint32_t>(c, 0x90) != s.area_id) return {};
    return {id, s.area_id, s.host_epoch, c};
}
// Projection consumes the successful creation. No function here can issue a hit.
inline bool boundaryInstalled = false;
inline aj328::Snapshot visuals{};
inline aj328::Channel channel;
struct ClearOnUnload {
    ~ClearOnUnload() {
        if (channel.data) aj328::publish(channel.data->host, aj328::Snapshot{});
    }
};
inline ClearOnUnload clearOnUnload;
inline void stopVisual(const aj308::Creation& r) {
    const auto index = &r - observations.rows;
    if (index < 0 || index >= 16 || !visuals.rows[index].ticket) return;
    visuals.rows[index] = {};
    if (channel.data) aj328::publish(channel.data->host, visuals);
}

inline void revokeWorld() {
    for (auto& r : observations.rows) r = {};
    visuals = {};
    if (channel.data) aj328::publish(channel.data->host, visuals);
    // Keep observations.last across all boundaries to reject delayed continuations.
}

inline void forgetVictim(uintptr_t);
inline void revokeDeath(uintptr_t body) {
    if (body) forgetVictim(body);
    if (!body) return;
    for (auto& r : observations.rows) {
        if (r.body == body || r.caster.body == body) {
            stopVisual(r);
            r = {};
        }
    }
}

#include "aj328_host.inl"
inline unsigned projection(const aj308::Caster& c, aj308::Creation& r, const char* name, uint32_t ticket, uint32_t id) {
    if (!boundaryInstalled || ticket != r.ticket || !r.armed) return 0;
    if (!std::strncmp(name, "AJ308_WAIT", 10)) return id == c.id && !r.actor && (r.returned || ticket == invoking);
    if (!r.bound() || r.actor != id) return 0;
    if (!std::strncmp(name, "AJ308_STOP", 10)) {
        stopVisual(r);
        r = {};
        return 1;
    }
    if (kja_heal01::creature(id) != r.body || get<uint32_t>(r.body, 4) != id || get<uint32_t>(r.body, 0x90) != c.area ||
        get<int>(r.body, 0xec) != 0 || kja_cb_native::hp(c.body) <= 0 || kja_cb_native::hp(r.body) <= 0) {
        stopVisual(r);
        r = {};
        return 0;
    }
    const auto feet = get<kja_vec3>(r.body, 0x94);
    const auto dir = get<kja_vec3>(r.body, 0xa0);
    if (!kja_cb::finite(feet) || !kja_cb::finite(dir)) return 0;
    const float yaw = std::atan2(dir.y, dir.x) * 57.2957795f;
    if (c.id != combat_stream.state.player_id || !channel.open(true)) return 0;
    const auto session = peerSession();
    const auto& old = visuals.rows[&r - observations.rows];
    aj328::Echo echo{};
    if (!session || (old.ticket && old.session != session) ||
        (old.ticket && aj328::read(channel.data->peer, echo) && aj328::matches(old, echo) && !echo.alive))
        return 0;
    collect(r);
    visuals.rows[&r - observations.rows] = {
        c.id, id, ticket, c.world, combat_stream.state.player_id, GetTickCount(), feet.x, feet.y, feet.z, yaw, session};
    aj328::publish(channel.data->host, visuals);
    return 1;
}

inline void cost(uintptr_t body, uint32_t spell, int result, int before, int after) {
    const uint32_t id = get<uint32_t>(body, 4);
    if (spell != 317) {
        auto* r = observations.find(id);
        if (r && !r->returned) observations.forget(id);
        return;
    }
    const auto c = context(id);
    if (!c.valid() || c.body != body) {
        observations.forget(id);
        return;
    }
    if (result && before > after && after >= 0) {
        if (auto* old = observations.find(id)) stopVisual(*old);
    }
    observations.debit(c, result != 0 && before >= 0 && after >= 0 && before > after);
    log("AJ308 debit caster=%08x area=%08x world=%u result=%d fp=%d->%d", id, c.area, c.world, result, before, after);
}
inline uint32_t enter(uintptr_t text, uint32_t id, int valid) {
    auto* pending = observations.find(id);
    if (!pending) return 0;
    const auto c = context(id);
    const char* name = text ? get<const char*>(text, 0) : nullptr;
    if (!valid || !c.valid() || get<uint32_t>(c.body, 0x170) != 317 || !name || get<uint32_t>(text, 4) != 9 ||
        _strnicmp(name, "kjfd_cast", 9) != 0) {
        if (!pending->returned || !c.valid() || !pending->caster.same(c)) observations.forget(id);
        return 0;
    }
    return observations.enter(c);
}
inline void trace(const aj308::Creation& r) {
    if (r.bound())
        log("AJ308 created caster=%08x actor=%08x instance=%p ticket=%u area=%08x world=%u caster_route=CB01",
            r.caster.id, r.actor, reinterpret_cast<void*>(r.body), r.ticket, r.caster.area, r.caster.world);
}
inline void finish(uint32_t id, uint32_t ticket, bool success) {
    if (!ticket) return;
    auto* r = observations.find(id);
    if (!r || r->ticket != ticket) return;
    const auto c = context(id);
    if (!r->caster.same(c)) {
        observations.forget(id);
        return;
    }
    observations.finish(c, ticket, success);
    trace(*r);
}
inline bool image(const uint8_t* bytes, int size) {
    return bytes && size == 44170 &&
           kja_dism4_native::hash(bytes, size) == "688d8d34748fe01186c9c2ff806858aeabf493f02a28e2460e72fe1a8de7f037";
}
inline bool keyValues(const char* p, uint32_t& ticket, uint32_t& id) {
    if (*p < '1' || *p > '9') return false;
    uint32_t n = 0;
    while (*p >= '0' && *p <= '9') {
        unsigned d = unsigned(*p++ - '0');
        if (n > (0x7fffffffu - d) / 10) return false;
        n = n * 10 + d;
    }
    if (*p++ != '.') return false;
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) p += 2;
    const size_t digits = std::strlen(p);
    if (digits < 1 || digits > 8) return false;
    uint32_t actor = 0;
    for (; *p; ++p) {
        unsigned d;
        if (*p >= '0' && *p <= '9')
            d = *p - '0';
        else if (*p >= 'a' && *p <= 'f')
            d = *p - 'a' + 10;
        else if (*p >= 'A' && *p <= 'F')
            d = *p - 'A' + 10;
        else
            return false;
        actor = (actor << 4) | d;
    }
    ticket = n;
    id = actor;
    return aj308::object(actor);
}
inline bool bodyKey(const char* name, uint32_t& ticket, uint32_t& id) {
    return !std::strncmp(name, "AJ308_BODY", 10) && keyValues(name + 10, ticket, id);
}
inline unsigned query357(const char* name);
inline unsigned query(const char* name) { // A bounded record of what the script asked and what it was told
    const unsigned answer = query357(name);
    static unsigned lines = 0;
    if (std::strncmp(name, "AJ308_SHOW", 10) && std::strncmp(name, "AJ308_T", 7) && lines++ < 80)
        log("SUMMON357 ask=%s answer=%u", name, answer);
    return answer;
}
inline unsigned query357(const char* name) {
    __try {
        const auto vm = get<uintptr_t>(kja_testkit_native::vm_global, 0);
        const auto in = vm ? get<uintptr_t>(vm, 0x1c) : 0;
        const int level = in ? get<int>(in, 0x28) : -1;
        if (level < 0 || level >= 8 || !get<int>(in, 0x16c + 4 * level)) return 0;
        const auto c = context(get<uint32_t>(in, 0x18c + 4 * level));
        if (!c.valid()) return 0;
        auto* r = observations.find(c.id);
        if (!r || !c.same(r->caster)) return 0;
        if (!std::strncmp(name, "AJ308_T", 7) && name[7] >= '0' && name[7] <= '4' && !name[8])
            return invoking && r->armed && r->ticket == invoking ? (invoking >> (7 * (name[7] - '0'))) & 127u : 0;
        const auto script = in + 0x2c + 0x28 * level;
        if (!image(get<const uint8_t*>(script, 0x10), get<int>(script, 0x14))) return 0;
        if (!std::strcmp(name, "AJ308_ARM")) return invoking && observations.arm(c, invoking);
        uint32_t ticket = 0, id = 0;
        if (!std::strncmp(name, "AJ308_WAIT", 10) || !std::strncmp(name, "AJ308_SHOW", 10) ||
            !std::strncmp(name, "AJ308_STOP", 10))
            return keyValues(name + 10, ticket, id) ? projection(c, *r, name, ticket, id) : 0;
        if (!bodyKey(name, ticket, id) || ticket != r->ticket || (!r->returned && invoking != ticket)) return 0;
        const auto body = kja_heal01::creature(id);
        if (!body || get<uint32_t>(body, 4) != id || get<uint32_t>(body, 0x90) != c.area ||
            !observations.created(c, ticket, id, body))
            return 0;
        trace(*r);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
} // namespace aj308_observe

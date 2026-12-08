#pragma once
#include <cstdint>

namespace aj308 {
constexpr uint32_t contact = 0xa3080000u;
constexpr bool object(uint32_t n) {
    return n && n != 0x7f000000u && n != 0xffffffffu;
}

struct Caster {
    uint32_t id{}, area{}, world{};
    uintptr_t body{};
    bool valid() const { return object(id) && object(area) && world && body; }
    bool same(const Caster& c) const { return id == c.id && area == c.area && world == c.world && body == c.body; }
};

// Observations only. No method in this table can issue a combat grant.
struct Creation {
    Caster caster{};
    uint32_t ticket{}, actor{};
    uintptr_t body{};
    unsigned debits{};
    bool entered{}, armed{}, returned{};
    bool bound() const { return ticket && returned && object(actor) && body; }
};
struct Creations {
    Creation rows[16]{};
    uint32_t last{};
    Creation* find(uint32_t id) {
        for (auto& r : rows)
            if (r.caster.id == id && id) return &r;
        return nullptr;
    }
    void forget(uint32_t id) {
        if (auto* r = find(id)) *r = {};
    }
    void debit(Caster c, bool ok) {
        // New payment revokes a previously observed incarnation immediately.
        Creation* r = find(c.id);
        const bool ambiguous = r && r->caster.same(c) && r->debits && !r->entered;
        if (!c.valid() || !ok) {
            if (r && !r->returned) *r = {};
            return;
        }
        if (r) *r = {};
        if (!r)
            for (auto& e : rows)
                if (!e.caster.id || e.caster.world != c.world) {
                    r = &e;
                    break;
                }
        if (!r) return;
        *r = {};
        r->caster = c;
        r->debits = ambiguous ? 2 : 1;
    }
    uint32_t enter(Caster c) {
        auto* r = find(c.id);
        if (!r) return 0;
        if (!r->caster.same(c) || r->entered || r->debits != 1 || last == 0x7fffffffu) {
            *r = {};
            return 0;
        }
        r->entered = true;
        return r->ticket = ++last;
    }
    Creation* match(Caster c, uint32_t ticket) {
        auto* r = find(c.id);
        return r && ticket && r->ticket == ticket && r->caster.same(c) ? r : nullptr;
    }
    bool arm(Caster c, uint32_t ticket) {
        auto* r = match(c, ticket);
        if (!r || r->armed || r->returned) return false;
        return r->armed = true;
    }
    bool created(Caster c, uint32_t ticket, uint32_t actor, uintptr_t body) {
        auto* r = match(c, ticket);
        if (!r || !r->armed || r->actor || !object(actor) || actor == c.id || !body || body == c.body) return false;
        for (auto& other : rows)
            if (&other != r && other.actor == actor) other = {};
        r->actor = actor;
        r->body = body;
        return true;
    }
    void finish(Caster c, uint32_t ticket, bool success) {
        if (auto* r = match(c, ticket)) {
            if (success && r->armed)
                r->returned = true;
            else
                *r = {};
        }
    }
};

// Facts for one exact native roll. The game-thread reader must obtain ALL of these from committed owners at the instant
// of use, including the drain.
struct Witness {
    Caster caster{};
    uint32_t cast{}, actor{}, actorGen{}, seatEpoch{}, npcSession{}, cbSession{}, slot{};
    uintptr_t body{};
    uint64_t incarnation{}, casterIncarnation{}, worldSerial{}, deadline{}, simNow{};
    uint32_t target{}, targetGen{}, sword{}, player{};
    uintptr_t targetBody{};
    bool action{}, activeEcho{}, quiet{}, hostileBoth{}, protectedTarget{};
    bool sameLease(const Witness& w) const {
        return caster.same(w.caster) && cast == w.cast && actor == w.actor && actorGen == w.actorGen &&
               seatEpoch == w.seatEpoch && npcSession == w.npcSession && cbSession == w.cbSession && slot == w.slot &&
               body == w.body && incarnation == w.incarnation && casterIncarnation == w.casterIncarnation &&
               worldSerial == w.worldSerial && deadline == w.deadline;
    }
};
struct Swing {
    Witness committed{};
    uint32_t high{};
    bool current(const Witness& w) const {
        return committed.sameLease(w) && w.caster.valid() && w.cast && object(w.actor) && w.actor != w.caster.id &&
               w.body && w.body != w.caster.body && w.incarnation && w.actorGen && w.seatEpoch && w.npcSession &&
               w.cbSession && w.slot < 7 && w.worldSerial && w.simNow < w.deadline && w.action && w.activeEcho &&
               w.quiet && !w.protectedTarget && w.hostileBoth && object(w.player) && object(w.target) && w.targetGen &&
               w.targetBody && w.targetBody != w.body && w.targetBody != w.caster.body && w.target != w.actor &&
               w.target != w.caster.id && w.target != w.player && object(w.sword);
    }
    bool reserve(const Witness& w, uint32_t token) {
        if (token <= high || !current(w)) return false;
        high = token;
        return true;
    }
};
} // namespace aj308
